/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant): the USB STEMS capture / the half acked first (JIANT FM) */
/* Effects: per-track DIST insert, then sends into three shared buses (chorus, tempo delay, reverb).
 * Stereo dry mix; the chorus and the reverb come back in stereo, the delay in the middle. */
#define DLY_LEN 65536u           /* 1.49 s: 1/4 down to 41 BPM, 1/8 dotted down to 31, 1/4 dotted down to 61 (clamped below) */
#define CHO_LEN 2048u
/* (3.1.3) PLAITS' MODAL (Plaits' modal_voice.cc) plays 24 resonator modes a voice; measured on an FM-1: about twice
 * FOLD's cost, a MODAL sound with two more tracks and the drums ~60 late halves a second. When audio.c sheds, MODAL
 * plays 4 fewer (its highest, the quietest), down to 8; ~1 s without an overload gives 4 back. Asked by each MODAL
 * voice as it renders (on either core) */
#define MODAL_MIN 8u
static volatile uint8_t modal_cap = 24u, modal_seen;
uint32_t karma_modal_modes(void)
{
    modal_seen = 1;
    return modal_cap;
}
static int modal_shed(void)                           /* 1 = 4 modes fewer */
{
    if (!modal_seen || modal_cap <= MODAL_MIN)
        return 0;
    modal_seen = 0;
    modal_cap = (uint8_t)(modal_cap - 4u);
    return 1;
}
static void modal_calm_half(int over)
{
    static uint16_t calm;
    if (over) {
        calm = 0;
    } else if (modal_cap < 24u && ++calm >= 172u) {
        modal_cap = (uint8_t)(modal_cap + 4u);
        calm = 0;
    }
}
/* (3.1.5 test 11) the overload guard across STOP and PLAY. Measured on Ariel's FM-1 (2026-11-17), each PLAY was the
 * heaviest moment of the loop: 16 .. 29 late halves and ~20 cuts in its first 1 .. 2 s, a STOP 0 .. 4. While stopped
 * the guard gave everything back (MODAL's modes, the drums' voices), so PLAY started at full cost and the guard cut it
 * all again, in the first bars. Now PLAY starts where STOP left the guard (what was given back since is taken back),
 * and it gives back as it does while playing, after a calm second or two */
static uint8_t gs_modal, gs_drum, gs_saved;
/* (test 12) test 11 alone did not help: nothing is given back for the first ~10 s of a stop (a quick STOP / PLAY plays
 * on at the load it had); a longer stop (keys played live) gives back as before */
#define GS_HOLD_HALVES 1720u                          /* ~10 s */
static uint16_t gs_hold;
static int guard_hold_half(void)                      /* audio.c, each half: 1 = give nothing back this half */
{
    if (song.playing || !gs_hold)
        return 0;
    gs_hold--;
    return 1;
}
static void guard_stop(void)                          /* seq.c seq_stop (the audio ISR) */
{
    gs_hold = GS_HOLD_HALVES;
    gs_modal = modal_cap;
    gs_drum = drum_cap;
    gs_saved = 1;
}
static void guard_start(void)                         /* seq.c seq_start, from stopped */
{
    gs_hold = 0;
    if (!gs_saved)
        return;
    if (modal_cap > gs_modal)
        modal_cap = gs_modal;
    if (drum_cap > gs_drum)
        drum_cap = gs_drum;
}
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
/* the reverb: two input diffusers, then four delay lines mixed by a Hadamard matrix (a feedback delay
 * network: every echo feeds all four, so it thickens instead of ringing like a comb), damped in the
 * loop, one line slowly modulated (no metallic tone on long tails); left and right take different lines */
#define REV_MOD 12               /* samples the modulated line moves (+-) */
static const uint16_t REV_LINE[4] = {1559, 1931, 2389, 2791};   /* 35..63 ms, coprime */
static const uint16_t REV_AP[2] = {556, 441};
static int16_t rev_line[1559 + 1931 + 2389 + 2791 + REV_MOD + 2];   /* (.bss: the pool is full) */
static int16_t rev_ap[556 + 441] __attribute__((section(".pool")));
static struct {
    uint32_t dly_w, cho_w, cho_ph, rev_ph;
    int32_t dly_lp;
    uint16_t line_i[4], ap_i[2];
    int32_t line_lp[4];
} fx;

/* (the voice's DIST was here: since PHEBUS wave 5 it is an FX slot's type, XT_DIST, below) */

/* master: peak limiter in front of the soft clipper, a 35 ms hold then ~46 ms release (2.6), threshold where tanh is still nearly linear,
 * so chords get quieter instead of crushed. SLOOP 2.6: it looks one block ahead (lim_block): the output is the mix
 * CTL samples late (0.73 ms) and the gain glides over each block to what the loudest sample of it and of the next one
 * needs, so a hot kick or bass is already turned down when it comes. Before, the gain caught up in ~4 samples and the
 * first ones went through the tanh knee at up to 4x: a crackle on the beats with the MASTER up (in headphones most) */
#define LIM_T 18000
typedef struct {
    int32_t dl[CTL], dr[CTL];           /* the mix of the last block (the delay) */
    uint32_t w;                         /* its oldest sample (the next out) */
    int32_t env;                        /* the peak the gain fits under LIM_T (LIM_T: none) */
    int32_t g;                          /* the gain at the end of the last block, Q15 (32768: 1) */
    uint32_t hold;                      /* blocks before the release starts (LIM_HOLD after a peak near env) */
    int32_t pkd;                        /* the peak of dl / dr, when pk_ok (a whole block's: the last block's input) */
    uint8_t pk_ok;                      /* (0, as a test's memset leaves it: dl / dr are scanned) */
} lim_t;
/* (2.6, a whistle on loud basses) the release waits LIM_HOLD blocks after the last peak near the envelope: a held bass
 * (down to ~29 Hz, a period under 35 ms) keeps one gain, instead of the gain dipping and creeping back at every cycle
 * (a sawtooth at the bass's pitch with a corner at every block: tones around 1.4 kHz and up) */
#define LIM_HOLD 48u
#define LIM_REL 11                      /* the release after the hold: ~46 ms (12 before the hold: ~93 ms; the same loudness) */
static lim_t lim_dac = {.env = LIM_T, .g = 32768}, lim_usb = {.env = LIM_T, .g = 32768};
/* l, r: n (<= CTL) samples in; out: the n samples of CTL before, limited (before the knee) */
static void lim_block(lim_t *s, int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, w = s->w;
    int32_t pk = 0, pn = 0, a, g0 = s->g, g1, dg, e = s->env;
    if (s->pk_ok)                                       /* (4 Dec 2026) the delay holds the last block whole: its peak, */
        pk = s->pkd;                                    /* found then (the same value, no rescan) */
    else
        for (i = 0; i < CTL; i++) {                     /* the samples going out now and the ones after them (the
                                                         * rest of the delay, then this block): CTL ahead */
            a = s->dl[i] < 0 ? -s->dl[i] : s->dl[i], pk = a > pk ? a : pk;
            a = s->dr[i] < 0 ? -s->dr[i] : s->dr[i], pk = a > pk ? a : pk;
        }
    for (i = 0; i < n; i++) {
        a = l[i] < 0 ? -l[i] : l[i], pn = a > pn ? a : pn;
        a = r[i] < 0 ? -r[i] : r[i], pn = a > pn ? a : pn;
    }
    s->pkd = pn, s->pk_ok = n == CTL;                   /* (a shorter block leaves the delay part old, part new) */
    pk = pn > pk ? pn : pk;
    if ((int64_t)pk * 17 >= (int64_t)e * 16)           /* a peak within ~0.5 dB of the envelope: the hold again */
        s->hold = LIM_HOLD;
    if (s->hold)
        s->hold--;
    else if (e > LIM_T)                                 /* the release (after the hold), a block at a time */
        e -= (int32_t)((((int64_t)(e - LIM_T) * (int32_t)n) >> LIM_REL) + 1);
    if (e < LIM_T)
        e = LIM_T;
    if (pk > e)
        e = pk, s->hold = LIM_HOLD;
    s->env = e;
    g1 = e > LIM_T ? (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)e) : 32768;
    s->g = g1;
    dg = (g1 - g0) / (int32_t)(n ? n : 1u);             /* (towards 0: the gain never above both ends' bound) */
    for (i = 0; i < n; i++) {
        int32_t xl = s->dl[w], xr = s->dr[w], g = g0 + dg * (int32_t)(i + 1u);
        s->dl[w] = l[i], s->dr[w] = r[i];
        w = (w + 1u) & (CTL - 1u);
        if (i + 1u == n)
            g = g1;
        if (g < 32768) {                                /* (64-bit: |x| may be far above Q15. 2.6 fix: x >> 4 first cut
                                                         * the limited signal to 12 bits, a whistle on loud basses) */
            xl = (int32_t)(((int64_t)xl * g) >> 15);
            xr = (int32_t)(((int64_t)xr * g) >> 15);
        }
        l[i] = xl, r[i] = xr;
    }
    s->w = w;
}
static volatile uint8_t fx_lowcut;     /* settings: 12 dB/oct ~110 Hz for the small speaker */
static int32_t lc_l1, lc_l2, lc_r1, lc_r2, dc_l, dc_r, dce_l, dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (It was rounded, and a rounded step of (x - dc) / 4096 stops moving at |x - dc| < 2048: a
 * constant offset of up to +-31 stayed at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = (x << 6) - *dc + *err, d = e >> 12;
    *err = e - (d << 12);
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static int32_t lce[4];
static inline int32_t lowcut1(int32_t x, int32_t *lc, int32_t *err)   /* x minus its one-pole low-pass */
{
    int32_t e = x - *lc + *err, d = e >> 6;
    *err = e - (d << 6);
    *lc += d;
    return x - *lc;
}

/* the output stage: linear up to KNEE (a clean low end: no tanh harmonics on a loud sine), above it
 * a tanh knee with the same slope at the joint, to full scale */
#define KNEE 16384
static inline int32_t knee(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    if (a <= KNEE)
        return x;
    a = KNEE + (softclip((a - KNEE) * 2) >> 1);
    return x < 0 ? -a : a;
}

/* the USB audio input at full level (menu USB AUDIO = FULL): the same output stage with its own state,
 * fed as if MASTER were all the way up, so the recording level does not follow the knob. The DAC path
 * (master_pre, lim_dac) is untouched. audio.c sets usb_full_now for a render while the computer records. */
static uint8_t usb_full;                 /* menu USB AUDIO: 0 MASTER (follows the knob), 1 FULL (panel.c lights_word) */
static uint8_t usb_full_now;             /* this render fills usb_out (audio.c) */
static int32_t usb_out[2u * CTL];
/* the visualiser's input (audio.c fills the scope with it): the mix as if MASTER were all the way up, so the
 * picture does not follow the volume knob, even at 0 (2.4). The same soft knee as the output, no limiter state */
static int16_t vis_tap[2u * CTL];
static struct { int32_t dc[2], dce[2], lc[4], lce[4]; } uo;
static void master_pre_usb(int32_t *l, int32_t *r)      /* (USB AUDIO = FULL: its own state) */
{
    *l = dc_block(*l, &uo.dc[0], &uo.dce[0]);
    *r = dc_block(*r, &uo.dc[1], &uo.dce[1]);
    if (fx_lowcut) {
        *l = lowcut1(*l, &uo.lc[0], &uo.lce[0]);
        *l = lowcut1(*l, &uo.lc[1], &uo.lce[1]);
        *r = lowcut1(*r, &uo.lc[2], &uo.lce[2]);
        *r = lowcut1(*r, &uo.lc[3], &uo.lce[3]);
    }
}

/* the output stage before the limiter: the DC blocker, the low cut */
static inline void master_pre(int32_t *l, int32_t *r)
{
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    if (fx_lowcut) {                  /* two one-pole high-passes, error feedback as dc_block (the */
        *l = lowcut1(*l, &lc_l1, &lce[0]);          /* rounded step stopped at |x - lc| < 32: an offset) */
        *l = lowcut1(*l, &lc_l2, &lce[1]);
        *r = lowcut1(*r, &lc_r1, &lce[2]);
        *r = lowcut1(*r, &lc_r2, &lce[3]);
    }
}



static uint32_t delay_samples(void)
{
    uint32_t s = dly_samples((uint32_t)song.g[G_DTIME]);
    return s < 16u ? 16u : s >= DLY_LEN ? DLY_LEN - 1u : s;
}

/* process the three buses for one block; sends in, wet out (stereo). The LFOs (chorus, reverb line)
 * are computed per block and ramped: no sine per sample */
#define HALF0(v) ((v) >= 0 ? (v) >> 1 : -(-(v) >> 1))   /* v / 2 towards zero */
/* (CPU, 29 Nov 2026; each bus on its own 4 Dec 2026, Ben: "Do all") each bus rests by itself: a bus counts the samples in a
 * row in which nothing was sent to it, every value written into its lines was 0 and its filters' states were 0. Past its
 * longest line every line of it holds only zeros, so a block with nothing sent to it gives 0 out and leaves its lines as
 * they are: it only moves its write positions on, exactly as its loop would (the same output, bit for bit). A delay-only
 * scene no longer runs the chorus and the reverb; a dry project runs none of them */
#define Q_CHO CHO_LEN
#define Q_DLY DLY_LEN
#define Q_REV (REV_LINE[3] > REV_LINE[0] + REV_MOD + 2u ? REV_LINE[3] : REV_LINE[0] + REV_MOD + 2u)   /* the longest line */
#define FX_QUIET_N (DLY_LEN + CHO_LEN)
static uint32_t q_cho, q_dly, q_rev;                   /* samples each bus has been at rest for (up to its Q_*) */
static uint32_t fx_quiet;                              /* FX_QUIET_N after a block in which all three rested, else 0 */
static uint8_t fx_rest_mask;                           /* the buses that rested in the last block: 1 chorus, 2 delay, 4 reverb */
static uint8_t fx_rest_off;                            /* (tests) every bus runs in full every block; never set on the FM-1 */
static uint32_t blk_sent(const int32_t *c, const int32_t *d, const int32_t *r, uint32_t n)   /* the buses sent to this block: 1 2 4 */
{
    uint32_t i, oc = 0, od = 0, orv = 0;
    for (i = 0; i < n; i++)
        oc |= (uint32_t)c[i], od |= (uint32_t)d[i], orv |= (uint32_t)r[i];
    return (oc != 0u) | (od != 0u) << 1 | (orv != 0u) << 2;
}
static __attribute__((noinline)) int ring_any(const int16_t *b, uint32_t len, uint32_t end, uint32_t n)   /* 1: one of the n written before end is not 0 */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        end = end ? end - 1u : len - 1u;
        if (b[end])
            return 1;
    }
    return 0;
}
static inline uint32_t q_step(uint32_t q, int quiet, uint32_t n, uint32_t lim)   /* a bus's rest count after a block it ran */
{
    return !quiet ? 0u : q + n < lim ? q + n : lim;
}
/* (29 Nov 2026, Ben's pick: "tails settle to exact silence") the loops' arithmetic rounds towards silence: a feedback gain
 * rounds towards 0 (mulq15z), a low-pass in the loop takes at least a unit step towards its input (lp_step), the halvings go
 * towards 0 (HALF0). Before, rounding down left a few units circling for ever (-1 .. -10 of 32767, about -70 dB and under):
 * now a tail dies out to exact 0, and each bus comes to rest (fx_buses) after an ECHO or VERB throw too. The sound
 * differs from before by those few units only */
