/* SPDX-License-Identifier: MIT
 * Copyright (c) 2020 Electrosmith, Corp, Emilie Gillet
 * Ported to fixed-point C for Felucca, 2026: Leo Kuroshita (@kurogedelic), Hügelton Instruments
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
/* KARMA 3.0.4 (2026-11-06, Ariel's FM-1: a held BOW STRING took ~40 % of a core and a busy pattern broke up): BOW and
 * BLOW run at half the rate, 22.05 kHz, as OMIN does (firmware/mi/elx.cc), and are brought back up to 44.1 kHz by the
 * same 4-point midpoint interpolation. Their bank keeps its modes below 11 kHz (the bowed and blown sounds have
 * little above); the modes' Q, their tilt, the bow's band-passes and its noise rate keep their values in Hz (hr below).
 * PHYS_HALF 0 builds them at the full rate (tests/elem_half_test.c compares the two) */
#ifndef PHYS_HALF
#define PHYS_HALF 1
#endif
#if PHYS_HALF && !defined(EL_DIFF_D1)                       /* the diffuser's loops at 22.05 kHz (hers: 125 179 268 443 at 32) */
#define EL_DIFF_D1 86
#define EL_DIFF_D2 124
#define EL_DIFF_D3 184
#define EL_DIFF_D4 305
#endif
#include "strike_dsp.c"          /* Elements' strike exciters (MIT, Emilie Gillet): BOUNCE, PICK on the modal bank */
#include "bow_dsp.c"             /* .. and her bow and blow: BOW, BLOW */
/* The modal resonator of DaisySP (Source/PhysicalModeling, Filters, Noise, Utility; MIT) in fixed
 * point for a CPU without an FPU. ELEMENTS (eng_phys.c, eng_elem.c) plays it under Elements' exciters.
 *
 *   modal   Resonator + ResonatorSvf (a bank of band-pass SVF modes, stretched by STRUCTURE,
 *           their Q by DAMPING and BRIGHTNESS) excited by ModalVoice: a strike (an impulse into a
 *           low-pass SVF) or, sustained, Dust through it
 * (DaisySP's string and Particle, and a membrane bank, were ported too until their models were dropped.)
 *
 * Number formats (no float anywhere):
 *   signals         Q20 (1.0 = 2^20) between the stages; the exciter of the modal bank in Q24, the
 *                   modes in Q22 (states bounded at +-64 per block: every 32-bit sum fits)
 *   frequencies     cycles per sample, Q32 (0.5 = 2^31)
 *   SVF (Simper)    g = tan(pi f) Q28 (up to ~4.6 at 0.499), r + g Q28, g h Q30,
 *                   h = 1 / (1 + r g + g^2) rounded down and r = 1 / q rounded up: the quantised
 *                   filter never has less damping than the exact one (no growth at the highest Q)
 *   products        32 x 32 -> 64-bit multiply (one MAC on the pi32v2), divisions 64 / 32 and only
 *                   per block (a hit of Dust: a reciprocal per block)
 * The SVF mode is written with g h folded into one coefficient: t = g h (x - (r + g) s1 - s2),
 * bp = s1 + t, s1 = bp + t, lp = s2 + g bp, s2 = lp + g bp (the band-pass output of
 * ResonatorSvf::Process without the high-pass term), four multiplies per mode and sample. Its
 * rounding leaves a floor of ~1e-5 of full scale once a low mode has died away (the integrators of
 * a mode at g ~ 1e-3 stop moving for steps below 0.5 / g LSB): below one LSB of the 16-bit output.
 *
 * Coefficients are worked out once per block (eng_phys.c: 32 samples) instead of per sample.
 * Departures from the float code: modes at or above 0.499 cycles (clamped there by DaisySP, at an
 * amplitude of 0.002) are left out, and there are 12 modes instead of 24 (the device cost); the strike positions of
 * the modes follow cos(2 pi pos i), as DaisySP's header describes (its Init gives every mode
 * cos(2 pi pos)); the exciters stop once rung out; the random numbers are xorshift instead of rand(). */

#define PX_NMODE 12              /* modes of the resonator (DaisySP: 24; the cost is per mode) */
#define PX_ONE (1 << 20)         /* signal 1.0 */

/* ---------------------------------------------------------------- math --- */
static inline int32_t px_m(int32_t a, int32_t b, int sh) { return (int32_t)(((int64_t)a * b) >> sh); }
static inline int32_t px_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline uint32_t px_rand(uint32_t *s)              /* xorshift32 */
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

/* sin(2 pi ph), ph a turn in Q32; Q30 (odd polynomial of the quarter wave, error ~4e-6) */
static int32_t px_sin(uint32_t ph)
{
    uint32_t q = ph >> 30, r = ph & 0x3FFFFFFFu;
    int32_t t, t2, p;
    if (q & 1u)
        r = 0x40000000u - r;
    t = (int32_t)r;
    t2 = px_m(t, t, 30);
    p = 172272;
    p = 5026995 - px_m(t2, p, 30);
    p = 85569306 - px_m(t2, p, 30);
    p = 693598668 - px_m(t2, p, 30);
    p = 1686629713 - px_m(t2, p, 30);
    p = px_m(t, p, 30);
    return q & 2u ? -p : p;
}

/* 2^x, x Q16 (-16 <= x < 15); Q16 */
static uint32_t px_exp2(int32_t x)
{
    int32_t i = x >> 16;
    int64_t f = (int64_t)(x & 0xFFFF) << 14, p = 16377;   /* Q30 */
    if (i < -16)
        return 0;
    if (i > 14)
        return 0xFFFFFFFFu;
    p = 165394 + ((f * p) >> 30);
    p = 1431680 + ((f * p) >> 30);
    p = 10327387 + ((f * p) >> 30);
    p = 59597083 + ((f * p) >> 30);
    p = 257941248 + ((f * p) >> 30);
    p = 744261118 + ((f * p) >> 30);
    p = (1 << 30) + ((f * p) >> 30);                     /* 2^frac, Q30 */
    return i >= -14 ? (uint32_t)(p >> (14 - i)) : (uint32_t)(p >> 28) >> (-14 - i);
}

/* DaisySP's fasttan of ResonatorSvf: tan(pi f) ~ f (pi + f^2 (a + b f^2)); f Q32 (< 0.5), Q28 */
static int32_t px_fasttan(uint32_t f)
{
    int64_t x = f >> 1, x2 = (x * x) >> 31;              /* Q31 */
    int64_t p = 169584874 + ((935957068 * x2) >> 31);    /* a + b f^2, Q24 */
    p = 52707179 + ((x2 * p) >> 31);                     /* pi + ..., Q24 */
    return (int32_t)((x * p) >> 27);
}

/* --------------------------------------------- ResonatorSvf (band / low) --- */
typedef struct { int32_t g, rpg, gh; } px_svf_t;         /* Q28, Q28, Q30 */

/* f: cycles / sample Q32 (< 0.5), q: Q8 (> 0) */
static void px_svf_coef(px_svf_t *c, uint32_t f, uint32_t q8)
{
    int32_t g = px_fasttan(f);
    uint32_t r = (uint32_t)((((uint64_t)1 << 36) + q8 - 1u) / q8);       /* 1 / q, rounded up */
    uint64_t den = ((uint64_t)1 << 28) + (((uint64_t)r * (uint32_t)g) >> 28) + (((uint64_t)g * (uint32_t)g) >> 28);
    uint32_t d24 = (uint32_t)((den + 15u) >> 4);         /* Q24, rounded up */
    uint32_t h = (uint32_t)(((uint64_t)1 << 54) / d24);  /* Q30, rounded down */
    c->g = g;
    c->rpg = (int32_t)(r + (uint32_t)g);
    c->gh = (int32_t)(((uint64_t)h * (uint32_t)g) >> 28);
}

/* (3.0.4) the same, in tune near the top of the band, for the banks at half the rate (hr): px_fasttan is right below
 * a quarter of the rate and flat above it (measured: -16 cents at 0.30, -99 at 0.40, -237 at 0.49): at 22.05 kHz that
 * is 5.5 kHz up, where the bowed partials are. Above 0.25: tan(pi f) = 1 / tan(pi (1/2 - f)), in float (the FPU).
 * f is held to 0.42 (tan 3.9: rpg stays in int32); the banks at half the rate stop their modes there */
#define PX_HR_TOP 1803886264u                            /* 0.42 cycles, Q32 */
static void px_svf_coef_hr(px_svf_t *c, uint32_t f, uint32_t q8)
{
    int32_t g;
    uint32_t r;
    uint64_t den;
    uint32_t d24, h;
    if (f <= 0x40000000u) {
        px_svf_coef(c, f, q8);
        return;
    }
    if (f > PX_HR_TOP)
        f = PX_HR_TOP;
    g = (int32_t)(72057594037927936.0f / (float)px_fasttan(0x80000000u - f));   /* 2^56 / tan(pi (1/2 - f)), Q28 */
    r = (uint32_t)((((uint64_t)1 << 36) + q8 - 1u) / q8);
    den = ((uint64_t)1 << 28) + (((uint64_t)r * (uint32_t)g) >> 28) + (((uint64_t)g * (uint32_t)g) >> 28);
    d24 = (uint32_t)((den + 15u) >> 4);
    h = (uint32_t)(((uint64_t)1 << 54) / d24);
    c->g = g;
    c->rpg = (int32_t)(r + (uint32_t)g);
    c->gh = (int32_t)(((uint64_t)h * (uint32_t)g) >> 28);
}