static inline int32_t mulq15z(int32_t a, int32_t b)
{
    int32_t p = a * b;
    return p >= 0 ? p >> 15 : -((-p) >> 15);
}
static inline int32_t lp_step(int32_t d, int32_t k)    /* d x k / 32768, at least one unit while d is not 0 */
{
    int32_t p = d * k;
    return p >= 0 ? (p + 32767) >> 15 : -((-p + 32767) >> 15);
}
static void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet_l,
                     int32_t *wet_r, uint32_t n)
{
    uint32_t i, k;
    uint32_t sent = blk_sent(cho_in, dly_in, rev_in, n);
    int zc = !(sent & 1u), zd = !(sent & 2u), zr = !(sent & 4u);
    const uint32_t L0 = REV_LINE[0] + REV_MOD + 2u, B1 = L0, B2 = B1 + REV_LINE[1], B3 = B2 + REV_LINE[2];
    uint8_t rested = 0;
    /* chorus: two modulated short delays, 5..15 ms, the LFO half a turn apart: left and right move apart. Its LFO moves on
     * at rest too */
    {
        int32_t cdepth = song.g[G_CDEPTH] * 6, ca0, ca1, cb0, cb1, dca, dcb;
        int32_t s0 = osc_sine(fx.cho_ph), s1;
        fx.cho_ph += LFO_INC[song.g[G_CRATE] & 127];
        s1 = osc_sine(fx.cho_ph);
        if (zc && q_cho >= Q_CHO && !fx_rest_off) {
            fx.cho_w += n;
            for (i = 0; i < n; i++)
                wet_l[i] = wet_r[i] = 0;
            rested |= 1u;
        } else {   /* the two read points (Q8 samples back), at both ends of the block */
            ca0 = (400 << 8) + ((s0 + 32768) * cdepth >> 8), ca1 = (400 << 8) + ((s1 + 32768) * cdepth >> 8);
            cb0 = (400 << 8) + ((32767 - s0) * cdepth >> 8), cb1 = (400 << 8) + ((32767 - s1) * cdepth >> 8);
            dca = (ca1 - ca0) >> CTL_LOG2, dcb = (cb1 - cb0) >> CTL_LOG2;
            for (i = 0; i < n; i++) {
                int32_t r0 = ca0 + dca * (int32_t)i, r1 = cb0 + dcb * (int32_t)i;
                uint32_t i0 = (uint32_t)r0 >> 8, i1 = (uint32_t)r1 >> 8;
                int32_t c0, c1, d0, d1;
                cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp(cho_in[i] >> 1, -32768, 32767);
                c0 = cho_buf[(fx.cho_w - i0) & (CHO_LEN - 1u)], c1 = cho_buf[(fx.cho_w - i0 - 1u) & (CHO_LEN - 1u)];
                d0 = cho_buf[(fx.cho_w - i1) & (CHO_LEN - 1u)], d1 = cho_buf[(fx.cho_w - i1 - 1u) & (CHO_LEN - 1u)];
                wet_l[i] = (c0 + (((c1 - c0) * (r0 & 255)) >> 8)) << 1;
                wet_r[i] = (d0 + (((d1 - d0) * (r1 & 255)) >> 8)) << 1;
                fx.cho_w++;
            }
            q_cho = q_step(q_cho, zc && !ring_any(cho_buf, CHO_LEN, fx.cho_w & (CHO_LEN - 1u), n), n, Q_CHO);
        }
    }
    /* delay with a low-passed feedback (in the middle) */
    if (zd && q_dly >= Q_DLY && !fx_rest_off) {
        fx.dly_w += n;
        rested |= 2u;
    } else {
        uint32_t dl = delay_samples();
        int32_t fb = song.g[G_DFDBK] * 230, col = 2000 + song.g[G_DCOLOR] * 240, dmix = song.g[G_DMIX] * 258, x;
        if (thr_dly && fb < thr_fb)                     /* ECHO THROW: FDBK at least ECHO's (70 % to start), gliding with it */
            fb += ((thr_fb - fb) * thr_dly) >> 15;
        for (i = 0; i < n; i++) {
            x = dly_buf[(fx.dly_w - dl) & (DLY_LEN - 1u)];
            fx.dly_lp += lp_step(x - fx.dly_lp, col);
            dly_buf[fx.dly_w & (DLY_LEN - 1u)] =
                (int16_t)clamp((dly_in[i] >> 1) + mulq15z(fx.dly_lp, fb), -32768, 32767);
            fx.dly_w++;
            x = mulq15(x << 1, dmix);
            wet_l[i] += x;
            wet_r[i] += x;
        }
        q_dly = q_step(q_dly, zd && !fx.dly_lp && !ring_any(dly_buf, DLY_LEN, fx.dly_w & (DLY_LEN - 1u), n), n, Q_DLY);
    }
    /* reverb: two diffusers, then the four lines (line 0's extra length moved by its LFO, which moves on at rest too) */
    {
        int32_t m0 = osc_sine(fx.rev_ph), m1, ma, mb;
        fx.rev_ph += LFO_INC[30];
        m1 = osc_sine(fx.rev_ph);
        if (zr && q_rev >= Q_REV && !fx_rest_off) {
            for (k = 0; k < 2u; k++)
                for (fx.ap_i[k] = (uint16_t)(fx.ap_i[k] + n); fx.ap_i[k] >= REV_AP[k];)
                    fx.ap_i[k] = (uint16_t)(fx.ap_i[k] - REV_AP[k]);
            for (k = 0; k < 4u; k++) {
                uint32_t len = k ? REV_LINE[k] : L0;
                for (fx.line_i[k] = (uint16_t)(fx.line_i[k] + n); fx.line_i[k] >= len;)
                    fx.line_i[k] = (uint16_t)(fx.line_i[k] - len);
            }
            rested |= 4u;
        } else {
            int32_t g = 17000 + song.g[G_RSIZE] * 104, lpk = 32767 - song.g[G_RDAMP] * 200;   /* loop gain (RT60 ~0.4..4 s), damping */
            ma = (REV_MOD << 8) + ((m0 * REV_MOD) >> 7), mb = (REV_MOD << 8) + ((m1 * REV_MOD) >> 7);
            for (i = 0; i < n; i++) {
                int32_t a = mulq15(rev_in[i], 13000), o0, o1, o2, o3;
                {
                    int16_t *c = rev_ap;
                    for (k = 0; k < 2u; k++) {
                        int32_t b = c[fx.ap_i[k]], v = a + HALF0(b);
                        c[fx.ap_i[k]] = (int16_t)clamp(v, -32768, 32767);
                        a = b - HALF0(v);
                        if (++fx.ap_i[k] >= REV_AP[k])
                            fx.ap_i[k] = 0;
                        c += REV_AP[k];
                    }
                }
                {
                    int16_t *c = rev_line;
                    int32_t s0, s1, d0, d1, r = ma + (((mb - ma) * (int32_t)i) >> CTL_LOG2);   /* (between the two: never below 0) */
                    uint32_t ri = fx.line_i[0] + ((uint32_t)r >> 8), rj;
                    if (ri >= L0)                       /* (the oldest sample is at line_i: reading */
                        ri -= L0;                       /* past it shortens line 0 by 0..2 REV_MOD) */
                    rj = ri + 1u >= L0 ? 0u : ri + 1u;
                    o0 = c[ri] + (((c[rj] - c[ri]) * (r & 255)) >> 8);
                    o1 = c[B1 + fx.line_i[1]];
                    o2 = c[B2 + fx.line_i[2]];
                    o3 = c[B3 + fx.line_i[3]];
                    s0 = o0 + o1, d0 = o0 - o1, s1 = o2 + o3, d1 = o2 - o3;   /* Hadamard / 2: each feeds all four */
                    fx.line_lp[0] += lp_step(HALF0(s0 + s1) - fx.line_lp[0], lpk);
                    fx.line_lp[1] += lp_step(HALF0(d0 + d1) - fx.line_lp[1], lpk);
                    fx.line_lp[2] += lp_step(HALF0(s0 - s1) - fx.line_lp[2], lpk);
                    fx.line_lp[3] += lp_step(HALF0(d0 - d1) - fx.line_lp[3], lpk);
                    c[fx.line_i[0]] = (int16_t)clamp(mulq15z(fx.line_lp[0], g) + a, -32768, 32767);
                    c[B1 + fx.line_i[1]] = (int16_t)clamp(mulq15z(fx.line_lp[1], g) - a, -32768, 32767);
                    c[B2 + fx.line_i[2]] = (int16_t)clamp(mulq15z(fx.line_lp[2], g) + a, -32768, 32767);
                    c[B3 + fx.line_i[3]] = (int16_t)clamp(mulq15z(fx.line_lp[3], g) - a, -32768, 32767);
                    if (++fx.line_i[0] >= L0) fx.line_i[0] = 0;
                    if (++fx.line_i[1] >= REV_LINE[1]) fx.line_i[1] = 0;
                    if (++fx.line_i[2] >= REV_LINE[2]) fx.line_i[2] = 0;
                    if (++fx.line_i[3] >= REV_LINE[3]) fx.line_i[3] = 0;
                }
                wet_l[i] += o0 + o2;
                wet_r[i] += o1 - o3;
            }
            q_rev = q_step(q_rev, zr && !(fx.line_lp[0] | fx.line_lp[1] | fx.line_lp[2] | fx.line_lp[3]) &&
                                      !ring_any(rev_line, L0, fx.line_i[0], n) &&
                                      !ring_any(rev_line + B1, REV_LINE[1], fx.line_i[1], n) &&
                                      !ring_any(rev_line + B2, REV_LINE[2], fx.line_i[2], n) &&
                                      !ring_any(rev_line + B3, REV_LINE[3], fx.line_i[3], n) &&
                                      !ring_any(rev_ap, REV_AP[0], fx.ap_i[0], n) &&
                                      !ring_any(rev_ap + REV_AP[0], REV_AP[1], fx.ap_i[1], n), n, Q_REV);
        }
    }
    fx_rest_mask = rested;
    fx_quiet = rested == 7u ? FX_QUIET_N : 0u;
}

/* one block of the whole mix (shared with tests/hostsim.c): events -> each part
 * -> dist -> SLICER -> level / pan / sends -> drums (-> SLICER) -> buses -> master; out: stereo Q15 */
static void events_block(uint32_t n);                    /* seq.c */
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet_l[CTL], wet_r[CTL], mix_l[CTL], mix_r[CTL], part_buf[CTL];

/* ---- mute / solo: a track that goes silent fades out over ~6 ms (and back in) */
#define MUTE_STEP 4096                                  /* Q15 per block: 8 blocks */
static int32_t gain_next(track_t *t)                    /* the track's mute gain at the end of this block */
{
    int32_t to = trk_silent(t) || ((perf_kill >> (uint32_t)(t - trk)) & 1u) ? 32767 : 0, a = t->att;   /* (wave 6: a KILL
                                                         * fades as a mute does; its notes play on, unheard) */
    t->att = a < to ? (to - a > MUTE_STEP ? a + MUTE_STEP : to) : (a - to > MUTE_STEP ? a - MUTE_STEP : to);
    return 32767 - t->att;
}

/* ---- DUCK: every kick (the drum track's KICK / KICK 2) dips the synth parts, which come back over an
 * eighth note: depth G_DUCK, the curve (1 - t / T)^2. drum_on sets drums.kick. */
static struct {
    uint32_t t;                                         /* units since the kick */
    int32_t g0, g1;                                     /* the parts' gain at the block start, end (Q15) */
} duck = {0xFFFFFFFFu, 32767, 32767};

static void duck_block(uint32_t adv)
{
    int32_t depth = song.g[G_DUCK] * 258, x;
    uint32_t len = BEAT_U / 2u;
    duck.g0 = duck.g1;
    if (drums.kick) {
        drums.kick = 0;
        duck.t = 0;
    }
    if (!depth || duck.t >= len) {
        duck.g1 = 32767;
        return;
    }
    x = 32767 - (int32_t)((duck.t << 10) / (len >> 5));      /* 1 - t / T, Q15 (t < len < 2^21) */
    if (x < 0)
        x = 0;
    duck.g1 = 32767 - mulq15(depth, mulq15(x, x));
    duck.t = duck.t + adv < duck.t ? 0xFFFFFFFFu : duck.t + adv;
}

/* ---- the DJ filter: v < 0 a low-pass closing, > 0 a high-pass opening, 0 off. The cutoff glides
 * to the knob (no zipper); at 0 it opens fully, then the filter is bypassed. (Wave 8, Ben 22 Nov 2026: "cut the spare
 * filters": the master's (GLO > MASTER FILT) and the synth tracks' hidden one (MIDI CC 74, now the voice filter's CUTOFF) are
 * gone; PERFORM's LP and HP do that job.) The drum track's FILTER (P_TFLT, its FX tab): its left, right, reverb send and,
 * 2.5, delay send. (29 Nov 2026, Ben: "FILTER (DJ sweep: centre clean, left low-pass, right high-pass)") the whole mix's
 * again, on HOME's FX position only (G_FILT, kept with the project) */