/* ------------------------------------------------------------- Modal --- */
typedef struct { int32_t g, rpg, gh, a; } px_mode_t;    /* px_svf_t + the mode's gain (Q28) */
typedef struct {                                         /* (3.0.5) the modes as the last block made them, and from what */
    int32_t key[6];                                      /* f0, structure, b, d, pos, hr (valid: 1 + hr; 0 = none) */
    px_mode_t m[PX_NMODE];
    uint32_t n;
    uint32_t mf[EL_BOW_N];
} px_modes_memo_t;
typedef struct {
    int32_t s[PX_NMODE][2];                              /* mode states (s1, s2), Q22 */
    int32_t e1, e2;                                      /* exciter (ResonatorSvf<1>, low-pass), Q24 */
    uint32_t rng;
    int32_t benv;                                        /* MEMB: the pitch bend after a strike, Q16 (1 at it) */
    uint8_t trig;
    /* Elements' strike exciters (strike_dsp.c) on the bank, the engine sets them before the block: */
    uint8_t gen;                                         /* 0 the strike above (or Dust), or PX_GEN_* below */
    uint8_t gate;                                        /* the key is down (BOUNCE hits while it is) */
    int32_t par;                                         /* her parameter, Q16: how long the bounces last / the pick's bend */
    el_bounce_t bn;
    el_pick_t pk;
    px_modes_memo_t memo;
} px_modal_t;
enum { PX_GEN_STRIKE, PX_GEN_BOUNCE, PX_GEN_PICK,
       PX_GEN_BOW, PX_GEN_BLOW };                        /* fed from outside (px_bow_run, px_blow_run): ext below */
#define PX_BOUNCE_SPAN (44100u * 15u / 100u)             /* her 0.15 s, in samples */
#define PX_PICK_SCALE 90317u                             /* samples here for one of her 32 kHz, Q16 */

typedef struct {                                         /* per block */
    px_mode_t m[PX_NMODE];
    uint32_t n;                                          /* modes below 0.499 */
    px_svf_t ex;                                         /* exciter low-pass */
    int32_t strike;                                      /* strike impulse, Q16 (0 = sustained) */
    int32_t pulse;                                       /* a hit of BOUNCE / PICK at level 1, Q16 */
    uint32_t dust_thr;                                   /* Dust: hit when rand < thr (Q32) */
    uint32_t dust_inv;                                   /* 2^47 / thr: a hit u / thr = u inv >> 32, Q15 */
    int32_t dust_gain;                                   /* (4 - 3 dust_f) accent bow, Q16 */
    int32_t dust_dc;                                     /* its mean, Q20 (taken off the aux) */
    const int32_t *ext;                                  /* BOW, BLOW: the block's exciter, Q24 (BOW: before the low-pass) */
    uint32_t mf[EL_BOW_N];                               /* the first modes' frequencies (cycles Q32), for the bow */
} px_modal_blk_t;

/* Resonator::CalcStiff, Q16 in and out */
static int32_t px_stiff(int32_t s)
{
    if (s < 16384)
        return -((16384 - s) >> 2);
    if (s < 19661)
        return 0;
    if (s < 58982)
        return (int32_t)(((int64_t)(s - 19661) * 109227) >> 16);   /* / 0.6 */
    s = (s - 58982) * 10;                                /* (s - 0.9) / 0.1 */
    s = px_m(s, s, 16);
    return 98304 - (px_sin(((uint32_t)s << 15) + 0x40000000u) >> 15);   /* 1.5 - cos(pi s) / 2 */
}

/* ModalVoice::Process, the exciter's per-block part (MODAL and MEMB): its low-pass, the strike or,
 * bowed, Dust. f0c: the note (cycles Q32, <= 0.25); b, d: brightness and damping with the accent */