typedef struct {
    int32_t cut;                                        /* now, 0..127 << 8 (CUTOFF_HZ index) */
    int8_t mode;                                        /* -1 LP, 1 HP, 0 off */
    uint8_t seed;                                       /* (2.6) bit per channel: the LP's state from its next sample */
    int32_t z[4][2];                                    /* the SVF states, per channel */
} djf_t;
static djf_t tflt_dr;                                  /* (the drum track's; wave 8: one, was one a track and the master's) */
static djf_t djf_mix;                                  /* (29 Nov 2026) the whole mix's again: HOME's FX position, FILTER */

/* the knob v -> this block's coefficients in *c; 0 = bypassed (nothing to do) */
static int djf_block(djf_t *f, int32_t v, tsvf_t *c)
{
    int32_t to;
    if (v < 0 && f->mode >= 0) {                        /* (switching side: from open) */
        f->mode = -1;
        f->cut = 127 << 8;
        memset(f->z, 0, sizeof f->z);
        f->seed = 15;                                   /* (2.6) the low-pass starts where the signal is: from rest
                                                         * its output began at 0 under a sounding note (a click) */
    } else if (v > 0 && f->mode <= 0) {
        f->mode = 1;
        f->cut = 0;
        memset(f->z, 0, sizeof f->z);
    }
    if (!f->mode)
        return 0;
    to = f->mode < 0 ? (v < 0 ? (127 << 8) + v * 90 * 4 : 127 << 8) : (v > 0 ? v * 90 * 4 : 0);
    f->cut += clamp(to - f->cut, -384, 384);            /* ~1.5 index a block */
    if (!v && f->cut == to) {
        f->mode = 0;                                    /* fully open again: off */
        return 0;
    }
    tsvf_coef(c, f->cut, 40);
    return 1;
}
/* n samples of channel ch through the filter (x within +-140000) */
static void djf_run(djf_t *f, const tsvf_t *c, int32_t *b, uint32_t n, uint32_t ch)
{
    uint32_t i;
    int32_t *z = f->z[ch];
    if ((f->seed >> ch) & 1u) {
        f->seed &= (uint8_t)~(1u << ch);
        if (f->mode < 0 && n) {
            z[0] = 0;                                   /* at rest on this input: the output is it (DC: exact) */
            z[1] = clamp(b[0], -140000, 140000);
        }
    }
    for (i = 0; i < n; i++) {
        int32_t x = clamp(b[i], -140000, 140000), y = tsvf_lp(c, x, &z[0], &z[1]);
        b[i] = f->mode < 0 ? y : x - y;
    }
}
/* a track's filter on a signal at 4x its level (b >> 2 into the filter's range, back << 2) */
static void tflt_run(djf_t *f, const tsvf_t *c, int32_t *b, uint32_t n, uint32_t ch)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        b[i] >>= 2;
    djf_run(f, c, b, n, ch);
    for (i = 0; i < n; i++)
        b[i] <<= 2;
}

/* INSERT (SLOOP 2.6, after Felucca 1.5 by Leo Kuroshita, Discussions #78 and #177): one effect per track, after DIST
 * and before the SLICER, with a dry / wet MIX. TYPE (P_ITYPE, N_ITYPE; stored, append-only) and its three values A B C
 * (P_IA .. P_IC, what they mean: params.c ins_desc):
 *   SOFT HARD FOLD FUZZ  DRIVE (1x .. ~13x, squared), TONE (two one-pole low-passes at F_CUTOFF), LEVEL (F_DB, as the
 *                        track's LEVEL: 112 is 0 dB). A slow low cut in front (~27 Hz), a DC blocker after (FUZZ is
 *                        lopsided). SOFT tanh, HARD a flat clip at a voice's level, FOLD a triangle folder (the wave
 *                        reflected at +-16384: every fold more harmonics), FUZZ a hard top and a soft, halved bottom;
 *   CRUSH                BITS (1 .. 16, of a voice's full scale), RATE (a held sample, 689 Hz .. 44.1 kHz, INS_HOLD:
 *                        aliasing as the old samplers), LPF (two one-pole low-passes at F_CUTOFF after them);
 *   PHASR                RATE (F_LFOHZ), DEPTH (the sweep around ~850 Hz: 0 still .. the whole 150 Hz .. 4.8 kHz),
 *                        FDBK (0 .. 0.7): four all-pass stages, mono, per track;
 *   FLANG CHOR           RATE, DEPTH, FDBK: a 256-sample line per track (5.8 ms); FLANG swept 0.25 .. 5 ms (a squared
 *                        triangle), feedback 0 .. 0.85; CHOR a sine around 3.2 ms (+-2.3 ms at DEPTH 127), feedback
 *                        0 .. 0.4. A DC blocker on the swept copy (a clipped loud input is lopsided).
 * The swept ones are the pedals': their wet is (dry + swept) / 2, the notches need both, so MIX 100 % is the whole
 * effect and less a lighter one. MIX (P_IMIX) blends dry and wet linearly; MIX 0 or TYPE OFF: the track bit for bit
 * as before (nothing runs). MIX glides (2.9 ms, SL_SLOPE); a TYPE change fades the old one out, clears the state,
 * fades the new one in; so does a start from MIX 0 (no stale line or filter).
 * The drum track (SLOOP): its left, right, reverb send and delay send each through their own state, the same settings
 * (fx.c mix_block). State in RAM (.bss): 580 B a channel; noinline, its own loops */
enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS, IT_N,
       IT_DIST = IT_N, IT_EQ, IT_VOWEL };       /* (wave 5: the FX slots' own, past the INSERT's stored list) */
_Static_assert(IT_N == sizeof N_ITYPE / sizeof N_ITYPE[0], "the INSERT's types as params.c names them");
#define IL_LEN 256u                     /* FLANG / CHOR: the line, samples (a power of 2: masked) */
#define PH_ST 4u                        /* PHASR: all-pass stages (two notches, the classic pedal's) */
static const uint8_t INS_HOLD[16] = {64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1};   /* CRUSH RATE */
/* PHASR: the stages' coefficient over the sweep (Q14), 33 points */
static const int16_t PH_A[33] = {
    -16038, -15998, -15955, -15906, -15853, -15793, -15727, -15653, -15572, -15481, -15381, -15270, -15147, -15012,
    -14862, -14696, -14514, -14313, -14092, -13849, -13582, -13290, -12970, -12621, -12240, -11825, -11375, -10886,
    -10356, -9784, -9166, -8500, -7783,
};
typedef struct {
    int32_t w;                          /* the wet share now, Q15 */
    uint8_t type;                       /* the type running */
    uint8_t cnt;                        /* CRUSH: samples left of the held one */
    uint16_t wp;                        /* FLANG / CHOR: the line's next write */
    uint32_t ph;                        /* the sweep's phase */
    int32_t hp, lp1, lp2, dc, hold;     /* low cut (Q8), the two low-passes, DC blocker (Q8), CRUSH's held sample */
    int32_t px[PH_ST], py[PH_ST], fb;   /* PHASR: each stage's last input and output, the fed back */
    int16_t *line;                      /* FLANG / CHOR: the line (IL_LEN), at a quarter (headroom); 0: none */
} ins_t;
/* (in .bss, not the pool: tools/build.py keeps 8 KiB of the pool spare). (PHEBUS wave 5) the drum track's INSERT: its L, R,
 * REV, DLY, a line each; a voice's three FX slots (xs_run): a state each, and one line a voice (a FLANGER needs it: one
 * FLANGER a voice, as one DELAY, one REVERB, one CHORUS) */
static int16_t ins_lines[4u + NPART][IL_LEN];
static ins_t ins[4u] = {{.line = ins_lines[0]}, {.line = ins_lines[1]}, {.line = ins_lines[2]}, {.line = ins_lines[3]}};
#define INS_D0 0u                                /* (ins[]: the drum track's) */
static ins_t xst[NPART][NXSLOT];

static inline int32_t ins_mixq(int32_t m) { return m >= 127 ? 32768 : m <= 0 ? 0 : m * 258; }   /* MIX -> Q15 */
static inline int32_t ins_mix(int32_t x, int32_t y, int32_t w) { return w == 32768 ? y : x + mulq16(y - x, (uint32_t)w << 1); }
static inline uint32_t ins_tri(uint32_t q) { uint32_t t = q >> 16; return t < 32768u ? t << 1 : (65535u - t) << 1; }
/* the one-pole low-pass (topology-preserving) coefficient of cutoff index c, Q16: G = g / (1 + g), g = tan(pi fc / FS) */
static int32_t ins_lpk(int32_t c)
{
    uint32_t g = SVF_G[clamp(c, 0, 127)];
    return (int32_t)((g << 16) / (4096u + g));
}
/* the drives' and CRUSH's shape of v (a voice's full scale 32768; v already through DRIVE) */
static inline int32_t ins_shape(uint32_t ty, int32_t v, uint32_t sh)
{
    switch (ty) {
    case IT_SOFT:
        return softclip(v);
    case IT_HARD:
        return clamp(v, -24000, 24000);
    case IT_FOLD: {
        int32_t u = (int32_t)((uint32_t)(v + 16384) & 0xFFFFu) - 32768;   /* a triangle of period 65536: +-16384 */
        u = 16384 - (u < 0 ? -u : u);
        return u + (u >> 1);                            /* x 1.5 (no divide) */
    }
    case IT_FUZZ:
        return v > 0 ? (v > 20000 ? 20000 : v) : softclip(v) >> 1;
    case IT_CRUSH:                                      /* sh: 16 - BITS; to the nearest step */
        return sh ? ((v + (1 << (sh - 1u))) >> sh) << sh : v;
    default:
        return v;
    }
}
static inline uint32_t ins_bits_sh(int32_t a) { return 15u - (uint32_t)(clamp(a, 0, 127) >> 3); }   /* BITS 1..16 */

/* SOFT .. FUZZ: low cut -> DRIVE -> shape -> TONE -> LEVEL -> DC blocker; CRUSH: held sample -> bits -> LPF. The state
 * in locals for the block (b may alias it as far as the compiler knows: no load / store a sample), written back */
static __attribute__((noinline)) void ins_drive(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, ty = s->type, sh = ins_bits_sh(q[0]);
    uint32_t hold = INS_HOLD[clamp(q[1], 0, 127) >> 3];
    int32_t a = clamp(q[0], 0, 127), g = 4096 + a * a * 3;   /* DRIVE, Q12: 1x .. 12.8x, gentle at first */
    int32_t w = s->w, lp1 = s->lp1, lp2 = s->lp2, x, y, v;
    if (ty == IT_CRUSH) {
        uint32_t k = (uint32_t)ins_lpk(q[2]), cnt = s->cnt;
        int32_t hd = s->hold;
        for (i = 0; i < n; i++) {
            x = b[i];
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            if (!cnt) {
                hd = ins_shape(IT_CRUSH, clamp(x, -262144, 262143), sh);
                cnt = hold;
            }
            cnt--;
            y = hd << 4;                                /* (x16: the low cutoffs' rounding leaves no offset) */
            v = mulq16(y - lp1, k);                     /* LPF: two one-pole low-passes */
            y = v + lp1;
            lp1 = y + v;
            v = mulq16(y - lp2, k);
            y = v + lp2;
            lp2 = y + v;
            b[i] = ins_mix(x, (y + 8) >> 4, w);
        }
        s->cnt = (uint8_t)cnt;
        s->hold = hd;
    } else {
        uint32_t k = (uint32_t)ins_lpk(q[1]);
        int32_t lvl = LEVEL_Q12[q[2] & 127], hp = s->hp, dc = s->dc;
        for (i = 0; i < n; i++) {
            x = b[i];
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            hp += ((x << 8) - hp) >> 8;                 /* ~27 Hz low cut (Q8: no offset left by the rounding) */
            v = clamp(x - (hp >> 8), -230000, 230000);
            y = ins_shape(ty, ((v >> 3) * g) >> 9, 0) << 4;   /* (>> 3 first: 32 bits; x16 as CRUSH) */
            v = mulq16(y - lp1, k);                     /* TONE: two one-pole low-passes */
            y = v + lp1;
            lp1 = y + v;
            v = mulq16(y - lp2, k);
            y = v + lp2;
            lp2 = y + v;
            y = (((y + 8) >> 4) * lvl) >> 12;           /* LEVEL */
            dc += ((y << 8) - dc) >> 9;                 /* DC blocker, ~14 Hz (FUZZ's lopsided halves) */
            b[i] = ins_mix(x, y - (dc >> 8), w);
        }
        s->hp = hp;
        s->dc = dc;
    }
    s->w = w;
    s->lp1 = lp1;
    s->lp2 = lp2;
}