static __attribute__((noinline)) void px_modal_exciter(px_modal_blk_t *B, px_modal_t *M, uint32_t f0c, int32_t brightness,
                                                       int32_t b, int32_t d, int32_t accent, int32_t bow)
{
    uint32_t cut;
    uint64_t fr;
    int32_t ex;
    /* exciter low-pass: cutoff = min(f 2^((b (2 - b) - 0.5) range / 12), 0.499) */
    ex = (int32_t)(((int64_t)px_m(b, 131072 - b, 16) - 32768) * (bow ? 36 : 60) / 12);   /* octaves, Q16 */
    fr = ((uint64_t)f0c * (bow ? 4u : 2u) * px_exp2(ex)) >> 16;
    cut = fr > 2143260078u ? 2143260078u : fr < 65536u ? 65536u : (uint32_t)fr;
    px_svf_coef(&B->ex, cut, bow ? 179u : 384u);         /* q 0.7 / 1.5 */
    B->strike = 0;
    B->pulse = 0;
    B->ext = 0;
    B->dust_thr = 0;
    if (bow) {                                           /* Dust: density 0.3 (5e-5 + (1 - 5e-5) b^4) */
        int32_t dn = px_m(brightness, brightness, 16), df;
        dn = px_m(dn, dn, 16);
        df = 3 + px_m(dn, 65533, 16);
        B->dust_thr = (uint32_t)df * 19661u;             /* 0.3 df, Q32 */
        B->dust_inv = (uint32_t)(((uint64_t)1 << 47) / B->dust_thr);
        B->dust_gain = px_m(px_m(px_m(262144 - 3 * df, accent, 16), bow, 16), (int32_t)px_exp2(-px_m(d, 217579, 16)), 16);
        B->dust_dc = (int32_t)(((uint64_t)B->dust_thr * (uint32_t)B->dust_gain) >> 29);
    } else if (M->trig || M->gen) {                      /* the strike: amplitude 2^(2 cut^2) / cut */
        int32_t amp = px_m(7864 + px_m(5243, accent, 16), 65536 - (d >> 1), 16);   /* (0.12 + 0.08 a)(1 - d / 2) */
        uint32_t c2 = (uint32_t)(((uint64_t)cut * cut) >> 32);
        uint64_t v = ((uint64_t)(uint32_t)amp * px_exp2((int32_t)(c2 >> 15))) << 16;   /* Q48 */
        v /= cut;                                        /* Q16 */
        B->pulse = v > 0x7FFFFFFFu ? 0x7FFFFFFF : (int32_t)v;
        if (M->trig && M->gen == PX_GEN_BOUNCE)          /* the key: the bouncing starts (strike_dsp.c) */
            el_bounce_start(&M->bn);
        else if (M->trig && M->gen == PX_GEN_PICK)       /* .. the plectrum catches (it catches harder with the accent) */
            el_pick_start(&M->pk, M->par, accent >> 1, PX_PICK_SCALE);
        else if (M->trig && !M->gen)
            B->strike = B->pulse;
        M->trig = 0;
    }
}

/* the Q of the lowest mode (Q8) and its factor from one mode to the next (*ql, Q16): DaisySP's Resonator,
 * 500 2^(d 79.7 / 6) and b (2 - b) 0.85 + 0.15 of the brightness STRUCTURE and DAMPING leave */
static uint64_t px_modal_q(int32_t structure, int32_t b, int32_t d, int32_t *ql)
{
    int32_t bb = px_m(px_m(b, 65536 - px_m(structure, 19661, 16), 16), 65536 - px_m(d, 19661, 16), 16);
    *ql = px_m(px_m(bb, 131072 - bb, 16), 55706, 16) + 9830;
    return ((uint64_t)500 * px_exp2((int32_t)(((int64_t)d * 870537) >> 16))) >> 8;
}

/* ModalVoice::Process + Resonator::Process, the per-block part. f0: the note (cycles Q32);
 * structure, brightness, damping, accent, pos: Q16 0..1; bow: Q16, 0 = struck (ModalVoice
 * sustain off), > 0 = sustained by Dust at that level (sustain on) */