/* PHASR, FLANG, CHOR: the sweep at RATE (one LFO per state), DEPTH, FDBK; the state in locals for the block */
static __attribute__((noinline)) void ins_swept(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, inc = LFO_INC[clamp(q[0], 0, 127)] / CTL, dep = (uint32_t)clamp(q[1], 0, 127);
    int32_t c = clamp(q[2], 0, 127), w = s->w, dc = s->dc;
    if (s->type == IT_PHASER) {                         /* the coefficients a block at a time (at its middle) */
        uint32_t tr = ins_tri(s->ph + (n >> 1) * inc), q = 32768u + (uint32_t)(((int32_t)tr - 32768) * (int32_t)dep / 127);
        int32_t a = PH_A[q >> 11] + (((PH_A[(q >> 11) + 1u] - PH_A[q >> 11]) * (int32_t)(q & 2047u)) >> 11);
        int32_t fbk = c * 180, fb = s->fb;              /* 0 .. 0.7, Q15 */
        int32_t x0 = s->px[0], x1 = s->px[1], x2 = s->px[2], x3 = s->px[3];
        int32_t y0 = s->py[0], y1 = s->py[1], y2 = s->py[2], y3 = s->py[3];
        _Static_assert(PH_ST == 4u, "ins_swept: four all-pass stages");
        for (i = 0; i < n; i++) {
            int32_t x = b[i], u = clamp((x + 4) >> 3, -16383, 16383) + ((fb * fbk + 16384) >> 15), y;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            /* y = a (u - y1) + u1, four times */
            y = clamp(x0 + ((a * (u - y0) + 8192) >> 14), -65535, 65535), x0 = u, y0 = y, u = y;
            y = clamp(x1 + ((a * (u - y1) + 8192) >> 14), -65535, 65535), x1 = u, y1 = y, u = y;
            y = clamp(x2 + ((a * (u - y2) + 8192) >> 14), -65535, 65535), x2 = u, y2 = y, u = y;
            y = clamp(x3 + ((a * (u - y3) + 8192) >> 14), -65535, 65535), x3 = u, y3 = y;
            fb = clamp(y, -32767, 32767);
            y <<= 2;                                    /* (y: at an eighth) */
            dc += ((y << 8) - dc) >> 9;                 /* DC blocker, ~14 Hz (a clipped loud input is lopsided) */
            b[i] = ins_mix(x, (x >> 1) + y - (dc >> 8), w);   /* (dry + all-passed) / 2 */
        }
        s->px[0] = x0, s->px[1] = x1, s->px[2] = x2, s->px[3] = x3;
        s->py[0] = y0, s->py[1] = y1, s->py[2] = y2, s->py[3] = y3;
        s->fb = fb;
        s->ph += n * inc;
    } else {
        int32_t chorus = s->type == IT_CHORUS, fbk = c * (chorus ? 103 : 219);   /* 0 .. 0.4 / 0 .. 0.85, Q15 */
        uint32_t dq = dep * 516u, ph = s->ph, wp = s->wp; /* DEPTH, Q16 */
        int16_t *line = s->line;
        for (i = 0; i < n; i++, ph += inc) {
            int32_t x = b[i], r0, r1, v, fr;
            uint32_t d;                                 /* the delay, Q16 samples */
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            if (chorus) {
                d = (uint32_t)((140 << 16) + ((osc_sine(ph) * (int32_t)dep * 50) >> 5));   /* 3.2 +- 2.3 ms */
            } else {
                uint32_t tr = ins_tri(ph), sw = (tr * tr) >> 16;   /* longer near the short end */
                d = (11u << 16) + 209u * (((sw >> 1) * dq) >> 15);  /* 0.25 .. 5 ms */
            }
            r0 = (int32_t)(wp - (d >> 16)) & (int32_t)(IL_LEN - 1u);
            r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
            fr = (int32_t)((d >> 1) & 0x7FFFu);
            v = line[r0] + (((line[r1] - line[r0]) * fr) >> 15);
            line[wp] = (int16_t)clamp((x >> 2) + softclip(mulq15(v, fbk)), -32767, 32767);
            wp = (wp + 1u) & (IL_LEN - 1u);
            v <<= 1;                                    /* (v: at a quarter) */
            dc += ((v << 8) - dc) >> 9;                 /* DC blocker (the line's clip on a loud lopsided wave) */
            b[i] = ins_mix(x, (x >> 1) + v - (dc >> 8), w);   /* (dry + delayed) / 2 */
        }
        s->ph = ph;
        s->wp = (uint16_t)wp;
    }
    s->w = w;
    s->dc = dc;
}

/* (PHEBUS wave 5) DIST, the voice's own drive of before (an FX slot's type now): low cut -> drive (1x..9x) -> asymmetric soft
 * clip (a little bias: even harmonics) -> a tone low-pass that closes with the drive -> make-up gain, mixed by the slot's
 * AMOUNT. q: TONE (64: as it always was), DRIVE. At MIX 100 % and TONE 64 the sound of P_DIST before, sample for sample */
static __attribute__((noinline)) void ins_dist(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw)
{
    int32_t d = clamp(q[1], 0, 127), i, g, k, mk, bias = 2400, b0, w = s->w, hp = s->hp, l1 = s->lp1, l2 = s->lp2;
    if (!s->cnt) {                                      /* starting: no stale high-pass state (a thump) */
        s->cnt = 1;
        hp = b[0];
        l1 = l2 = 0;
    }
    g = 4096 + d * d * 2;                                /* Q12: 1x .. ~9x, gentle at first */
    k = clamp(32000 - d * 95 + (clamp(q[0], 0, 127) - 64) * 200, 1000, 32767);   /* tone: TONE 64 as before, up brighter */
    mk = 30000 - d * 120;                                /* make-up */
    b0 = softclip(bias);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], y, x0 = x;
        w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
        hp += (x - hp + 64) >> 7;                        /* ~55 Hz low cut: keep the bass out of the clipper */
        x = clamp(x - hp, -230000, 230000);             /* (x >> 2) * g fits 32 bits; the clip is flat out there */
        y = softclip(MULQ12R(x, g, 2) + bias) - b0;
        l1 += mulq15(y - l1, k);                         /* two poles: tames the fizz */
        l2 += mulq15(l1 - l2, k);
        b[i] = ins_mix(x0, mulq15(l2, mk), w);
    }
    s->w = w, s->hp = hp, s->lp1 = l1, s->lp2 = l2;
}
/* (wave 5) EQ: three bands, the split of two one-pole low-passes (~250 Hz, ~3.5 kHz): LOW, MID, HIGH each -12 .. +12 dB (64:
 * 0 dB). All three at 64: nothing runs (xs_on) */
static const uint16_t EQ_G[33] = {   /* Q12 gain of -12 .. +12 dB in 33 steps (0.75 dB) */
    1030, 1124, 1227, 1339, 1462, 1596, 1742, 1902, 2076, 2266, 2473, 2700, 2947, 3217, 3512, 3833, 4096,
    4471, 4881, 5328, 5816, 6349, 6930, 7565, 8258, 9014, 9840, 10741, 11725, 12799, 13971, 15251, 16302};
static int32_t eq_gain(int32_t v)
{
    uint32_t q = (uint32_t)clamp(v, 0, 128) * 32u, i = q >> 7;
    return i >= 32u ? EQ_G[32] : EQ_G[i] + (((EQ_G[i + 1u] - EQ_G[i]) * (int32_t)(q & 127u)) >> 7);
}
static __attribute__((noinline)) void ins_eq(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw)
{
    int32_t gl = eq_gain(q[0]), gm = eq_gain(q[1]), gh = eq_gain(q[2]), w = s->w, l1 = s->lp1, l2 = s->lp2;
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t x = b[i], lo, hi, y;
        w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
        l1 += mulq15(x - l1, 1147);                      /* ~250 Hz */
        l2 += mulq15(x - l2, 12870);                     /* ~3.5 kHz */
        lo = l1, hi = x - l2;
        y = MULQ12R(lo, gl, 2) + MULQ12R(l2 - l1, gm, 2) + MULQ12R(hi, gh, 2);
        b[i] = ins_mix(x, y, w);
    }
    s->w = w, s->lp1 = l1, s->lp2 = l2;
}

/* (29 Nov 2026, Ben's pick "Add VOWEL slot, drop SPEECH": "a programmable formant filter") VOWEL: PERFORM's VOWEL pad (punch.c)
 * as an FX slot, in fixed point: three band-passes on the first three formants of U O A E I (the pad keeps two), the knob morphing
 * smoothly between them (the pad's tables for F1 and F2, the standard F3), RESO their sharpness, RATE a sweep U to I and back over a tempo-synced span (OFF: still; on the song's
 * grid while it plays, at its tempo while stopped), MIX dry / wet. Each formant a trapezoidal SVF (A. Simper; dsp.c tsvf_lp)
 * in the form v1 = a1 (ic1 + g (x - ic2)), v2 = ic2 + g v1: g in Q16, a1 in Q13, so the low formants keep their precision. The
 * coefficients a block at a time, the vowel gliding there (a one-pole, about 6 ms). The state in ins_t: px[0..1], py[0..1]
 * and lp1, lp2 the three filters', hold the vowel now (Q16 of 0 U .. 65536 I), ph the free sweep's phase, cnt 1 once started */
static const uint16_t VOW_F1Q[5] = {11930, 15258, 16538, 14874, 11366};   /* punch.c VOW_F1, VOW_F2 in Q8 of CUTOFF_HZ's scale */
static const uint16_t VOW_F2Q[5] = {17434, 17254, 18611, 21325, 22451};
static const uint16_t VOW_F3Q[5] = {22332, 22711, 22775, 23003, 23862};   /* F3: 2240 2410 2440 2550 3010 Hz */
static int32_t vow_g(int32_t c8)                        /* g = tan(pi fc / FS) of cutoff index c8 (Q8), Q16 */
{
    uint32_t i = (uint32_t)clamp(c8, 0, 126 << 8) >> 8, f, x, x2;
    f = CUTOFF_HZ[i] + (((uint32_t)(CUTOFF_HZ[i + 1u] - CUTOFF_HZ[i]) * ((uint32_t)c8 & 255u)) >> 8);
    x = (f * 4781u) >> 10;                              /* pi f / FS, Q16 */
    x2 = (x * x) >> 16;
    return (int32_t)clamp((int32_t)(x + ((((x2 * x) >> 16) * 21845u) >> 16)), 1, 11000);   /* + x^3 / 3 */
}
static __attribute__((noinline)) void ins_vowel(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw)
{
    int32_t pos = clamp(q[0], 0, 127) * 1024 / 127, tgt = pos, a, fr, g1, g2, g3, a1, a2, a3, k, kk, i;
    int32_t w = s->w, c0 = s->px[0], c1 = s->px[1], d0 = s->py[0], d1 = s->py[1], h0 = s->lp1, h1 = s->lp2;
    uint32_t r = (uint32_t)clamp(q[2], 0, 127) * 6u >> 7;   /* RATE: OFF 1/4 1/2 1/1 2/1 4/1 (params.c N_VRATE's split) */
    if (r) {                                            /* the sweep's phase over 4 << (r - 1) 16ths, Q16 */
        uint32_t lg = r + 1u, ph16;
        if (song.playing) {
            uint32_t qq = BEAT_U / 4u, u = clk_beat * 4u + clk_pos / qq, f16 = (((clk_pos % qq) >> 1) * 6493u) >> 15;
            ph16 = (((u & ((1u << lg) - 1u)) << 16) + f16) >> lg;
            s->ph = ph16 << 16;
        } else {
            ph16 = s->ph >> 16;
            s->ph += n * (((uint32_t)song.g[G_BPM] * 1623u) >> (lg - 2u));
        }
        ph16 = (ph16 + (uint32_t)pos * 32u) & 0xFFFFu;   /* (from the vowel the knob is on) */
        tgt = (int32_t)(ph16 < 32768u ? ph16 : 65536u - ph16) >> 5;
    }
    if (!s->cnt) {                                      /* starting: on the vowel at once */
        s->cnt = 1;
        s->hold = tgt << 6;
    }
    s->hold += ((tgt << 6) - s->hold) >> 3;
    pos = s->hold >> 6;
    a = pos >> 8 > 3 ? 3 : pos >> 8, fr = pos - (a << 8);
    g1 = vow_g(VOW_F1Q[a] + (((VOW_F1Q[a + 1] - VOW_F1Q[a]) * fr) >> 8));
    g2 = vow_g(VOW_F2Q[a] + (((VOW_F2Q[a + 1] - VOW_F2Q[a]) * fr) >> 8));
    g3 = vow_g(VOW_F3Q[a] + (((VOW_F3Q[a + 1] - VOW_F3Q[a]) * fr) >> 8));
    k = 32768 - clamp(q[1], 0, 127) * 27525 / 127;      /* the damping, Q16: 0.5 .. 0.08 (the pad's) */
    kk = (k * 6 / 5) >> 4;                              /* x 1.2 (the pad's), Q12: the band-passes' peaks at 1.2 */
    a1 = (int32_t)((8192u << 16) / (uint32_t)(65536 + ((g1 * (g1 + k)) >> 16)));
    a2 = (int32_t)((8192u << 16) / (uint32_t)(65536 + ((g2 * (g2 + k)) >> 16)));
    a3 = (int32_t)((8192u << 16) / (uint32_t)(65536 + ((g3 * (g3 + k)) >> 16)));
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], u = clamp(x, -262144, 262143) >> 3, v1, v2, e1, e2, f1, f2;
        w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
        v1 = ((c0 + ((g1 * (u - c1)) >> 16)) * a1) >> 13;   /* F1 */
        v2 = c1 + ((g1 * v1) >> 16);
        c0 = clamp(2 * v1 - c0, -150000, 150000);
        c1 = clamp(2 * v2 - c1, -150000, 150000);
        e1 = ((d0 + ((g2 * (u - d1)) >> 16)) * a2) >> 13;   /* F2 */
        e2 = d1 + ((g2 * e1) >> 16);
        d0 = clamp(2 * e1 - d0, -150000, 150000);
        d1 = clamp(2 * e2 - d1, -150000, 150000);
        f1 = ((h0 + ((g3 * (u - h1)) >> 16)) * a3) >> 13;   /* F3 */
        f2 = h1 + ((g3 * f1) >> 16);
        h0 = clamp(2 * f1 - h0, -150000, 150000);
        h1 = clamp(2 * f2 - h1, -150000, 150000);
        b[i] = ins_mix(x, ((v1 + (((e1 >> 2) * 19661) >> 13) + (((f1 >> 2) * 11469) >> 13)) * kk) >> 9, w);   /* F1 + 0.6 F2 (the pad's) + 0.35 F3, x 8 back */
    }
    s->w = w, s->px[0] = c0, s->px[1] = c1, s->py[0] = d0, s->py[1] = d1, s->lp1 = h0, s->lp2 = h1;
}

/* an effect of type ty (IT_*) and values q (A B C), mixed by mix (0..127), on one channel b through state s: 1 while it runs
 * (or fades out); 0: dry, bit for bit. A TYPE change fades the old one out, then the new one starts from rest */