static __attribute__((noinline)) void px_modal_block(px_modal_blk_t *B, px_modal_t *M, uint32_t f0, int32_t structure, int32_t brightness,
                           int32_t damping, int32_t accent, int32_t pos, int32_t bow, uint32_t hr)
{   /* hr: 1 = the bank runs at half the rate (f0 is the note at that rate: twice the cycles); the modes' Q and tilt
     * are taken from the frequency at the full rate (mf >> hr), so they ring as long and as bright as at 44.1 kHz */
    int32_t b = brightness + px_m(accent >> 2, 65536 - brightness, 16);
    int32_t d = damping + px_m(accent >> 2, 65536 - damping, 16);
    int32_t stiff = px_stiff(structure), st2, stretch = 65536, ql;
    uint32_t i, phs;
    uint64_t q8, harm;
    px_modes_memo_t *mm = &M->memo;
    px_modal_exciter(B, M, f0 > 0x40000000u ? 0x40000000u : f0, brightness, b, d, accent, bow);
    /* (3.0.5) the modes depend on these alone: while they hold (a held note, its knobs still), the last block's are
     * the same numbers, taken as they are instead of made again (they were 1/4 of the bank's time) */
    if (mm->key[5] == (int32_t)(1u + hr) && mm->key[0] == (int32_t)f0 && mm->key[1] == structure && mm->key[2] == b &&
        mm->key[3] == d && mm->key[4] == pos) {
        for (i = 0; i < PX_NMODE; i++)
            B->m[i] = mm->m[i];
        for (i = 0; i < EL_BOW_N; i++)
            B->mf[i] = mm->mf[i];
        B->n = mm->n;
        goto states;
    }
    mm->key[0] = (int32_t)f0;
    mm->key[1] = structure;
    mm->key[2] = b;
    mm->key[3] = d;
    mm->key[4] = pos;
    mm->key[5] = (int32_t)(1u + hr);
    /* the modes */
    f0 = (uint32_t)(((uint64_t)f0 * (uint32_t)(((uint64_t)1 << 32) /   /* NthHarmonicCompensation(3) */
                     (uint32_t)(65536 + stiff + px_m(stiff, stiff < 0 ? 60948 : 64225, 16)))) >> 16);
    q8 = px_modal_q(structure, b, d, &ql);
    st2 = stiff;
    harm = f0;
    phs = 0;
    for (i = 0; i < PX_NMODE; i++) {
        uint64_t mf = (harm * (uint32_t)stretch) >> 16;
        int32_t att, amp;
        if (mf >= (hr ? PX_HR_TOP : 2143260078u))
            break;
        if (i < EL_BOW_N)
            B->mf[i] = (uint32_t)mf;
        att = 65536 - (int32_t)(mf >> (15u + hr));       /* 1 - 2 f */
        amp = px_m(px_sin(phs + 0x40000000u), 16384, 16);   /* cos(2 pi pos i) / 4, Q30 * Q16 -> Q30 */
        {
            px_svf_t c;
            if (hr)
                px_svf_coef_hr(&c, (uint32_t)mf, (uint32_t)(256u + (((mf >> hr) * q8) >> 32)));
            else
                px_svf_coef(&c, (uint32_t)mf, (uint32_t)(256u + ((mf * q8) >> 32)));
            B->m[i].g = c.g;
            B->m[i].rpg = c.rpg;
            B->m[i].gh = c.gh;
            B->m[i].a = px_m(amp, att, 18);              /* Q28 */
        }
        stretch += st2;
        st2 = px_m(st2, st2 < 0 ? 60948 : 64225, 16);    /* * 0.93 / 0.98 */
        harm += f0;
        q8 = (q8 * (uint32_t)ql) >> 16;
        phs += (uint32_t)pos << 16;
    }
    B->n = i;
    for (i = 0; i < PX_NMODE; i++)
        mm->m[i] = B->m[i];
    for (i = 0; i < EL_BOW_N; i++)
        mm->mf[i] = B->mf[i];
    mm->n = B->n;
states:
    for (i = B->n; i < PX_NMODE; i++)                    /* out of the band: silent */
        M->s[i][0] = M->s[i][1] = 0;
    for (i = 0; i < B->n; i++) {                         /* bound the states at +-64 (far beyond any real use): */
        M->s[i][0] = px_clamp(M->s[i][0], -(1 << 28), 1 << 28);   /* every sum of the next block fits */
        M->s[i][1] = px_clamp(M->s[i][1], -(1 << 28), 1 << 28);   /* in 32 bits */
    }
}

/* ----------------------------------------------------------- Membrane --- */
/* (3.0.5) the modes' loop turned over: through the block two modes at a time, their numbers held in registers, the
 * block's sum in an array (the loop by sample before it loaded and stored every mode's numbers at every sample: 1/4
 * slower on the FM-1). Each mode's arithmetic and the order of the sum are the loop by sample's: the very same result */
static void px_modes_by_pair(const float *fg, const float *frpg, const float *fgh, const float *fa, float *s1, float *s2,
                             uint32_t nm, const int32_t *x, int32_t *out, uint32_t n)
{
    float xf[32], acc[32];
    uint32_t i, k;
    for (i = 0; i < n; i++) {
        xf[i] = (float)x[i];
        acc[i] = 0.0f;
    }
    for (k = 0; k + 2u <= nm; k += 2u) {
        float g2 = 2.0f * fg[k], rp = frpg[k], gh = fgh[k], a = fa[k], p1 = s1[k], p2 = s2[k];
        float h2 = 2.0f * fg[k + 1], rq = frpg[k + 1], hh = fgh[k + 1], b = fa[k + 1], q1 = s1[k + 1], q2 = s2[k + 1];
        for (i = 0; i < n; i++) {
            float xi = xf[i], t = gh * (xi - rp * p1 - p2), v = p1 + t;
            float u = hh * (xi - rq * q1 - q2), w = q1 + u;
            p1 = v + t;
            p2 += g2 * v;
            q1 = w + u;
            q2 += h2 * w;
            acc[i] = (acc[i] + a * v) + b * w;
        }
        s1[k] = p1;
        s2[k] = p2;
        s1[k + 1] = q1;
        s2[k + 1] = q2;
    }
    for (; k < nm; k++) {
        float g2 = 2.0f * fg[k], rp = frpg[k], gh = fgh[k], a = fa[k], p1 = s1[k], p2 = s2[k];
        for (i = 0; i < n; i++) {
            float t = gh * (xf[i] - rp * p1 - p2), v = p1 + t;
            p1 = v + t;
            p2 += g2 * v;
            acc[i] += a * v;
        }
        s1[k] = p1;
        s2[k] = p2;
    }
    for (i = 0; i < n; i++)
        out[i] = (int32_t)acc[i];
}