static __attribute__((noinline)) int ins_run_q(ins_t *s, int32_t ty, const int16_t *q, int32_t mix, int32_t *b, uint32_t n)
{
    int32_t tw;
    if (s->type != ty && !s->w)                         /* faded out: the new type from rest */
        s->type = (uint8_t)ty;
    tw = s->type == ty && ty ? ins_mixq(mix) : 0;
    if (!s->w) {
        int16_t *ln = s->line;
        if (!tw)
            return 0;                                   /* dry: bit for bit */
        memset(s, 0, sizeof *s);                        /* starting: no stale line or filter */
        s->line = ln;
        if (ln)
            memset(ln, 0, IL_LEN * sizeof ln[0]);
        s->type = (uint8_t)ty;
    }
    if (s->type == IT_DIST)
        ins_dist(s, q, b, n, tw);
    else if (s->type == IT_EQ)
        ins_eq(s, q, b, n, tw);
    else if (s->type == IT_VOWEL)
        ins_vowel(s, q, b, n, tw);
    else if (s->type >= IT_PHASER && (s->type != IT_FLANGER && s->type != IT_CHORUS ? 1 : s->line != 0))
        ins_swept(s, q, b, n, tw);
    else if (s->type < IT_PHASER)
        ins_drive(s, q, b, n, tw);
    return s->w != 0;
}
/* the drum track's INSERT of the settings p on one channel (drum_insert) */
static int ins_run(ins_t *s, const int16_t *p, int32_t *b, uint32_t n)
{
    int16_t q[3] = {p[P_IA], p[P_IB], p[P_IC]};
    return ins_run_q(s, clamp(p[P_ITYPE], 0, IT_N - 1), q, p[P_IMIX], b, n);
}

/* ---- (PHEBUS wave 5) a voice's three FX slots, in series after its oscillator and filter, before the SLICER and its level
 * (Ben, 21 Nov 2026: "FX slots"; mock-synth-fx-A), the MiniFreak's: each a TYPE and its TIME INTENSITY AMOUNT. The types
 * that run in the slot, with what their knobs are (params.c XS_DESC):
 *   DIST                 TONE DRIVE MIX (the voice's drive of before)
 *   SOFT HARD FOLD FUZZ  TONE DRIVE MIX (the INSERT's drives; LEVEL as its default)
 *   CRUSH                RATE BITS MIX (the INSERT's; its LPF as its default)
 *   PHASER FLANGER       RATE FDBK MIX (the INSERT's; DEPTH as its default; one FLANGER a voice: its line)
 *   EQ                   LOW MID HIGH (three bands)
 *   VOWEL                VOWEL RESO MIX, and RATE its fourth knob (P_XS4: ins_vowel)
 * (Wave 8, Ben 22 Nov 2026: "FX = whole mix only") the shared effects, CHORUS REVERB DELAY (one of each for every voice, their
 * settings the FX button's pages), are no slot types: each voice sends to all three at once, its SENDS page (P_DLY P_REV
 * P_CHOR, taken after the voice's level and pan as always). A slot OFF, or at MIX 0, costs nothing and is the voice bit for
 * bit */
static const uint8_t XT_IT[XT_N] = {IT_OFF, IT_OFF, IT_PHASER, IT_FLANGER, IT_OFF, IT_OFF, IT_DIST, IT_SOFT, IT_HARD,
                                    IT_FOLD, IT_FUZZ, IT_CRUSH, IT_EQ, IT_VOWEL};
/* slot k of track t: its effect's IT_* type (shared, OFF: IT_OFF) and its values A B C as the INSERT's code takes them, mix */
static int32_t xs_args(const track_t *t, uint32_t k, int16_t *q, int32_t *mix, int32_t amod)
{
    int32_t ty = clamp(t->p[P_XS(k, 0)], 0, XT_N - 1), it = XT_IT[ty];
    int32_t tm = t->p[P_XS(k, 1)], in = t->p[P_XS(k, 2)];
    *mix = clamp(t->p[P_XS(k, 3)] + amod, 0, 127);
    switch (it) {
    case IT_SOFT: case IT_HARD: case IT_FOLD: case IT_FUZZ:
        q[0] = (int16_t)in, q[1] = (int16_t)tm, q[2] = 96;   /* DRIVE, TONE, LEVEL (the INSERT's default) */
        break;
    case IT_CRUSH:
        q[0] = (int16_t)in, q[1] = (int16_t)tm, q[2] = 96;   /* BITS, RATE, LPF (its default) */
        break;
    case IT_PHASER: case IT_FLANGER:
        q[0] = (int16_t)tm, q[1] = 96, q[2] = (int16_t)in;   /* RATE, DEPTH (its default), FDBK */
        break;
    case IT_DIST:
        q[0] = (int16_t)tm, q[1] = (int16_t)in, q[2] = 0;    /* TONE, DRIVE */
        break;
    case IT_VOWEL:                                        /* VOWEL, RESO, (MIX) and RATE (the fourth knob) */
        q[0] = (int16_t)tm, q[1] = (int16_t)in, q[2] = t->p[P_XS4(k)];
        break;
    case IT_EQ:                                           /* LOW MID HIGH; flat: off */
        q[0] = (int16_t)tm, q[1] = (int16_t)in, q[2] = (int16_t)*mix;   /* (the matrix's FX column: HIGH) */
        *mix = q[0] == 64 && q[1] == 64 && q[2] == 64 ? 0 : 127;
        break;
    default:
        *mix = 0;
        break;
    }
    return it;
}
/* a slot runs in series (not OFF, not a shared effect's) */
static int xs_insert(const track_t *t, uint32_t k) { return XT_IT[clamp(t->p[P_XS(k, 0)], 0, XT_N - 1)] != IT_OFF; }
static int xs_any(const track_t *t)
{
    return xs_insert(t, 0) || xs_insert(t, 1) || xs_insert(t, 2);
}
/* the voice's send to a shared effect (ty: XT_CHORUS, XT_REVERB, XT_DELAY): its SENDS page's value (wave 8: always heard; an
 * assignable matrix column moves it as it moves any parameter) */
static int32_t xs_send(const track_t *t, int32_t ty) { return clamp(t->p[xs_send_id(ty)], 0, 127); }
/* the slots on a part's block b; amod: the matrix's FX1 FX2 FX3 now. 1 while one runs or fades out */
static int xs_run(track_t *t, int32_t *b, uint32_t n, const int32_t *amod)
{
    uint32_t k, ti = (uint32_t)(t - trk) % NPART;
    int run = 0;
    for (k = 0; k < NXSLOT; k++) {
        ins_t *s = &xst[ti][k];
        int16_t q[3];
        int32_t mix, it = xs_args(t, k, q, &mix, amod[k]);
        if (it == IT_FLANGER)
            s->line = ins_lines[4u + ti];               /* (the voice's one line) */
        else if (!s->w)
            s->line = 0;
        if (it == IT_OFF && !s->w)
            continue;
        run |= ins_run_q(s, it, q, it == IT_OFF ? 0 : mix, b, n);
    }
    return run;
}
static __attribute__((noinline)) void xs_rest(track_t *t)   /* every slot at rest at once (silent, a TYPE turned meanwhile) */
{
    uint32_t k, ti = (uint32_t)(t - trk) % NPART;
    for (k = 0; k < NXSLOT; k++) {
        memset(&xst[ti][k], 0, sizeof(ins_t));
    }
    t->ins_run = 0;
}

/* one synth part into the dry mix and the sends; a part with no voice sounding costs
 * the LFO tick and a cleared buffer only (after the DIST tail has run out) */
/* where a part's sound goes: the mix and the sends, its scratch block (KARMA_DUAL_CORE: CPU1 renders into buses of its
 * own, CPU0 adds them after; one core: the mix's own) */
typedef struct {
    int32_t *l, *r, *c, *d, *v, *b;
    int16_t *pnew;
} mixbus_t;
static int16_t pnew0[P_COUNT];
static const mixbus_t BUS0 = {mix_l, mix_r, send_c, send_d, send_r, part_buf, pnew0};
static void mix_part_run(track_t *t, uint32_t n, const mixbus_t *o);
/* (2.6) a preset's fade (voice.c sound_change): the whole part rendered with the sound it had, then the new one back */
static void mix_part_to(track_t *t, uint32_t n, const mixbus_t *o)
{
    if (!(t->pold && t->xf_on && t->xf)) {
        mix_part_run(t, n, o);
        return;
    }
    memcpy(o->pnew, t->p, sizeof pnew0);
    memcpy(t->p, t->p_old, sizeof t->p);
    mix_part_run(t, n, o);
    memcpy(t->p, o->pnew, sizeof pnew0);
}
static void mix_part(track_t *t, uint32_t n) { mix_part_to(t, n, &BUS0); }
#define STEM_Q11 181                            /* a part's stem: (L + R) x 181 / 2048, ~15 dB down (2026-10-28, Ariel: they came
                                                 * hot, the drums clipping, then 12 dB down. 3.0.5, 2026-11-07: PLAITS' SWARM
                                                 * at full scale in a pattern, the four summed to 1.6: white noise in Ariel's
                                                 * mix. 6 dB more was clean but low; 3 dB, Ariel's pick. The FX return with
                                                 * them. ((L + R) is under 2^22 here: x 181 fits 32 bits.) */
#define STEM_OF(x) (((x) * STEM_Q11) >> 11)
#if KARMA_DUAL_CORE
/* CPU1's job (2026-10-28, Ariel: a busy section overloaded one core): tracks 2 and 3 (ELEMENTS, PLAITS) into buses of its
 * own while CPU0 renders track 1 and the drums; CPU0 joins before the effects and adds them. What the two share is read
 * only, or the random numbers (a race there only changes which random number comes) */
#ifndef KARMA_CPU1_HEX                                  /* (3.1.5) the HEX voices on CPU1 again (3.1.3's, off in 3.1.4: tested on
                                                         * Ariel's FM-1, 2026-11-15, alone they are clean: KARMA_CPU1_HEX=1 FX=0
                                                         * played without the distortion, and the drums cost CPU0 65 us, not 200).
                                                         * The effects stay on CPU0: on CPU1 (3.1.3, KARMA_CPU1_FX=1) an FM-1
                                                         * distorted after a while, a clash the host cannot show (ThreadSanitizer
                                                         * finds none): to be found before they go back */
#define KARMA_CPU1_HEX 1
#endif
#ifndef KARMA_CPU1_FX
#define KARMA_CPU1_FX 0
#endif
#ifndef KARMA_CPU1_PX                                   /* (29 Nov 2026, Ben: "I never had fx distort there") PERFORM's colour
                                                         * effects: the right side on CPU1 after the parts' join, the left on
                                                         * CPU0 at the same time (punch.c px_sides). 0: both on CPU0, as before */
#define KARMA_CPU1_PX 1
#endif
#ifndef KARMA_FX_WAIT                                   /* (3.1.5 test 8) CPU0 runs the effects (on the last block's sends, as
                                                         * 3.1.3) in its wait for CPU1, not after the join: measured on Ariel's
                                                         * FM-1 (2026-11-17) CPU0 waited ~150 us a block for CPU1, then ran
                                                         * ~150 us of effects. One core does both: nothing shared with CPU1 */
#define KARMA_FX_WAIT 1
#endif
#if KARMA_CPU1_FX
#undef KARMA_FX_WAIT
#define KARMA_FX_WAIT 0
#endif
static int32_t w_l[CTL], w_r[CTL], w_c[CTL], w_d[CTL], w_v[CTL], w_b[CTL];
#if KARMA_CPU1_FX
#define FXP_C w_c                               /* (3.1.3: the last block's sends, between the blocks: fx_prev on CPU1, which
                                                 * reads them before its parts write this block's) */
#define FXP_D w_d
#define FXP_R w_v
#endif
static int16_t pnew1[P_COUNT];
static const mixbus_t BUS1 = {w_l, w_r, w_c, w_d, w_v, w_b, pnew1};
static uint8_t w_fx;                           /* (3.1.3) CPU1 runs the effects this block (fx_prev) */
static uint8_t w_hex;                          /* (3.1.3) CPU1 renders the HEX voices this block (drums.c drums_hex_pre) */
static uint32_t w_n, w_job;                     /* the block's length, the tracks CPU1 renders in it (bit k: track k + 1) */
/* the cores balanced (2026-10-28, Ariel): each part's render time (and the drums') is measured as it runs, a running
 * mean of ticks; after each block CPU0 picks the tracks CPU1 renders next so that the two finish together (the larger
 * of the two loads the least), a change only when it is clearly better (by 1/16: no back and forth) */
static uint32_t w_mask = 6u;                    /* tracks 2 and 3 to start */
#ifndef KARMA_BAL_MEAS
#define KARMA_BAL_MEAS 1                        /* (3.1.5 test 10) the split from the cores' measured finish times */
#endif
#if KARMA_BAL_MEAS
static volatile uint32_t w_end;                 /* (test 10) the tick CPU1's job ended */
static uint32_t w_t0;                           /* (30 Nov 2026) the tick CPU0 gave CPU1 its job (CPU0's) */
#endif
static uint32_t core_cost[NPART + 2];           /* ticks x 8: the three parts, the drums (a running mean: the console's) */
/* (3.0.4, 2026-11-06: Ariel's FM-1 moved its tracks between the cores every second or so: the 8-block mean swung from a
 * held note's cost to nothing between notes, and the split chased it.) The balance now takes each part's PEAK: up at
 * once to a block that cost more, down slowly (~0.4 s, 2^9 blocks), so a part is weighed by what it costs when it
 * sounds; and a split stays at least CORE_DWELL blocks */
/* (3.0.5, 2026-11-07: switching PLAITS presets with a song playing, the split went back and forth six times in five
 * seconds, each move a burst of late blocks and USB dropouts: a part that moves runs slowly a while on the other
 * core (its code not in that core's cache). A preset's set-up made one block cost far more, the split followed it,
 * then came back as the peak fell.) Now the peak rises by a quarter of the gap a block (~90 % in 8 blocks: a held
 * sound's cost, not one block's set-up), a split stays ~0.75 s, and a new one must be better by a quarter */
static uint32_t core_peak[NPART + 2];           /* ticks x 16: the parts, the drums on CPU0, (3.1.3) the HEX voices on CPU1 */
#define CORE_DWELL 1024u                        /* blocks (~0.75 s) */
/* (3.1.5) a part's peak is kept in CPU1's time: the same engine took CPU0 ~1.8 x as long, measured on an FM-1 (2026-11-15:
 * JUNO SUB 106 ~150 us a block on CPU1, 270 .. 330 on CPU0; ELEMENTS alike), CPU0 running far more code between (the
 * effects, the notes' starts, the mix, USB) and its interrupts. Weighed as one, the split left the heaviest part on
 * CPU0 at its CPU0 price: now a part on CPU0 counts CPU0_NUM / CPU0_DEN of its time, and CPU0's load the inverse */
#define CPU0_NUM 9u
#define CPU0_DEN 16u
static inline void cost_put(uint32_t k, uint32_t ticks)
{
    uint32_t c = ticks << 4, p = core_peak[k];
    core_cost[k] += ticks - (core_cost[k] >> 3);
    core_peak[k] = c >= p ? p + ((c - p) >> 2) : p - ((p - c) >> 9);
}
static inline void cost_put0(uint32_t k, uint32_t ticks)   /* (3.1.5) a part on CPU0: its peak in CPU1's time */
{
    cost_put(k, ticks * CPU0_NUM / CPU0_DEN);
}
static int32_t stem_buf[NTRK][CTL];            /* (below: USB STEMS) */
static uint8_t fx_stems;
static int32_t stem_pre1[CTL];                  /* CPU1's own (stem_take's is CPU0's) */
#endif
#if KARMA_DUAL_CORE && KARMA_FX_WAIT
static int32_t fxp_c[CTL], fxp_d[CTL], fxp_r[CTL];   /* (test 8) the last block's sends, held for CPU0's wait */
#define FXP_C fxp_c
#define FXP_D fxp_d
#define FXP_R fxp_r
#elif !KARMA_DUAL_CORE || !KARMA_CPU1_FX                /* (3.1.5) the effects on CPU0 (one core, or KARMA_CPU1_FX 0): on this
                                                 * block's sends, as 3.1.2, no block behind and no copy (3.1.4 held them in
                                                 * fxp_*: 512 B of RAM) */
#define FXP_C send_c
#define FXP_D send_d
#define FXP_R send_r
#endif
/* (3.1.3) the effects a block behind: the reverb, the delay and the chorus run on the last block's sends
 * (held in FXP_*) into wet_l / wet_r, which this block adds. Measured on an FM-1, they were 0.08 .. 0.16 ms of CPU0's
 * 0.73 ms block, after the join, with nothing beside them; now CPU1 runs them first in its job (one core: CPU0, the
 * same; the output does not depend on the split). Their return is 32 samples (0.73 ms) later than before */
static uint32_t fxp_n;                          /* the held sends' length (0: none yet) */
static void fx_prev(void)
{
    uint32_t i, n = fxp_n;
    if (!n) {
        for (i = 0; i < CTL; i++)
            wet_l[i] = wet_r[i] = 0;
        return;
    }
    fx_buses(FXP_C, FXP_D, FXP_R, wet_l, wet_r, n);
    for (i = n; i < CTL; i++)
        wet_l[i] = wet_r[i] = 0;
}
#if KARMA_DUAL_CORE
static volatile uint32_t cpu1_busy;             /* (30 Nov 2026) CPU1's ticks in its jobs (written by CPU1 alone; the LOAD screen) */
static uint32_t cpu0_wait;                      /* (30 Nov 2026) CPU0's ticks waiting for CPU1 at the join (CPU0's; the LOAD screen) */
static void core1_parts(void *ctx)
{
    uint32_t i, k, n = w_n, m = w_job, t0, tj;
    (void)ctx;
    tj = t0 = fm1_ticks();
    if (w_fx)                                   /* (3.1.3) the effects on the last block's sends (fx_prev), */
        fx_prev();
    if (w_hex)                                  /* .. the drums' HEX voices (CPU0 mixes them after the join) */
        drums_hex_pre(n);
    if (w_fx | w_hex)
        cost_put(NPART + 1u, fm1_ticks() - t0);   /* (CPU1's own work, for the balance) */
    for (i = 0; i < n; i++)
        w_l[i] = w_r[i] = w_c[i] = w_d[i] = w_v[i] = 0;
    for (k = 0; k < NPART; k++)
        if ((m >> k) & 1u) {
            t0 = fm1_ticks();
            if (fx_stems)                       /* USB STEMS: what this part adds to CPU1's bus, as stem_take */
                for (i = 0; i < n; i++)
                    stem_pre1[i] = w_l[i] + w_r[i];
            mix_part_to(&trk[k], n, &BUS1);
            if (fx_stems)
                for (i = 0; i < n; i++)
                    stem_buf[k][i] = STEM_OF(w_l[i] + w_r[i] - stem_pre1[i]);
            cost_put(k, fm1_ticks() - t0);
        }
#if KARMA_BAL_MEAS
    w_end = fm1_ticks();                        /* (test 10) when CPU1's job ended: CPU0 compares it with its own */
#endif
    cpu1_busy += fm1_ticks() - tj;
}
#if KARMA_BAL_MEAS
/* (3.1.5 test 10) the split from what the two cores did, not from adding up estimates (test 9 put all three tracks on
 * CPU1: one core running three engines is slower than their costs added).
 * (30 Nov 2026, Ben's FM-1: LOAD showed CPU0 63 % on average, peaks 88 %, CPU1 14 %: voice 1's chords on CPU0, the bass
 * and the lead on CPU1, and no single move could even them: voice 1 to CPU1 would have given CPU1 all three, which was
 * never allowed, and the bass or the lead back to CPU0 only made CPU0 slower.) Now each block CPU0 notes how long each
 * core took from the job's start: itself to its join (its parts, then the effects and the drums in its wait), CPU1 to its
 * job's end. Every CORE_DWELL blocks the split whose slower core would finish first is taken: any of the 7 (all three
 * parts on CPU1 too, CPU0 then running the effects and the drums alongside), each worked out from the means measured
 * and the parts' costs at each core's price, but never better than what that split measured when last used (bal_seen,
 * kept ~1 minute: a split that turned out slower is not tried again at once). A move must gain more than BAL_THR and an 8th:
 * no back and forth.
 * (4 Dec 2026, Ben: "Do all") a split tried and confirmed slower (no faster than the split it left) waits twice as long
 * each time before the next try: 1, 2, 4 .. 32 minutes, instead of a retry every minute that the parts' costs keep asking
 * for. The waits start again from a minute when a part's cost moves by more than an 8th, or a part's sound changes */
static uint32_t bal_s0, bal_s1, bal_n;          /* this window's sums of CPU0's and CPU1's times from the job's start (ticks) */
static uint32_t bal_seen[1u << NPART];          /* what each split measured last (the slower core's mean, ticks) */
static uint16_t bal_age[1u << NPART];           /* windows since (its hold, bal_hold_of: forgotten) */
static uint16_t bal_hold[1u << NPART];          /* windows a split confirmed slower is kept (0: never yet, BAL_KEEP) */
static uint8_t bal_from = 0xFFu;                /* the split the last move left (0xFF: no move at the last window) */
static uint8_t bal_ref_due, bal_ref_mask = 0xFFu;   /* the parts' costs to watch: taken a window after a confirmation, */
static int32_t bal_ref[NPART];                  /* under that split (bal_ref_mask; 0xFF: none) */
static uint32_t bal_sig;                        /* the parts' sounds (engine, preset) when last looked */
#define BAL_KEEP 80u                            /* windows (~1 minute: a split the parts' costs say is better but that
                                                 * measured slower is tried again at most once a minute, the first time) */
#define BAL_HOLD_MAX (BAL_KEEP << 5)            /* (~32 minutes) */
static uint32_t bal_hold_of(uint32_t m) { return bal_hold[m] ? bal_hold[m] : BAL_KEEP; }
#ifdef FM1_TICKS_PER_US
#define BAL_THR (40 * FM1_TICKS_PER_US)
#else
#define BAL_THR (40 * 24)
#endif
/* the split to take, from mask cur: m0, m1 the cores' mean times under cur, c1[k] part k's cost in CPU1's time (all ticks).
 * Returns cur when none is clearly better */
static uint32_t bal_pick(uint32_t cur, int32_t m0, int32_t m1, const int32_t *c1)
{
    uint32_t m, k, best = cur;
    int32_t now = m0 > m1 ? m0 : m1, bp = now;
    for (m = 1; m < (1u << NPART); m++) {
        int32_t p0 = m0, p1 = m1, p;
        if (m == cur)
            continue;
        for (k = 0; k < NPART; k++) {
            int32_t c0 = c1[k] * (int32_t)CPU0_DEN / (int32_t)CPU0_NUM;
            if ((cur >> k & 1u) && !(m >> k & 1u))
                p0 += c0, p1 -= c1[k];              /* to CPU0 */
            else if (!(cur >> k & 1u) && (m >> k & 1u))
                p0 -= c0, p1 += c1[k];              /* to CPU1 */
        }
        p0 = p0 < 0 ? 0 : p0;
        p1 = p1 < 0 ? 0 : p1;
        p = p0 > p1 ? p0 : p1;
        if (bal_age[m] < bal_hold_of(m) && (int32_t)bal_seen[m] > p)
            p = (int32_t)bal_seen[m];               /* (measured slower when last used) */
        if (p < bp)
            bp = p, best = m;
    }
    if (best != cur && (now - bp <= BAL_THR || bp * 8 >= now * 7))
        best = cur;
    return best;
}
/* a window's end under split cur: m0, m1 the cores' mean times, c1 the parts' costs (as bal_pick), sig the parts' sounds.
 * Returns the next split */
static uint32_t bal_window(uint32_t cur, int32_t m0, int32_t m1, const int32_t *c1, uint32_t sig)
{
    uint32_t k, slow = (uint32_t)(m0 > m1 ? m0 : m1), next, moved = 0;
    for (k = 0; k < (1u << NPART); k++)
        bal_age[k] = (uint16_t)(bal_age[k] < 65535u ? bal_age[k] + 1u : 65535u);
    if (bal_ref_mask == cur)                            /* a part's cost moved by more than an 8th (and 5 us) */
        for (k = 0; k < NPART; k++) {
            int32_t d = c1[k] - bal_ref[k];
            d = d < 0 ? -d : d;
            moved |= d * 8 > bal_ref[k] && d * 8 > BAL_THR;
        }
    if (moved || sig != bal_sig) {                      /* .. or a sound changed: the waits from a minute again */
        for (k = 0; k < (1u << NPART); k++)
            bal_hold[k] = 0;
        bal_ref_mask = 0xFFu, bal_ref_due = 0;
    }
    bal_sig = sig;
    if (bal_ref_due) {                                  /* (a window after the confirmation: back on the split it left) */
        for (k = 0; k < NPART; k++)
            bal_ref[k] = c1[k];
        bal_ref_mask = (uint8_t)cur, bal_ref_due = 0;
    }
    if (bal_from < (1u << NPART) && slow >= bal_seen[bal_from]) {   /* the move did not pay: confirmed slower */
        bal_hold[cur] = (uint16_t)(!bal_hold[cur] ? BAL_KEEP : bal_hold[cur] >= BAL_HOLD_MAX / 2u ? BAL_HOLD_MAX
                                                                                                  : bal_hold[cur] * 2u);
        bal_ref_due = 1;
    }
    bal_seen[cur] = slow;
    bal_age[cur] = 0;
    next = bal_pick(cur, m0, m1, c1);
    bal_from = (uint8_t)(next != cur ? cur : 0xFFu);
    return next;
}
static void core_balance(void)                  /* CPU0, after the join: the next block's split */
{
    static uint32_t since;
    uint32_t k, sig = 0;
    int32_t m0, m1, c1[NPART];
    if (++since < CORE_DWELL || bal_n < 64u)
        return;
    m0 = (int32_t)(bal_s0 / bal_n);
    m1 = (int32_t)(bal_s1 / bal_n);
    bal_s0 = bal_s1 = bal_n = 0;
    since = 0;
    for (k = 0; k < NPART; k++) {
        c1[k] = (int32_t)(core_peak[k] >> 4);
        sig = sig * 65599u + trk[k].engine * 256u + trk[k].preset;
    }
    w_mask = bal_window(w_mask, m0, m1, c1, sig);
}
#else
static void core_balance(void)                  /* CPU0, after the join: the next block's split */
{
    static uint32_t since;
    uint32_t m, best = w_mask, k, bl = 0xFFFFFFFFu, cur = 0;
    if (since < CORE_DWELL) {
        since++;
        return;
    }
    for (m = 1; m < (1u << NPART); m++) {               /* (CPU1 always has one: else nothing would measure it) */
        /* (3.1.3) the HEX voices are CPU1's; the drums' mix and the effects run after the join on CPU0 whatever the
         * split, so they weigh on neither side: the split only evens CPU0's parts against CPU1's job */
        uint32_t l0 = 0u, l1 = w_hex ? core_peak[NPART + 1u] : 0u, l;
        for (k = 0; k < NPART; k++)
            if ((m >> k) & 1u)
                l1 += core_peak[k];
            else
                l0 += core_peak[k];
        l0 = l0 * CPU0_DEN / CPU0_NUM + (w_hex ? 0u : core_peak[NPART]);   /* (3.1.5: CPU0's parts at CPU0's price) */
        l = l0 > l1 ? l0 : l1;
        if (m == w_mask)
            cur = l;
        if (l < bl)
            bl = l, best = m;
    }
    if (best != w_mask && bl + (cur >> 2) < cur) {     /* clearly better (by 1/4) */
        w_mask = best;
        since = 0;
    }
}
#endif
#endif
/* (PHEBUS wave 5) the matrix's part-wide destinations of track t now (modmx.c): PAN, FX1 FX2 FX3 into pm[0..3]; AS1 AS2 set on
 * t->p for the block (their values before into as_b, what was set into as_s; mx_part_end puts them back) */