static void px_modal_run(const px_modal_blk_t *B, px_modal_t *M, int32_t *out, int32_t *aux, uint32_t n)
{
    uint32_t i, k, nm = B->n;
    int32_t x[32];
    if (n > 32u)
        n = 32u;
    for (i = 0; i < n; i++)                              /* (no else below: a cold block after the function, */
        aux[i] = x[i] = 0;                               /* jumping back, reads as a loop to the budget) */
    if (B->ext && M->gen == PX_GEN_BLOW) {               /* as it comes */
        for (i = 0; i < n; i++) {
            x[i] = B->ext[i] >> 2;
            aux[i] = B->ext[i] >> 4;
        }
    } else if (B->dust_thr || B->strike || M->e1 || M->e2 || M->gen) {
        int32_t e1 = M->e1, e2 = M->e2, t, bp, big = 0;
        uint32_t rs = M->rng;
        const px_svf_t ex = B->ex;
        for (i = 0; i < n; i++) {                        /* ResonatorSvf<1>, low-pass */
            int64_t in = 0;
            if (B->dust_thr) {                           /* Dust */
                uint32_t u = px_rand(&rs);
                if (u < B->dust_thr)
                    in = (int64_t)(((((uint64_t)u * B->dust_inv) >> 32) * (uint32_t)B->dust_gain) >> 7);   /* Q24 */
            } else if (M->gen == PX_GEN_BOUNCE) {        /* Elements' strikes: a hit now and then */
                int32_t h = M->gate ? el_bounce_tick(&M->bn, M->par, PX_BOUNCE_SPAN) : 0;
                if (h)
                    in = (((int64_t)B->pulse * h) >> 16) << 8;
            } else if (M->gen == PX_GEN_PICK) {
                int32_t h = el_pick_tick(&M->pk);
                if (h)
                    in = (((int64_t)B->pulse * h) >> 16) * 256;
            } else if (M->gen == PX_GEN_BOW) {
                in = B->ext ? B->ext[i] : 0;
            } else if (!i && B->strike) {
                in = (int64_t)B->strike << 8;
            }
            t = (int32_t)((ex.gh * (in - px_m(ex.rpg, e1, 28) - e2)) >> 30);
            bp = e1 + t;
            e1 = bp + t;
            t = px_m(ex.g, bp, 28);
            bp = e2 + t;                                 /* lp */
            e2 = bp + t;
            aux[i] = (bp >> 4) - (B->dust_thr ? B->dust_dc : 0);
            x[i] = bp >> 2;                              /* the modes run in Q22 */
            big |= (bp + 256) >> 9;                      /* |lp| >= 256 (Q24) somewhere in the block */
        }
        if (!big && !B->dust_thr && e1 > -256 && e1 < 256 && e2 > -256 && e2 < 256)
            e1 = e2 = 0;                                 /* rung out (-96 dB) */
        M->e1 = px_clamp(e1, -(1 << 30), 1 << 30);
        M->e2 = px_clamp(e2, -(1 << 30), 1 << 30);
        M->rng = rs;
    }
#if defined(PX_MODES_FIXED)
    for (i = 0; i < n; i++) {                            /* the modes, band-pass */
        int64_t acc = 0;
        const px_mode_t *c = B->m;
        int32_t (*st)[2] = M->s, xi = x[i];
        for (k = 0; k < nm; k++, c++, st++) {
            int32_t s1 = st[0][0], s2 = st[0][1], t, v;
            t = px_m(c->gh, xi - px_m(c->rpg, s1, 28) - s2, 30);
            v = s1 + t;
            st[0][0] = v + t;
            t = px_m(c->g, v, 28);
            st[0][1] = s2 + t + t;
            acc += (int64_t)c->a * v;
        }
        out[i] = (int32_t)(acc >> 30);                   /* Q28 * Q22 -> Q20 */
    }
#else
    {   /* the modes in float (2026-10-28: the FM-1's FPU; in 64-bit integers each multiply took several instructions and
         * a busy ELEMENTS pattern overloaded the downbeat): the states in Q22 units as floats for the block, back to
         * integers after it; the coefficients scaled to plain numbers */
        float fg[PX_NMODE], frpg[PX_NMODE], fgh[PX_NMODE], fa[PX_NMODE], s1[PX_NMODE], s2[PX_NMODE];
        for (k = 0; k < nm; k++) {
            fg[k] = (float)B->m[k].g * (1.0f / 268435456.0f);
            frpg[k] = (float)B->m[k].rpg * (1.0f / 268435456.0f);
            fgh[k] = (float)B->m[k].gh * (1.0f / 1073741824.0f);
            fa[k] = (float)B->m[k].a * (1.0f / 268435456.0f * 0.25f);   /* (Q28 x Q22 >> 30: a quarter) */
            s1[k] = (float)M->s[k][0];
            s2[k] = (float)M->s[k][1];
        }
        px_modes_by_pair(fg, frpg, fgh, fa, s1, s2, nm, x, out, n);
        for (k = 0; k < nm; k++) {
            float a1 = s1[k] > 1.0e9f ? 1.0e9f : s1[k] < -1.0e9f ? -1.0e9f : s1[k];   /* (in int32's range) */
            float a2 = s2[k] > 1.0e9f ? 1.0e9f : s2[k] < -1.0e9f ? -1.0e9f : s2[k];
            M->s[k][0] = (int32_t)(a1 < 0.0f ? a1 - 0.5f : a1 + 0.5f);
            M->s[k][1] = (int32_t)(a2 < 0.0f ? a2 - 0.5f : a2 + 0.5f);
        }
    }
#endif
}