static const param_desc_t *lock_desc(const track_t *t, uint32_t id);   /* (seq.c) */
/* (wave 11) up to MX_NAS assignable columns (each a parameter, hold to map's): those with a cell are set for the block */
typedef struct { int32_t pm[4]; uint8_t n, id[MX_NAS]; int16_t b[MX_NAS], s[MX_NAS]; } mxpart_t;
static void mx_part_begin(track_t *t, mxpart_t *x)
{
    uint32_t ti = (uint32_t)(t - trk), i;
    int32_t src[MS_N], as[MX_NAS];
    const mxt_t *m;
    x->pm[0] = x->pm[1] = x->pm[2] = x->pm[3] = 0;
    x->n = 0;
    if (ti >= NPART)
        return;
    m = &mxt[ti];
    {   /* (4 Dec 2026) no cell set (most sounds): nothing to work out */
        uint32_t any = 0;
        for (i = 0; i < MX_NCELL; i++)
            any |= m->c[i].at;
        if (!any)
            return;
    }
    memset(as, 0, sizeof as);
    memcpy(src, m->vs, sizeof src);
    src[MS_LFO1] = mulq15(t->lfo_val, t->lfo_fade);
    src[MS_LFO2] = m->l2val;
    for (i = 0; i < MX_NCELL; i++) {
        uint32_t at = m->c[i].at, s, d;
        int32_t a = m->c[i].amt;
        if (!at || at > MS_N * MD_N || !a)
            continue;
        s = (at - 1u) / MD_N, d = (at - 1u) % MD_N;
        if (mac_dep[ti] && s <= MS_PENV)                /* (wave 10) LFO + MASTER: the modulators' depth */
            a = (a * (64 + mac_dep[ti])) >> 6;
        if (d == MD_PAN)
            x->pm[0] += (src[s] * a) >> 9;              /* +-64 at full */
        else if (d >= MD_FX1 && d <= MD_FX3)
            x->pm[1u + d - MD_FX1] += (src[s] * a) >> 8;   /* +-128 */
        else if (d >= MD_AS1)
            as[d - MD_AS1] += src[s] * a;               /* (Q21: +- the whole range at full) */
    }
    for (i = 0; i < MX_NAS; i++) {
        uint32_t id = m->as[i] ? m->as[i] - 1u : P_COUNT, j = x->n;
        const param_desc_t *d;
        int32_t r;
        if (!as[i] || id >= P_COUNT || !p_lockable(id))
            continue;
        d = lock_desc(t, id);
        r = d->max - d->min;
        x->id[j] = (uint8_t)(id + 1u);
        x->b[j] = t->p[id];
        x->s[j] = (int16_t)clamp(x->b[j] + (int32_t)(((int64_t)as[i] * r + (1 << 20)) >> 21), d->min, d->max);
        t->p[id] = x->s[j];
        x->n++;
    }
}
static void mx_part_end(track_t *t, const mxpart_t *x)
{
    int i;
    for (i = (int)x->n - 1; i >= 0; i--)                /* back, unless the UI turned it meanwhile */
        if (x->id[i] && t->p[x->id[i] - 1u] == x->s[i])
            t->p[x->id[i] - 1u] = x->b[i];
}
static void mix_part_run2(track_t *t, uint32_t n, const mixbus_t *o, const int32_t *pm);
static void mix_part_run(track_t *t, uint32_t n, const mixbus_t *o)
{
    mxpart_t x;
    mx_part_begin(t, &x);
    mix_part_run2(t, n, o, x.pm);
    mx_part_end(t, &x);
}
static void mix_part_run2(track_t *t, uint32_t n, const mixbus_t *o, const int32_t *pm)
{
    int32_t *b = o->b;
    uint32_t i;
    int32_t g0 = 32767 - t->att, g1;
    if (t->att >= 32767 && trk_silent(t)) {             /* (3.1.3) muted (or another track soloed) all through: nothing
                                                         * heard, nothing computed (measured on an FM-1: muted tracks
                                                         * cost as much as playing ones). Its notes end, silently */
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &t->v[i];
            v->gate = 0;
            v->env = 0;
            v->stage = 0;
            v->kill = 0;
            v->active = 0;
        }
        t->nmono = 0;
        t->mono_note = 0;
        slicer_track(t, 0, n);                          /* (its step clock runs on) */
        return;
    }
    g1 = gain_next(t);
    if (track_render(t, b, n))
        t->tail = xs_any(t) ? 64 : 16, t->ins_xt = 0;   /* blocks of the FX slots' state to run out after the last voice
                                                         * (46 ms: a flanger's feedback) */
    else if ((!t->tail || !xs_any(t) || !--t->tail) && !slicer_busy(t) &&
             !(t->ins_run && t->ins_res > 16u && t->ins_xt < 255u && ++t->ins_xt)) {   /* (2.6: the slots' DC
                                                         * blockers run out first, up to 255 blocks more: no step) */
        slicer_track(t, 0, n);                          /* (the SLICER's step clock runs on) */
        if (t->ins_run && !xs_any(t))
            xs_rest(t);                                 /* every slot OFF while silent: no fade-out left for the next note */
        return;
    }
    if (!g0 && !g1) {                                   /* silent (MUTE / SOLO): the voices run, nothing is heard */
        slicer_track(t, 0, n);
        return;
    }
    {
        int32_t lvl = LEVEL_Q12[t->p[P_LEVEL] ? clamp(t->p[P_LEVEL] + t->p[P_ED_FX], 1, 127) : 0];   /* (+ the sound's trim: 1/2 dB steps, as LEVEL's) */
        int32_t pan = clamp(t->p[P_PAN] + pm[0], -64, 64);   /* (wave 5: + the matrix's PAN) */
        int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
        int32_t c = xs_send(t, XT_CHORUS) * 258, d = send_thr(xs_send(t, XT_DELAY) * 258, thr_dly),   /* (wave 8: */
                r = send_thr(xs_send(t, XT_REVERB) * 258, thr_rev);   /* the SENDS page's, always heard) */
        int32_t pk = t->peak;
        int32_t xmax = c > d ? c : d;
        int32_t ga = mulq15(g0, duck.g0), gb = mulq15(g1, duck.g1);   /* mute x duck, ramped over the block */
        xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);   /* sends: loud chords at a high LEVEL */
        if (xs_any(t) || t->ins_run) {                  /* (wave 5) the FX slots: all OFF, nothing */
            t->ins_run = (uint8_t)xs_run(t, b, n, pm + 1);
            t->ins_res = (uint16_t)(b[n - 1u] < 0 ? (-b[n - 1u] > 65535 ? 65535 : -b[n - 1u])
                                                  : (b[n - 1u] > 65535 ? 65535 : b[n - 1u]));   /* (its tail's end) */
        }
        slicer_track(t, b, n);                          /* slicer.c: before the level, pan and sends */
        int32_t lvl0 = t->lvl ? t->lvl : lvl, dl = (lvl - lvl0) >> CTL_LOG2;   /* a new sound's trim: ramped */
        t->lvl = lvl;
        for (i = 0; i < n; i++) {
            int32_t lv = lvl0 + dl * (int32_t)i, bi = b[i], x = MULQ12R(bi, lv, 2), a;   /* (3.0.4 after SLOOP 2.8.4)
                                                         * rounded, all of b: 8 loud voices in 32 bits as ((b >> 2) * lv) >> 10 was */
            int32_t xs, g = ga + (((gb - ga) * (int32_t)i) >> CTL_LOG2);
            if (g < 32767) {                            /* (always, at rest: mulq15(32767, 32767) is 32766) */
                g >>= 3;                                /* (Q12: no 32-bit overflow) */
                x = MULQ12R(x, g, 4);
            }
            a = x < 0 ? -x : x;
            xs = clamp(x, -xmax, xmax);                 /* sends: mulq15 would overflow */
            if (a > pk)
                pk = a;
            if (c)
                o->c[i] += mulq15(xs, c);
            if (d)
                o->d[i] += mulq15(xs, d);
            if (r)
                o->v[i] += mulq15(xs, r);
            o->l[i] += (x * (gl >> 4) + 128) >> 8;      /* (x may pass 2^19: PAN's Q12 to Q8, exact at rest; 3.0.4 after
                                                         * SLOOP 2.8.4: x >> 4 floored the part to 16 LSB) */
            o->r[i] += (x * (gr >> 4) + 128) >> 8;
        }
        t->peak = pk;
    }
}

/* ---- DUST: the master through an old sampler and a record. G_DUST 0..127 turns up together: drive
 * into a soft clip, a lower sample rate (held samples, 44.1 -> 11 kHz), fewer bits (15 -> 8), a
 * one-pole low-pass (open -> ~3 kHz), a little hiss and crackle. The hiss and the crackle are the
 * record turning: they fade in with PLAY and out (~0.1 s) at STOP, so a stopped SLOOP is silent.
 * Stereo, ~25 ops a sample. */
static struct {
    int32_t hl, hr, hn;                                 /* held samples, samples left to hold */
    int32_t ll, lr;                                     /* low-pass states */
    int32_t rnd, click;                                 /* noise state, a crackle decaying */
    int32_t bed;                                        /* hiss / crackle level, Q15: 0 stopped, 32767 playing */
} dust = {0, 0, 0, 0, 0, 0x2545F491, 0, 0};

static int32_t crush_bits(int32_t v, int32_t shift)    /* fewer bits, rounded toward 0: no DC from tails */
{
    return v >= 0 ? (v >> shift) << shift : -((-v >> shift) << shift);
}

static void dust_process(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t d = song.g[G_DUST], hold, shift, a, drive, hiss, i, bed0, bed1;
    uint32_t pc;
    if (!d) {
        dust.bed = 0;
        return;
    }
    hold = 1 + d * 3 / 127;
    shift = d / 18;
    a = 32767 - d * 165;                                /* one-pole coefficient, Q15 */
    drive = 4096 + d * 24;                              /* Q12: 1x .. 1.75x */
    hiss = d * 2;
    pc = (uint32_t)d * 7u;                              /* crackle: chance per sample, x 2^-22 */
    bed0 = dust.bed;                                    /* ~0.1 s from 0 to full (238 a block of 32) */
    bed1 = dust.bed = clamp(dust.bed + (song.playing ? 238 : -238), 0, 32767);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = l[i], y = r[i];
        int32_t bed = bed0 + (((bed1 - bed0) * i) >> CTL_LOG2);
        uint32_t nz = noise32(&dust.rnd);
        if (--dust.hn <= 0) {                           /* sample and hold, then the bits */
            dust.hn = hold;
            dust.hl = softclip(((x >> 2) * drive) >> 10);
            dust.hr = softclip(((y >> 2) * drive) >> 10);
            if (shift) {
                dust.hl = crush_bits(dust.hl, shift);
                dust.hr = crush_bits(dust.hr, shift);
            }
        }
        dust.ll += mulq15(dust.hl - dust.ll, a);
        dust.lr += mulq15(dust.hr - dust.lr, a);
        if ((nz >> 10) < pc)                            /* a speck of dust */
            dust.click = mulq15(((int32_t)(nz & 0x3FFu) - 512) * d / 8, bed);
        x = dust.ll + dust.click + mulq15(((int32_t)(nz >> 16) - 32768) * hiss >> 15, bed);
        y = dust.lr + dust.click + mulq15(((int32_t)(nz & 0xFFFFu) - 32768) * hiss >> 15, bed);
        dust.click -= dust.click >> 2;
        l[i] = x;
        r[i] = y;
    }
}


#include "punch.c"            /* PUNCH-IN FX on the whole mix (FX held + a white key) */
static int32_t master_cur = -1;                        /* the volume knob, ramped per sample (no zipper) */
/* the drum track's INSERT (2.6): its left, right and the two sends, each through its own state, the same settings */
static void drum_insert(int32_t *l, int32_t *r, int32_t *v, int32_t *d, uint32_t n)
{
    track_t *t = TDRUM;
    int run;
    if (!(t->p[P_ITYPE] | t->ins_run))
        return;
    run = ins_run(&ins[INS_D0], t->p, l, n);
    run |= ins_run(&ins[INS_D0 + 1u], t->p, r, n);
    run |= ins_run(&ins[INS_D0 + 2u], t->p, v, n);
    run |= ins_run(&ins[INS_D0 + 3u], t->p, d, n);
    t->ins_run = (uint8_t)run;
}
/* KARMA 3.0, after JIANT FM 0.7.1 (Juan Jiant, GPL-3.0-only): menu USB AUDIO = STEMS, the USB audio input as 6
 * channels (usb.c uac_tap6): each track mono (its LEVEL, DIST, SLICER, INSERT, FILTER and MUTE in, its PAN not: what
 * it adds to the dry mix, L + R halved), tracks 1..3 then the drums, and the FX return L R (the CHORUS, DELAY and
 * REVERB buses), all before the master (no DUST, punch-in, DJ filter, limiter or MASTER: the
 * mix's own scale); the metronome in none. fx_stems: this render feeds them (audio.c) */
static int32_t stem_buf[NTRK][CTL], stem_fx[2][CTL], stem_pre[CTL];
static uint8_t fx_stems;
#define UAC_STEMS_SRC 1
static __attribute__((noinline)) void stem_take(uint32_t k, uint32_t n, int post)
{
    uint32_t i;
    if (!post)
        for (i = 0; i < n; i++)
            stem_pre[i] = mix_l[i] + mix_r[i];
    else
        for (i = 0; i < n; i++)
            stem_buf[k][i] = STEM_OF(mix_l[i] + mix_r[i] - stem_pre[i]);
}

/* the drum track into the mix and its sends (mix_block): (3.1.3) after the parts' join when CPU1 renders their HEX voices; (30
 * Nov 2026) with none of them sounding, in CPU0's wait for CPU1 instead (integer sums: the same output whatever the order) */
static void mix_drums(uint32_t n)
{
    uint32_t i;
    if (fx_stems)
        stem_take(TRK_DRUM, n, 0);
    drums.a0 = TDRUM->att;                              /* the drum track's mute / solo fade */
    drums.a1 = 32767 - gain_next(TDRUM);
    {
        static int32_t dl[CTL], dr[CTL], dv[CTL], dd[CTL];
        tsvf_t fc;
        djf_t *f = &tflt_dr;
        dbp_l = mix_l, dbp_r = mix_r, dbp_v = send_r, dbp_d = send_d;   /* (KIT FX OFF: straight into the mix, drums.c) */
        if (n <= CTL && djf_block(f, TDRUM->p[P_TFLT], &fc)) {   /* the drum track's FILTER: left, right, the sends */
            for (i = 0; i < n; i++)
                dl[i] = dr[i] = dv[i] = dd[i] = 0;
            slicer_drums(dl, dr, dv, dd, n);
            drum_insert(dl, dr, dv, dd, n);
            tflt_run(f, &fc, dl, n, 0);
            tflt_run(f, &fc, dr, n, 1);
            tflt_run(f, &fc, dv, n, 2);
            tflt_run(f, &fc, dd, n, 3);
            for (i = 0; i < n; i++) {
                mix_l[i] += dl[i];
                mix_r[i] += dr[i];
                send_r[i] += dv[i];
                send_d[i] += dd[i];
            }
        } else if (n <= CTL && (TDRUM->p[P_ITYPE] | TDRUM->ins_run)) {   /* the INSERT (2.6), no FILTER */
            for (i = 0; i < n; i++)
                dl[i] = dr[i] = dv[i] = dd[i] = 0;
            slicer_drums(dl, dr, dv, dd, n);
            drum_insert(dl, dr, dv, dd, n);
            for (i = 0; i < n; i++) {
                mix_l[i] += dl[i];
                mix_r[i] += dr[i];
                send_r[i] += dv[i];
                send_d[i] += dd[i];
            }
        } else {
            slicer_drums(mix_l, mix_r, send_r, send_d, n);   /* drums_render, through the SLICER when on */
        }
        dbp_l = dbp_r = dbp_v = dbp_d = 0;
    }
    if (fx_stems)
        stem_take(TRK_DRUM, n, 1);                      /* the drums' stem */
}
/* the parts of mix_block (PROF marks each one's end: the drums' time, for the balance, is measured from the mark before
 * them). The host has no timer: 0 */
enum { PF_EVENTS, PF_T1, PF_T2, PF_T3, PF_DRUMS, PF_BUSES, PF_FXP, PF_OUT, PF_N };   /* (PF_FXP: the effects in the wait
                                                         * (KARMA_FX_WAIT) and the sends' copy; it was named for the cut CLOUD) */
#ifdef FM1_TICKS_PER_US
#define PROF_NOW() fm1_ticks()
#else
#define PROF_NOW() 0u
#endif
#define PROF(k) (prof_t0 = PROF_NOW())               /* (a part of the block ends: the drums' time below starts here) */
static void mix_block(int32_t *out, uint32_t n)
{
    uint32_t i, prof_t0 = PROF_NOW();
    int32_t m0, m1;
    int fx_done = 0;                                    /* (3.1.3) CPU1 ran this block's effects (fx_prev) */
    int fx_wait = 0;                                    /* (test 8) CPU0 ran them in its wait */
    int drums_done = 0;                                 /* (30 Nov 2026) CPU0 rendered the drums in its wait */
    for (i = 0; i < n; i++)
        send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = 0;
    {   /* REV / ECHO THROW (2.6; wave 6: PERFORM's VERB and ECHO pads, to their AMOUNT): the sends glide there and back
         * over ~12 ms (17 blocks); the pads as the block before left them (punch.c perf_block runs in events_block) */
        int32_t tr = perf.thr[0], td = perf.thr[1], sp = (int32_t)(fx_space > 100u ? 100u : fx_space) * 32767 / 100;
        tr = tr > sp ? tr : sp;                         /* (29 Nov 2026) HOME's SPACE: both throws held at least there */
        td = td > sp ? td : sp;
        thr_rev = thr_rev < tr ? (thr_rev + 1928 > tr ? tr : thr_rev + 1928) : (thr_rev - 1928 < tr ? tr : thr_rev - 1928);
        thr_dly = thr_dly < td ? (thr_dly + 1928 > td ? td : thr_dly + 1928) : (thr_dly - 1928 < td ? td : thr_dly - 1928);
        thr_fb = perf.fb;
    }
#if KARMA_PCOST
    {
        uint32_t ev_t0 = fm1_ticks();
        events_block(n);
        karma_pc_add(PC_EV_ALL, ev_t0);                 /* (3.1.5 test 13) */
    }
#else
    events_block(n);
#endif
    duck_block(n * (uint32_t)song.g[G_BPM]);
    PROF(PF_EVENTS);
#if KARMA_DUAL_CORE
    int w_on = 0;
    audio_worker_check();                               /* (a CPU1 that faulted or misread: retired, one core) */
    if (n <= CTL && w_mask) {                           /* (USB STEMS too: each core takes its parts' stems) */
        w_n = n;
        w_job = w_mask;
        w_hex = (uint8_t)(KARMA_CPU1_HEX && !(TDRUM->att >= 32767 && trk_silent(TDRUM)) && drums_hex_any());   /* (3.1.3:
                                                         * muted all through: nothing to render; 30 Nov 2026: none
                                                         * sounding, the drums are CPU0's, in its wait) */
        w_fx = KARMA_CPU1_FX;                           /* (3.1.3: the effects on the last block's sends, fx_prev) */
#if KARMA_BAL_MEAS
        w_t0 = fm1_ticks();                             /* (the cores' times from here: core_balance) */
#endif
        w_on = audio_worker_submit(core1_parts, 0);
    }
    if (w_on) {
        for (i = 0; i < NPART; i++)                     /* CPU0's parts, measured as CPU1's are */
            if (!((w_job >> i) & 1u)) {
                uint32_t t0 = PROF_NOW();
                if (fx_stems)
                    stem_take(i, n, 0);
                mix_part(&trk[i], n);
                if (fx_stems)
                    stem_take(i, n, 1);
                cost_put0(i, PROF_NOW() - t0);              /* (3.1.5: the balance in CPU1's time) */
            }
        PROF(PF_T1);
#if KARMA_FX_WAIT
        fx_prev();                                      /* (test 8) the effects while CPU1 still renders */
        fx_wait = 1;
        PROF(PF_FXP);                                   /* (karma_prof "fxp": the effects in the wait) */
#endif
        if (!w_hex) {                                   /* (30 Nov 2026) no HEX voice for CPU1: the drums while it still
                                                         * renders, not after the join (measured on the host, about a
                                                         * fifth of a block that CPU0 no longer adds after its wait) */
            mix_drums(n);
            drums_done = 1;
            cost_put(NPART, PROF_NOW() - prof_t0);      /* (the drums' time, for the balance) */
            PROF(PF_DRUMS);
        }
    } else
#endif
    for (i = 0; i < NPART; i++) {
        if (fx_stems)
            stem_take(i, n, 0);
        mix_part(&trk[i], n);
        if (fx_stems)
            stem_take(i, n, 1);
        PROF(PF_T1 + i);
    }
#if KARMA_DUAL_CORE
    if (w_on) {                                         /* CPU1's tracks: wait, then into the mix and the sends */
#if KARMA_BAL_MEAS
        uint32_t c0_end = fm1_ticks();                  /* (test 10) CPU0 ready to join */
#endif
        int joined = audio_worker_join();
#if KARMA_BAL_MEAS
        cpu0_wait += fm1_ticks() - c0_end;              /* (30 Nov 2026) CPU0's wait for CPU1 (the LOAD screen) */
#endif
        if (!joined) {
            hx_pre_mask = 0;                            /* (3.1.3: CPU1 gave up mid-job: the drums render here, */
            if (w_fx) {                                 /*  its effects' block is lost: silence for one block) */
                for (i = 0; i < CTL; i++)
                    wet_l[i] = wet_r[i] = 0;
                fx_done = 1;
            }
        } else {
            fx_done = w_fx;                             /* (3.1.4: only when CPU1 ran them; else CPU0 runs them below) */
#if KARMA_BAL_MEAS
            bal_s0 += c0_end - w_t0;                    /* (test 10; 30 Nov 2026) each core's time from the job's start */
            bal_s1 += w_end - w_t0;
            bal_n++;
#endif
        }
        if (audio_worker_online)
            for (i = 0; i < n; i++) {
                mix_l[i] += w_l[i], mix_r[i] += w_r[i];
                send_c[i] += w_c[i], send_d[i] += w_d[i], send_r[i] += w_v[i];
            }
        PROF(PF_T2);                                    /* (CPU0's wait and the sum; track3: 0) */
        core_balance();
    }
#endif
    if (fx_wait)
        fx_done = 1;
    /* (3.1.3) the drums after the join: their HEX voices may be CPU1's block (drums.c hx_pre_buf) */
    if (!drums_done) {
        mix_drums(n);
#if KARMA_DUAL_CORE
        cost_put(NPART, PROF_NOW() - prof_t0);          /* (the drums' time, for the balance) */
#endif
    }
    PROF(PF_DRUMS);
    click_render(mix_l, mix_r, n);                      /* the metronome: its own voice (drums.c), any kit, any mute */
    if (fx_stems)                                       /* the FX return: what is added from here (not the metronome) */
        for (i = 0; i < n; i++)
            stem_fx[0][i] = mix_l[i], stem_fx[1][i] = mix_r[i];
#if !KARMA_DUAL_CORE || (!KARMA_CPU1_FX && !KARMA_FX_WAIT)
    fxp_n = n;                                          /* (3.1.5) the effects on this block's sends, here */
#endif
    if (!fx_done)                                       /* (3.1.3) one core, CPU0's effects, or no CPU1 this block */
        fx_prev();
    {   /* the effects' return; (wave 10) FX + MASTER: at fx_wet %, eased over the block (100 %: added as it is; 0: nothing) */
        static int32_t wq_cur = 4096;
        int32_t w1 = (int32_t)(fx_wet > 100u ? 100u : fx_wet) * 4096 / 100, w0 = wq_cur;
        wq_cur = w1;
        if (w0 == 4096 && w1 == 4096) {
            for (i = 0; i < n; i++) {
                mix_l[i] += wet_l[i];
                mix_r[i] += wet_r[i];
            }
        } else if (w0 || w1) {
            for (i = 0; i < n; i++) {
                int32_t w = w0 + (int32_t)(((int64_t)(w1 - w0) * (int32_t)i) >> CTL_LOG2);
                mix_l[i] += (int32_t)(((int64_t)wet_l[i] * w) >> 12);
                mix_r[i] += (int32_t)(((int64_t)wet_r[i] * w) >> 12);
            }
        }
    }
    PROF(PF_BUSES);
#if KARMA_DUAL_CORE && (KARMA_CPU1_FX || KARMA_FX_WAIT)
    for (i = 0; i < n; i++) {                           /* this block's sends, for the next block's effects (CPU1 / CPU0's wait) */
        FXP_C[i] = send_c[i];
        FXP_D[i] = send_d[i];
        FXP_R[i] = send_r[i];
    }
    fxp_n = n;
#endif
    PROF(PF_FXP);
    if (fx_stems)                                       /* ... what the buses added */
        for (i = 0; i < n; i++)
            stem_fx[0][i] = STEM_OF(2 * (mix_l[i] - stem_fx[0][i])), stem_fx[1][i] = STEM_OF(2 * (mix_r[i] - stem_fx[1][i]));   /* (as far down) */
    dust_process(mix_l, mix_r, n);
    punch_process(mix_l, mix_r, n);
    {   /* (29 Nov 2026) HOME's FX position, KNOB 2 FILTER (G_FILT): the DJ filter on the whole mix, centre clean, left a
         * low-pass closing, right a high-pass opening; bypassed at the centre once it has glided open */
        tsvf_t fc;
        if (n <= CTL && djf_block(&djf_mix, song.g[G_FILT], &fc)) {
            tflt_run(&djf_mix, &fc, mix_l, n, 0);
            tflt_run(&djf_mix, &fc, mix_r, n, 1);
        }
    }
    m1 = (int32_t)song.master_q12;
    m0 = master_cur < 0 ? m1 : master_cur;
    master_cur = m1;
    if (n > CTL)
        n = CTL;                                        /* (the buffers' size) */
    {
        static int32_t ol[CTL], orr[CTL], ul[CTL], ur[CTL];
        static uint8_t usb_was;
        for (i = 0; i < n; i++) {
            int32_t m = m0 + (((m1 - m0) * (int32_t)i) >> CTL_LOG2);
            ol[i] = MULQ12R(mix_l[i], m, 2);           /* (3.0.4 after SLOOP 2.8.4: rounded; (x >> 2) * m >> 10 floored
                                                         * to 4 LSB) */
            orr[i] = MULQ12R(mix_r[i], m, 2);
            master_pre(&ol[i], &orr[i]);
            if ((i & 1u)) {                             /* the visualiser: every other sample, as audio.c reads it */
                vis_tap[2u * i] = (int16_t)knee(mix_l[i]);
                vis_tap[2u * i + 1u] = (int16_t)knee(mix_r[i]);
            }
            if (usb_full_now) {                         /* USB AUDIO = FULL: MASTER all the way up (4096) */
                ul[i] = mix_l[i], ur[i] = mix_r[i];     /* (3.0.4 after SLOOP 2.8.4: x 4096 / 4096, every bit; it was
                                                         * floored to 4 LSB) */
                master_pre_usb(&ul[i], &ur[i]);
            }
        }
        lim_block(&lim_dac, ol, orr, n);
        for (i = 0; i < n; i++) {
            out[2u * i] = knee(ol[i]);
            out[2u * i + 1u] = knee(orr[i]);
        }
        if (usb_full_now && !usb_was) {                 /* (a new recording: no old block in its delay) */
            memset(&lim_usb, 0, sizeof lim_usb);
            lim_usb.env = LIM_T, lim_usb.g = 32768, lim_usb.hold = 0;
        }
        usb_was = usb_full_now;
        if (usb_full_now) {
            lim_block(&lim_usb, ul, ur, n);
            for (i = 0; i < n; i++) {
                usb_out[2u * i] = knee(ul[i]);
                usb_out[2u * i + 1u] = knee(ur[i]);
            }
        }
    }    PROF(PF_OUT);
}