/* ------------------------------------------------------- Bow and blow --- */
/* Elements' other two exciters on the bank (bow_dsp.c): they hold the note for as long as the key is down. Their
 * delay memory is large, so they play one note (eng_phys.c: the solo layout). */
typedef struct {
    el_bow_t w;
    el_flow_t fl;
    int32_t v;                                           /* the bow's pressure at the end of the last block, Q16 */
    int32_t uh[3], uc;                                   /* (half rate) the up-sampler: the last three samples, a carry */
    uint8_t uhas;
} px_bow_t;
typedef struct {
    el_tube_t t;
    el_diff_t d;
    uint32_t rng;
    int32_t n1, n2;                                      /* the breath's low-pass, Q24 */
    int32_t e;                                           /* the envelope at the end of the last block, Q16 */
    int32_t uh[3], uc;                                   /* (half rate) the up-sampler: the last three samples, a carry */
    uint8_t uhas;
} px_blow_t;
/* (3.0.4) half rate -> 44.1 kHz: n out of the h half-rate samples in x[] (h = what n needs, less a carry), as
 * elx.cc: the midpoint between the last two (a 4-point interpolation), then the last; one sample of latency */
static void px_up2(int32_t *uh, int32_t *uc, uint8_t *uhas, const int32_t *x, int32_t *out, uint32_t n)
{
    uint32_t i = 0, j = 0;
    if (*uhas && n) {
        out[i++] = *uc;
        *uhas = 0;
    }
    while (i < n) {
        int32_t xi = x[j++], a = (int32_t)((9 * ((int64_t)uh[1] + uh[2]) - uh[0] - xi) >> 4), b = uh[2];
        uh[0] = uh[1];
        uh[1] = uh[2];
        uh[2] = xi;
        out[i++] = a;
        if (i < n)
            out[i++] = b;
        else
            *uc = b, *uhas = 1;
    }
}
static uint32_t px_up2_need(uint8_t uhas, uint32_t n) { return (n - (uhas && n ? 1u : 0u) + 1u) / 2u; }
#define PX_FLOW_SCALE 15735                              /* her bow's noise: parameter 0.7, ^4 */
#define PX_FLOW_THR 93839722u                            /* (0.0001 + that / 8) of 2^32 a sample, x 32 / 44.1 (hers: 32 kHz) */

/* her exciters' tone: a low-pass at 32 Hz x 500^t (t Q16 0..1); cycles Q32 */
static uint32_t px_tone_cut(int32_t t)
{
    uint64_t c = ((uint64_t)3116550u * px_exp2(px_m(t, 587582, 16))) >> 16;
    return c > 2143260078u ? 2143260078u : (uint32_t)c;
}

/* BOW: after px_modal_block (struck by nothing: M->gen = PX_GEN_BOW). The bow's noise into the bank and the
 * bowed waveguides beside it. v: the bow's pressure now (her envelope x level), tone: its noise, accent: Q16
 * (how rough the bow is) */
static __attribute__((noinline)) void px_bow_run(px_modal_blk_t *B, px_modal_t *M, px_bow_t *W, int32_t v, int32_t tone,
                                                 int32_t accent, int32_t *out, int32_t *aux, uint32_t n, uint32_t hr)
{   /* hr: 1 = at half the rate (px_modal_block's): the noise flips as often a second, the tone and the band-passes'
     * Q stay where they are in Hz */
    int32_t ext[32], v0 = W->v, dv, g = 65536 + 7 * accent, vi;
    el_bowg_t G[EL_BOW_N];
    uint32_t i, nw = B->n < EL_BOW_N ? B->n : EL_BOW_N, cut = px_tone_cut(tone);
    if (n > 32u)
        n = 32u;
    PC_T0();
    if (hr)
        cut = cut >= 1071630039u ? 2143260078u : cut << 1;
    dv = n ? (v - v0) / (int32_t)n : 0;
    for (i = 0, vi = v0; i < n; i++) {                   /* her input: noise x pressure / 128 (x her accent: here 1 to */
        vi += dv;                                        /* 8, a rough bow speaks sooner); the bank here takes 4 of hers */
        ext[i] = px_m(el_flow_tick(&W->fl, PX_FLOW_SCALE, PX_FLOW_THR << hr), px_m(vi, g, 16), 13);   /* (its modes' gains: a
                                                         * quarter; half rate: it flips as often a second, its level as
                                                         * it is: measured, the bow speaks as at 44.1 kHz that way) */
    }
    if (hr)
        px_svf_coef_hr(&B->ex, cut, 128u);               /* her q: 0.5 */
    else
        px_svf_coef(&B->ex, cut, 128u);
    B->ext = ext;
    PC_MARK(PC_BOWNOISE);
    px_modal_run(B, M, out, aux, n);
    PC_MARK(PC_BANK);
    for (i = 0; i < nw; i++) {                           /* Resonator::ComputeFilters, the bowed part */
        px_svf_t c;
        uint32_t mf = B->mf[i];
        if (hr)
            px_svf_coef_hr(&c, mf, 256u + (uint32_t)(((uint64_t)(mf >> hr) * 529200u) >> 32));   /* q = 1 + 1500 f (of 32 kHz) */
        else
            px_svf_coef(&c, mf, 256u + (uint32_t)(((uint64_t)mf * 529200u) >> 32));
        G[i].g = c.g;
        G[i].rpg = c.rpg;
        G[i].gh = c.gh;
        G[i].r = c.rpg - c.g;
        G[i].w = B->m[i].a * 2;                          /* x 8, and the quarter back */
        G[i].delay = el_bow_delay_q16(i, (uint32_t)((((uint64_t)1 << 48) / mf) > 0xFFFFFFFFu ? 0xFFFFFFFFu : ((uint64_t)1 << 48) / mf),
                                      &G[i].frac);      /* (3.0.4: in tune between samples) */
    }
    PC_MARK(PC_SETUP);
    el_bow_run(&W->w, G, nw, aux, v0, v, out, n);        /* (aux: the bank's input / 4 = hers, as Q22) */
    PC_MARK(PC_BOWLOOP);
    W->v = v;
}

/* BLOW: after px_modal_block (M->gen = PX_GEN_BLOW). Noise, through the pipe (above 2 / 3 of the level, as her
 * knob), smeared, into the bank. f0: the note; level, tone, damping, accent: Q16 0..1; e: the envelope, Q16 */
static __attribute__((noinline)) void px_blow_run(px_modal_blk_t *B, px_modal_t *M, px_blow_t *W, uint32_t f0, int32_t level,
                                                  int32_t tone, int32_t damping, int32_t e, int32_t accent,
                                                  int32_t *out, int32_t *aux, uint32_t n, uint32_t hr)
{   /* hr: 1 = at half the rate: f0 is the note at that rate, the breath's low-pass stays where it is in Hz */
    PC_T0();
    int32_t io[32], bl = level + (level >> 1), tube, e0 = W->e, de, g = 32768 + accent, n1 = W->n1, n2 = W->n2;
    px_svf_t lp;
    el_tube_blk_t TB;
    uint32_t i;
    if (n > 32u)
        n = 32u;
    tube = bl > 65536 ? (bl - 65536) * 2 : 0;
    bl = px_m(bl > 65536 ? 65536 : bl, 26214, 16);       /* x 0.4 */
    {
        uint32_t cut = px_tone_cut(tone);
        if (hr)
            px_svf_coef_hr(&lp, cut >= 1071630039u ? 2143260078u : cut << 1, 179u);
        else
            px_svf_coef(&lp, cut, 179u);
    }
    for (i = 0; i < n; i++) {                            /* the breath: white noise, low-passed */
        int32_t in = (int32_t)(el_word(&W->rng) >> 8) - (1 << 23), t, bp;
        t = (int32_t)(((int64_t)lp.gh * (in - px_m(lp.rpg, n1, 28) - n2)) >> 30);
        bp = n1 + t;
        n1 = bp + t;
        t = px_m(lp.g, bp, 28);
        bp = n2 + t;
        n2 = bp + t;
        io[i] = hr ? px_m(bp >> 4, 46341, 16) : bp >> 4;   /* (half rate: 1 / sqrt 2, as the bow's noise) */
    }
    W->n1 = px_clamp(n1, -(1 << 28), 1 << 28);
    W->n2 = px_clamp(n2, -(1 << 28), 1 << 28);
    el_tube_block(&TB, f0 < 65536u ? 65536u : f0, damping, tube);
    el_tube_run(&W->t, &TB, e, tube >> 1, io, n);
    for (i = 0; i < n; i++)
        io[i] = px_m(io[i], bl, 16);
    el_diff_run(&W->d, io, n);
    de = n ? (e - e0) / (int32_t)n : 0;
    for (i = 0; i < n; i++) {                            /* her input: this x envelope x accent / 16; here 4 of it, Q24 */
        e0 += de;
        io[i] = px_m(px_clamp(io[i], -(8 << 20), 8 << 20), px_m(e0, g, 16), 14);
    }
    W->e = e;
    B->ext = io;
    PC_MARK(PC_BLOW);
    px_modal_run(B, M, out, aux, n);
    PC_MARK(PC_BANK);
}
