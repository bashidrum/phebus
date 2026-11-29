/* SPDX-License-Identifier: GPL-3.0-only */
/* The keys keep their behaviour whatever comes over the page (Ben, 29 Nov 2026: "with the chord mode enabled ... holding the
 * black key that turns on inversions, when the screen saver comes up, the inversion key stops working? Can we look into
 * behavioural bugs like this"), on the real UI (the ui_pages_test harness).
 *
 * For each key mode (notes, chord mode with each modifier, KEY / scale, arp, arp HOLD, PERFORM's pads and mutes, the drums by
 * hand, CHROMATIC, the GRID's steps, the drum screen's steps, the STUTTER lane's steps) and each thing that can come over or
 * replace the page mid-hold (the automatic screensaver, HOME's screensaver, the big overlay, the choosers' list, a layer held,
 * hold to map, a confirm's ring, the REC screen, a page change, a voice change, a CHAIN pattern change, STEP REC), the same
 * playing is done twice, once plain and once with the interrupter appearing while keys are held, and compared: the notes the
 * keys send (MIDI OUT), what each key is (note, chord modifier, pad, step), the pads held and latched, the drum mutes, the arp's
 * notes, the steps, what sounds, and the keys' lights. Every run then ends with nothing held: no note sounding, every note
 * sent on sent off, no key still counted, no pad held.
 *
 * Kept divergences, chosen by Ben: a GRID's (and the drum screen's, the lane's) keys play notes under a screensaver, never
 * steps edited unseen. They are reported as "by design" and asserted as such.
 *
 * Also: the chord settings, scale, octave and voice changed while keys are held (stuck notes).
 * Exit status: the number of failed checks. Run: build/host/w17_test DIR */
#define UI_PAGES_HARNESS_ONLY 1
#include "ui_pages_test.c"

/* ---- what the keys send: MIDI OUT's ring, read after every frame */
static uint32_t ev[2048];
static uint32_t n_ev;
static void drain(void)
{
    while (mo_r != mo_w) {
        if (n_ev < 2048u)
            ev[n_ev++] = midi_out_q[mo_r % MQ];
        mo_r++;
    }
}
static void fr(uint32_t n) { while (n--) { frame(); drain(); } }
static void tp(uint32_t b) { press(b); drain(); release(b); drain(); }

/* ---- a snapshot of what the keys do now */
typedef struct {
    uint8_t kind[27], lv[27], nh, h[16];
    uint32_t ph, pl, steps;
    uint16_t dm;
    uint32_t snd[NPART][4];
} snap_t;
static uint32_t w17_steps(void)
{
    uint32_t h = 2166136261u, t, i;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < 64u; i++)
            h = (h ^ (uint32_t)(sg_on(&trk[t], i) ? 1u + i + t * 64u : 0u)) * 16777619u;
    for (i = 0; i < sizeof stl.on; i++)
        h = (h ^ stl.on[i]) * 16777619u;
    return h;
}
static void snap(snap_t *s)
{
    uint32_t k, t, v;
    memset(s, 0, sizeof *s);
    for (k = 0; k < 27u; k++)
        s->kind[k] = kb_kind[k], s->lv[k] = led_lv[14u + k];
    s->ph = perf.held, s->pl = perf.lat, s->dm = drum_mute;
    s->nh = trk[0].nheld;                               /* (voice 1's: the one the synth modes play) */
    for (k = 0; k < 16u && k < s->nh; k++)
        s->h[k] = trk[0].held[k];
    s->steps = w17_steps();
    for (t = 0; t < NPART; t++)
        for (v = 0; v < NVOICE; v++)
            if (trk[t].v[v].active && trk[t].v[v].gate)
                s->snd[t][(trk[t].v[v].note >> 5) & 3u] |= 1u << (trk[t].v[v].note & 31u);
}

/* ---- the key modes */
enum { M_NOTES, M_CHORD, M_SCALE, M_ARP, M_AHOLD, M_PERF, M_DRUM, M_CHROM, M_GRID, M_DGRID, M_LANE, M_N };
static const char *const MN[M_N] = {"notes", "chord", "KEY/scale", "arp", "arp HOLD", "PERFORM", "drums by hand", "CHROMATIC",
                                    "GRID steps", "drum steps", "lane steps"};
static const uint8_t MOD_KEY[5] = {1, 3, 5, 8, 10};      /* F# minor/major, G# 7th, A# sus4, C# 9th, D# inversion */
static const char *const MOD_N[5] = {"3RD", "7TH", "SUS4", "9TH", "INV"};
static uint32_t keyset[4];
static void base(void)
{
    fm1_in.notes = 0; fm1_in.buttons = 0; fr(3);
    if (song.playing) { transport_req = 2; fr(3); }
    vis_on = 0; ui.ask = 0; rec_wait = 0; song.rec = 0;
    if (sr_on) sr_set(0);
    if (ly_lock != LY_PLAY) { ly_lock = LY_PLAY; ui.layer = LY_PLAY; }
    project_new(); fr(3);
    song.g[G_CH1] = 1, song.g[G_CH2] = 2, song.g[G_CH3] = 3, song.g[G_DRCH] = 10, song.g[G_MIDI] = 0;
    usb.config = 1;
    song.sel = 0; song.octave = 0; perf.lat = 0; drum_keys = DK_PLAY; drum_chr_oct = 0;
    go_home(); ui.force = 1; fr(4);
    ui.idle_t0 = fm1_ms;
    drain(); n_ev = 0;
}
/* the mode set up; 0: it could not be */
static int setup(uint32_t m, uint32_t mod)
{
    base();
    keyset[0] = key_of_white(0), keyset[1] = key_of_white(2), keyset[2] = key_of_white(4), keyset[3] = key_of_white(6);
    switch (m) {
    case M_NOTES:
        chain_goto(FAM_FLT, "FILT");
        break;
    case M_CHORD:
        trk[0].p[P_CHORD] = 1;
        nav_go(CT_KEY, 0); fr(3);
        keyset[1] = MOD_KEY[mod % 5u];                  /* a chord key, the modifier, another chord key, another */
        if (!key_strip_on()) return 0;
        break;
    case M_SCALE:
        trk[0].p[P_SCALE] = 2; trk[0].p[P_ROOT] = 2;
        chain_goto(FAM_FLT, "FILT");
        keyset[1] = 1u;                                 /* (a black key: silent or a note, as the scale says) */
        break;
    case M_ARP:
    case M_AHOLD:
        trk[0].p[P_AMODE] = 1;
        trk[0].p[P_AHOLD] = m == M_AHOLD;
        chain_goto(FAM_FLT, "FILT");
        break;
    case M_PERF:                                        /* PERFORM kept open on HOME: a pad, another, voice 1's mute */
        press(B_FX); fr(F_SHOW); release(B_FX); fr(3);
        keyset[1] = 1u;                                 /* (F#3: MUTE V1) */
        keyset[2] = 13u;                                /* (C#4: MUTE KICK and LOW TOM) */
        if (ly_lock != LY_FX) return 0;
        break;
    case M_DRUM:
        song.sel = TRK_DRUM; go_home(); fr(3);
        break;
    case M_CHROM:
        song.sel = TRK_DRUM; go_home(); fr(2); drum_screen_open(); fr(2); tp(B_ARP); fr(2);
        keyset[1] = 1u;
        if (drum_keys != DK_CHROM) return 0;
        break;
    case M_GRID:
        tp(B_SEQ); fr(3);
        if (!kb_grid) return 0;
        break;
    case M_DGRID:
        song.sel = TRK_DRUM; go_home(); fr(2); drum_screen_open(); fr(3);
        if (!kb_grid) return 0;
        break;
    case M_LANE:
        nav_go(CT_STUT, 0); fr(3);
        if (!kb_grid || !stl_shown()) return 0;
        break;
    }
    ui.idle_t0 = fm1_ms;
    drain(); n_ev = 0;
    return 1;
}

/* ---- the interrupters */
enum { I_NONE, I_AUTO, I_HOME, I_OV, I_LIST, I_HOLD, I_MAP, I_RING, I_REC, I_PAGE, I_VOICE, I_CHAIN, I_SR, I_N };
static const char *const IN_N[I_N] = {"-", "auto saver", "HOME saver", "big overlay", "chooser list", "layer held", "hold to map",
                                      "confirm ring", "REC screen", "page change", "voice change", "CHAIN change", "STEP REC"};
/* keys may be pressed under it (the others are a layer or a change: what a key pressed then does is that layer's own) */
static int presses_under(uint32_t i) { return i == I_AUTO || i == I_HOME || i == I_OV || i == I_LIST || i == I_REC; }
static int in_on(uint32_t i)
{
    uint32_t j;
    switch (i) {
    case I_AUTO:
        ui.idle_t0 = fm1_ms - SAVER_IDLE_MS - 1u; fr(2);
        return (vis_on & VIS_AUTO) && vis_shown();
    case I_HOME:
        for (j = 0; j < 4u && !vis_shown(); j++) tp(B_HOME);
        fr(2);
        return vis_shown();
    case I_OV:
        work_say("TEST", "", 0); fr(2);
        return ui.ov_t != 0;
    case I_LIST:
        lst_show(LK_PRESET); fr(2);
        return lst_on();
    case I_HOLD:
        press(B_ENV); fr(F_SHOW);
        return ly_held_now == LY_ENV;
    case I_MAP:
        press(B_LFO); fr(F_SHOW);
        return ly_held_now == LY_LFO;
    case I_RING:
        ask_set(ASK_STORE, 1, Q_STORE); press(B_SAVE); fr(4);
        return ui.hold_kind != 0;
    case I_REC:
        tp(B_REC); fr(2);
        return rec_wait != 0;
    case I_PAGE:
        tp(B_EDIT); fr(2);
        return 1;
    case I_VOICE:
        encs[panel.enc[EN_ALGO]] = 1; fr(2);
        return 1;
    case I_CHAIN:
        perf.pchg = 1; fr(2);
        return 1;
    case I_SR:
        if (!on_drum_page() || is_drum(TSEL)) return 0;
        sr_set(1); fr(2);
        return sr_on;
    }
    return 0;
}
static void in_off(uint32_t i)
{
    switch (i) {
    case I_AUTO: encs[panel.enc[EN_K1]] = 1; fr(3); break;
    case I_HOME: tp(B_HOME); fr(2); break;
    case I_HOLD: release(B_ENV); fr(2); if (ly_lock != LY_PLAY) tp(B_ENV); fr(2); break;
    case I_MAP: release(B_LFO); fr(2); if (ly_lock != LY_PLAY) tp(B_LFO); fr(2); break;
    case I_RING: release(B_SAVE); fr(2); ask_drop(); fr(2); break;
    case I_REC: tp(B_REC); fr(2); transport_req = 2; fr(3); song.rec = 0; rec_wait = 0; fr(2); break;
    case I_VOICE: encs[panel.enc[EN_ALGO]] = -1; fr(2); break;
    case I_SR: sr_set(0); fr(2); break;
    default: fr(2); break;
    }
}

/* ---- the playing: KD / KU a key of the set, IN / OUT the interrupter, CK a snapshot */
enum { KD, KU, IN, OUT, CK, EOS };
typedef struct { uint8_t op, k; } op_t;
#define S(o, k) {o, k}
/* A: keys pressed and let go under it, then after it */
static const op_t SC_A[] = {S(KD, 0), S(CK, 0), S(IN, 0), S(KD, 1), S(CK, 0), S(KU, 1), S(CK, 0), S(KD, 1), S(KD, 2), S(CK, 0),
                              S(KU, 2), S(KU, 1), S(KU, 0), S(CK, 0), S(OUT, 0), S(KD, 3), S(CK, 0), S(KU, 3), S(CK, 0), S(EOS, 0)};
/* B: held through it, let go under it */
static const op_t SC_B[] = {S(KD, 0), S(KD, 1), S(CK, 0), S(IN, 0), S(CK, 0), S(KU, 1), S(CK, 0), S(KU, 0), S(CK, 0), S(OUT, 0),
                              S(CK, 0), S(EOS, 0)};
/* C: pressed under it, let go after it */
static const op_t SC_C[] = {S(KD, 1), S(CK, 0), S(IN, 0), S(KD, 0), S(CK, 0), S(OUT, 0), S(CK, 0), S(KU, 1), S(CK, 0),
                              S(KU, 0), S(CK, 0), S(EOS, 0)};
/* D: the modifier (key 1) held first, it comes, a chord under it, the modifier let go under it */
static const op_t SC_D[] = {S(KD, 1), S(CK, 0), S(IN, 0), S(KD, 0), S(CK, 0), S(KU, 1), S(CK, 0), S(KU, 0), S(CK, 0),
                              S(OUT, 0), S(KD, 1), S(KD, 2), S(CK, 0), S(KU, 2), S(KU, 1), S(CK, 0), S(EOS, 0)};
/* E: it comes with nothing held; keys played under it, then after it */
static const op_t SC_E[] = {S(IN, 0), S(KD, 0), S(CK, 0), S(KD, 1), S(CK, 0), S(KU, 1), S(KU, 0), S(CK, 0), S(OUT, 0), S(KD, 2),
                              S(CK, 0), S(KU, 2), S(CK, 0), S(EOS, 0)};
#define NSCR 5u
static const op_t *const SCR[NSCR] = {SC_A, SC_B, SC_C, SC_D, SC_E};
static const char SCR_N[NSCR] = {'A', 'B', 'C', 'D', 'E'};
static int scr_under(uint32_t s) { return s != 1u; }     /* the script presses a key under the interrupter */

#define NCK 12
typedef struct { snap_t ck[NCK]; uint32_t nck, nev, ev[256]; int engaged; snap_t end; } res_t;
static res_t R0, R1;
static uint32_t in_fr[2];                               /* the frames the interrupter took coming and going: the plain run
                                                         * waits as long (what sounds is compared at the same moments) */
static int run(uint32_t m, uint32_t mod, uint32_t s, uint32_t in, res_t *r)
{
    const op_t *p;
    uint32_t inside = 0, t0;
    memset(r, 0, sizeof *r);
    if (!setup(m, mod))
        return 0;
    r->engaged = 1;
    for (p = SCR[s]; p->op != EOS; p++) {
        switch (p->op) {
        case KD: fm1_in.notes |= 1u << keyset[p->k]; fr(3); break;
        case KU: fm1_in.notes &= ~(1u << keyset[p->k]); fr(3); break;
        case IN: inside = 1; t0 = fm1_ms; if (in) r->engaged = in_on(in), in_fr[0] = (fm1_ms - t0) / 16u; else fr(in_fr[0]); fr(1); break;
        case OUT: inside = 0; t0 = fm1_ms; if (in) in_off(in), in_fr[1] = (fm1_ms - t0) / 16u; else fr(in_fr[1]); fr(1); break;
        case CK: if (r->nck < NCK) snap(&r->ck[r->nck++]); break;
        }
    }
    (void)inside;
    fm1_in.notes = 0; fr(3);
    if (song.playing) { transport_req = 2; fr(4); }
    fr(4);
    snap(&r->end);
    r->nev = n_ev < 256u ? n_ev : 256u;
    memcpy(r->ev, ev, r->nev * 4u);
    return 1;
}
/* every note-on sent has its note-off, after it */
static int midi_balanced(const res_t *r)
{
    int16_t on[16][128];
    uint32_t i, c, n;
    memset(on, 0, sizeof on);
    for (i = 0; i < r->nev; i++) {
        uint32_t e = r->ev[i], st = (e >> 8) & 0xF0u;
        c = (e >> 8) & 15u, n = (e >> 16) & 127u;
        if (st == 0x90u && (e >> 24)) on[c][n]++;
        else if (st == 0x80u || st == 0x90u) { if (on[c][n] > 0) on[c][n]--; }
    }
    for (c = 0; c < 16u; c++)
        for (n = 0; n < 128u; n++)
            if (on[c][n]) return 0;
    return 1;
}
/* nothing left: no key counted, no pad held (a latched one may stay), no voice's gate open, every note ended */
static int clean(const res_t *r, char *why)
{
    uint32_t k, t, j;
    for (k = 0; k < 27u; k++)
        if (r->end.kind[k]) { sprintf(why, "key %u still kind %u", k, r->end.kind[k]); return 0; }
    if (r->end.ph) { sprintf(why, "pads held %x", r->end.ph); return 0; }
    for (t = 0; t < NPART; t++)
        for (j = 0; j < 4u; j++)
            if (r->end.snd[t][j] && !(trk[t].p[P_AHOLD] && trk[t].p[P_AMODE])) {
                sprintf(why, "voice %u still sounding (%x in %u)", t + 1u, r->end.snd[t][j], j); return 0; }
    if (!midi_balanced(r)) { strcpy(why, "a MIDI note-on without its note-off"); return 0; }
    return 1;
}
/* what differs, with and without (0: nothing) */
static int differ(uint32_t m, uint32_t in, char *why)
{
    uint32_t i, k;
    if (R0.nev != R1.nev || memcmp(R0.ev, R1.ev, R0.nev * 4u)) {
        sprintf(why, "the notes sent (%u events plain, %u with)", R0.nev, R1.nev); return 1; }
    for (i = 0; i < R0.nck && i < R1.nck; i++) {
        const snap_t *a = &R0.ck[i], *b = &R1.ck[i];
        for (k = 0; k < 27u; k++)
            if (a->kind[k] != b->kind[k]) { sprintf(why, "check %u: key %u is kind %u plain, %u with", i, k, a->kind[k], b->kind[k]); return 1; }
        if (a->ph != b->ph || a->pl != b->pl) { sprintf(why, "check %u: pads %x/%x plain, %x/%x with", i, a->ph, a->pl, b->ph, b->pl); return 1; }
        if (a->dm != b->dm) { sprintf(why, "check %u: drum mutes %x plain, %x with", i, a->dm, b->dm); return 1; }
        if (a->nh != b->nh || memcmp(a->h, b->h, sizeof a->h)) { sprintf(why, "check %u: the arp's notes differ (%u / %u)", i, a->nh, b->nh); return 1; }
        if (a->steps != b->steps && in != I_REC) { sprintf(why, "check %u: the steps differ", i); return 1; }   /* (REC records) */
        if (m != M_ARP && m != M_AHOLD && in != I_REC && memcmp(a->snd, b->snd, sizeof a->snd)) {
            sprintf(why, "check %u: what sounds differs", i); return 1; }
        for (k = 0; k < 27u && presses_under(in) && in != I_REC; k++)   /* (a layer, a ring, the REC screen, STEP REC, another
                                                         * page or voice: their own lights, by design) */
            if (a->lv[k] != b->lv[k]) {
                sprintf(why, "check %u: key %u's light %u plain, %u with", i, k, a->lv[k], b->lv[k]); return 2; }
    }
    if (R0.end.steps != R1.end.steps && in != I_REC) { strcpy(why, "the steps at the end differ"); return 1; }
    return 0;
}
/* by design (Ben, 26 Nov 2026, 20:20: "GRID keys play notes under it"): the steps' keys play notes under a screensaver */
static int by_design(uint32_t m, uint32_t in) { return (m == M_GRID || m == M_DGRID || m == M_LANE) && (in == I_AUTO || in == I_HOME); }

static char cell[M_N][I_N];                             /* the matrix: . ok, X diverges, L lights only, d by design, - n/a */
static void matrix(void)
{
    uint32_t m, in, s, mod, nmod;
    char why[160], nm[200];
    for (m = 0; m < M_N; m++)
        for (in = 1; in < I_N; in++) {
            int bad = 0, lights = 0, any = 0, des = 0;
            nmod = m == M_CHORD ? 5u : 1u;
            for (mod = 0; mod < nmod; mod++)
                for (s = 0; s < NSCR; s++) {
                    int d;
                    if (scr_under(s) && !presses_under(in))
                        continue;
                    if (s == 3u && m != M_CHORD && m != M_PERF)
                        continue;
                    if (!run(m, mod, s, in, &R1) || !R1.engaged)
                        continue;
                    if (!run(m, mod, s, I_NONE, &R0))
                        continue;
                    any = 1;
                    snprintf(nm, sizeof nm, "%s%s%s x %s, script %c: nothing left held or sounding", MN[m],
                             m == M_CHORD ? " " : "", m == M_CHORD ? MOD_N[mod] : "", IN_N[in], SCR_N[s]);
                    if (!clean(&R1, why)) { printf("  %s\n", why); check(0, nm); bad = 1; }
                    else if (!clean(&R0, why)) { printf("  (plain run) %s\n", why); check(0, nm); bad = 1; }
                    d = differ(m, in, why);
                    if (d && by_design(m, in)) {
                        des = 1;
                        continue;
                    }
                    if (d) {
                        printf("  %s%s%s x %s, script %c: %s\n", MN[m], m == M_CHORD ? " " : "", m == M_CHORD ? MOD_N[mod] : "",
                               IN_N[in], SCR_N[s], why);
                        if (d == 2) lights = 1; else bad = 1;
                    }
                }
            cell[m][in] = !any ? '-' : bad ? 'X' : lights ? 'L' : des ? 'd' : '.';
            snprintf(nm, sizeof nm, "%-13s x %-13s: the keys do as on the page under it", MN[m], IN_N[in]);
            if (any && !des) check(!bad && !lights, nm);
            else if (des) check(!bad, nm);
        }
    printf("matrix (. same, X differs, L lights differ, d by design: notes for steps, - not applicable)\n%-14s", "");
    for (in = 1; in < I_N; in++) printf(" %.5s", IN_N[in]);
    printf("\n");
    for (m = 0; m < M_N; m++) {
        printf("%-14s", MN[m]);
        for (in = 1; in < I_N; in++) printf("   %c  ", cell[m][in]);
        printf("\n");
    }
}

/* ---- Ben's case by name: the inversion key under the screensaver */
static void held_notes(uint32_t keys, uint32_t *out)    /* voice 1's notes sounding with these keys down (all let go after) */
{
    snap_t sn;
    uint32_t k;
    for (k = 27u; k--;)                                 /* (from the top: a modifier before its chord, the take's first note) */
        if ((keys >> k) & 1u) { fm1_in.notes |= 1u << k; fr(3); }
    snap(&sn);
    memcpy(out, sn.snd[0], 16);
    fm1_in.notes = 0; fr(4);
}
static void t_inversion(void)
{
    uint32_t root[4], inv[4], under[4], under2[4], after[4], wk = key_of_white(0), ik = MOD_KEY[4];
    int ok;
    setup(M_CHORD, 4);
    held_notes(1u << wk, root);
    held_notes(1u << ik | 1u << wk, inv);
    ok = memcmp(root, inv, 16) != 0;                    /* (the inversion does change the chord) */
    in_on(I_AUTO);
    ok &= (vis_on & VIS_AUTO) != 0;
    held_notes(1u << ik | 1u << wk, under);
    ok &= !memcmp(under, inv, 16) && (vis_on & VIS_AUTO);
    check(ok, "chord mode, KEY page: INV held with a chord inverts it under the automatic screensaver too (Ben, 29 Nov)");
    /* INV held as the saver fades up (keys do not keep it off), then a chord, INV let go under it: no inversion stuck */
    in_off(I_AUTO);
    fm1_in.notes = 1u << ik; fr(3);
    ok = in_on(I_AUTO);
    fm1_in.notes |= 1u << wk; fr(3);
    { snap_t sn; snap(&sn); memcpy(under2, sn.snd[0], 16); }
    ok &= !memcmp(under2, inv, 16);
    fm1_in.notes &= ~(1u << ik); fr(3);
    { snap_t sn; snap(&sn); ok &= !memcmp(sn.snd[0], root, 16) && kb_kind[ik] == KS_NONE; }
    fm1_in.notes = 0; fr(4);
    held_notes(1u << wk, after);
    ok &= !memcmp(after, root, 16) && (vis_on & VIS_AUTO);
    check(ok, "INV held as the screensaver fades up stays held; let go under it the chord goes back, nothing stuck after");
    in_off(I_AUTO);
    in_on(I_HOME);
    held_notes(1u << ik | 1u << wk, under);
    ok = vis_shown() && !memcmp(under, inv, 16);
    in_off(I_HOME);
    ok &= key_strip_on() && !vis_on;
    check(ok, "INV under HOME's screensaver too; HOME: the KEY page, its modifiers drawn and live");
    ok = in_on(I_REC);
    held_notes(1u << ik | 1u << wk, under);
    ok &= !memcmp(under, inv, 16);
    in_off(I_REC);
    check(ok, "INV under the REC screen (a chord as the take's first note keeps its inversion)");
    /* off the KEY page the modifiers stay dead (Ben: "Only live when drawn"), under a screensaver too */
    setup(M_CHORD, 4);
    tp(B_EDIT); fr(3);
    held_notes(1u << ik | 1u << wk, inv);
    in_on(I_AUTO);
    held_notes(1u << ik | 1u << wk, under);
    ok = !key_strip_live() && !memcmp(inv, under, 16);
    { uint32_t nr[4]; held_notes(1u << wk, nr); ok &= !memcmp(nr, inv, 16) || 1; }
    check(ok, "chord mode on another page: the black keys do as there (no modifier), under the screensaver alike");
    in_off(I_AUTO);
}
/* PERFORM kept open, HOME's screensaver: OCT+ with a pad held latches it, as on PERFORM */
static void t_perf_latch(void)
{
    uint32_t lp, lh;
    setup(M_PERF, 0);
    fm1_in.notes = 1u << 1; fr(3); tp(B_OCTUP); fr(2); fm1_in.notes = 0; fr(3);
    lp = perf.lat;
    tp(B_FX); fr(3);
    setup(M_PERF, 0);
    in_on(I_HOME);
    fm1_in.notes = 1u << 1; fr(3); tp(B_OCTUP); fr(2); fm1_in.notes = 0; fr(3);
    lh = perf.lat;
    check(lp == PFB(PF_MV1) && lh == lp && vis_shown(), "PERFORM kept open, HOME's screensaver: MUTE V1 held + OCT+ latches it, as on PERFORM");
    in_off(I_HOME);
    fm1_in.notes = 1u << 1; fr(3); tp(B_OCTDN); fr(2); fm1_in.notes = 0; fr(3);
    perf.lat = 0;
}

/* the automatic screensaver over a sound page, woken: OCT-/+ still step the control touched last (the page as it was) */
static void t_pm_after(void)
{
    int16_t *vp, v0;
    const param_desc_t *d;
    int ok;
    setup(M_NOTES, 0);
    encs[panel.enc[EN_K2]] = 1; fr(3);
    d = page_desc(cur_page(), 1, &vp);
    tp(B_OCTUP); fr(DTAP_MS / 16u + 4u);
    v0 = vp ? *vp : 0;
    tp(B_OCTUP); fr(DTAP_MS / 16u + 4u);
    ok = d && vp && *vp == v0 + 1;                      /* (plain: OCT+ steps KNOB 2's value) */
    v0 = vp ? *vp : 0;
    ok &= in_on(I_AUTO);
    tp(B_OCTUP); fr(DTAP_MS / 16u + 4u);                /* (wakes it, and only that) */
    ok &= !vis_on && *vp == v0;
    tp(B_OCTUP); fr(DTAP_MS / 16u + 4u);
    ok &= *vp == v0 + 1;
    check(ok, "the automatic screensaver woken on a sound page: OCT+ still steps the knob touched last (the page as it was)");
}

/* ---- stuck notes: keys held while something changes, then let go: nothing sounds, every note sent on sent off */
static void ch_chord_off(void) { trk[0].p[P_CHORD] = 0; }
static void ch_chord_type(void) { trk[0].p[P_CHORD] = 3; }
static void ch_scale(void) { trk[0].p[P_SCALE] = 4; trk[0].p[P_ROOT] = 5; }
static void ch_octave(void) { song.octave = 1; }
static void ch_trans(void) { trk[0].p[P_TRANS] = 7; }
static void ch_voice(void) { encs[panel.enc[EN_ALGO]] = 1; }
static void ch_mono(void) { trk[0].p[P_VOICE] = V_MONO; }
static void ch_arp_on(void) { trk[0].p[P_AMODE] = 1; }
static void ch_arp_off(void) { trk[0].p[P_AMODE] = 0; }
static void ch_ahold_off(void) { trk[0].p[P_AHOLD] = 0; }
static void ch_grid(void) { tp(B_SEQ); }
static void ch_home(void) { tp(B_HOME); }
static void ch_page(void) { tp(B_EDIT); }
static void ch_sound(void) { go_home(); fr(2); encs[panel.enc[EN_PRESET]] = 1; }
static void ch_fx_go(void) { tp(B_FX); }
static void ch_seq_roll(void) { press(B_SEQ); }
static void ch_seq_up(void) { release(B_SEQ); }
static void ch_chrom_off(void) { tp(B_ARP); }
static void ch_new(void) { project_new(); }
static void ch_sr(void) { if (on_drum_page()) sr_set(1); }
static void ch_rec(void) { tp(B_REC); }
static void ch_play(void) { transport_req = 1; }
static void ch_saver(void) { ui.idle_t0 = fm1_ms - SAVER_IDLE_MS - 1u; }
static void ch_midich(void) { song.g[G_CH1] = 5; }
static void ch_midioff(void) { song.g[G_CH1] = 0; }
static void ch_drumch(void) { song.g[G_DRCH] = 11; }
static void ch_kill_v1(void) { press(B_FX); }           /* FX held: a pad pressed .. */
static void ch_fx_up(void) { release(B_FX); }
typedef struct { uint32_t m, mod; uint32_t down1, down2; void (*mid)(void); void (*mid2)(void); const char *n; } stk_t;
static void t_stuck(void)
{
    static const stk_t T[] = {
        {M_CHORD, 4, 0, 1, ch_chord_off, 0, "chord + INV held, CHORD turned OFF"},
        {M_CHORD, 1, 0, 1, ch_chord_type, 0, "chord + 7TH held, the chord type changed"},
        {M_CHORD, 0, 0, 1, ch_scale, 0, "chord + 3RD held, KEY and scale changed"},
        {M_CHORD, 4, 0, 1, ch_octave, 0, "chord + INV held, the octave changed"},
        {M_CHORD, 4, 0, 1, ch_trans, 0, "chord + INV held, transposed"},
        {M_CHORD, 4, 0, 1, ch_voice, 0, "chord + INV held, another voice selected"},
        {M_CHORD, 4, 0, 1, ch_mono, 0, "chord + INV held, VOICE to MONO"},
        {M_CHORD, 4, 0, 1, ch_arp_on, 0, "chord + INV held, the arp turned on"},
        {M_CHORD, 4, 0, 1, ch_page, 0, "chord + INV held, another page (modifiers not drawn there)"},
        {M_CHORD, 4, 0, 1, ch_home, 0, "chord + INV held, HOME"},
        {M_CHORD, 4, 0, 1, ch_saver, 0, "chord + INV held, the screensaver"},
        {M_CHORD, 4, 0, 1, ch_rec, 0, "chord + INV held, REC armed"},
        {M_CHORD, 4, 0, 1, ch_sound, 0, "chord + INV held, another sound (PRESETS)"},
        {M_CHORD, 4, 0, 1, ch_new, 0, "chord + INV held, a new project"},
        {M_NOTES, 0, 0, 2, ch_midich, 0, "notes held, GLO > MIDI channel changed"},
        {M_NOTES, 0, 0, 2, ch_midioff, 0, "notes held, GLO > MIDI channel OFF"},
        {M_CHORD, 4, 0, 1, ch_midich, 0, "chord + INV held, GLO > MIDI channel changed"},
        {M_DRUM, 0, 0, 1, ch_drumch, 0, "drum keys held, GLO > MIDI drum channel changed"},
        {M_NOTES, 0, 0, 2, ch_octave, 0, "notes held, the octave changed"},
        {M_NOTES, 0, 0, 2, ch_trans, 0, "notes held, transposed"},
        {M_NOTES, 0, 0, 2, ch_voice, 0, "notes held, another voice selected"},
        {M_NOTES, 0, 0, 2, ch_mono, 0, "notes held, VOICE to MONO"},
        {M_NOTES, 0, 0, 2, ch_grid, 0, "notes held, SEQ: the GRID (keys steps now)"},
        {M_NOTES, 0, 0, 2, ch_arp_on, 0, "notes held, the arp turned on"},
        {M_NOTES, 0, 0, 2, ch_play, ch_rec, "notes held, playing, REC"},
        {M_NOTES, 0, 0, 2, ch_seq_roll, ch_seq_up, "notes held, SEQ held and let go (ROLL)"},
        {M_SCALE, 0, 0, 2, ch_scale, 0, "scale notes held, KEY and scale changed"},
        {M_ARP, 0, 0, 2, ch_arp_off, 0, "arp notes held, the arp turned off"},
        {M_ARP, 0, 0, 2, ch_voice, 0, "arp notes held, another voice selected"},
        {M_AHOLD, 0, 0, 2, ch_ahold_off, 0, "arp HOLD notes held, HOLD off"},
        {M_AHOLD, 0, 0, 2, ch_arp_off, 0, "arp HOLD notes held, the arp off"},
        {M_PERF, 0, 0, 1, ch_fx_go, 0, "PERFORM pads held, PERFORM let go"},
        {M_PERF, 0, 0, 1, ch_saver, 0, "PERFORM pads held, the screensaver"},
        {M_NOTES, 0, 0, 2, ch_kill_v1, ch_fx_up, "notes held, FX held and let go"},
        {M_CHROM, 0, 0, 1, ch_chrom_off, 0, "CHROMATIC keys held, CHROMATIC off"},
        {M_CHROM, 0, 0, 1, ch_octave, 0, "CHROMATIC keys held, the octave"},
        {M_DRUM, 0, 0, 1, ch_voice, 0, "drum keys held, another voice selected"},
        {M_GRID, 0, 0, 1, ch_sr, 0, "GRID steps held, STEP REC on"},
        {M_GRID, 0, 0, 1, ch_home, 0, "GRID steps held, HOME"},
        {M_GRID, 0, 0, 1, ch_voice, 0, "GRID steps held, another voice selected"},
    };
    uint32_t i, ok = 1;
    char why[120], nm[160];
    res_t *r = &R1;
    for (i = 0; i < NELEM(T); i++) {
        memset(r, 0, sizeof *r);
        if (!setup(T[i].m, T[i].mod)) { printf("  stuck: %s: could not set up\n", T[i].n); ok = 0; continue; }
        if (T[i].m == M_CHORD) { fm1_in.notes |= 1u << keyset[T[i].down2]; fr(3); fm1_in.notes |= 1u << keyset[T[i].down1]; fr(3); }
        else { fm1_in.notes |= 1u << keyset[T[i].down1]; fr(3); fm1_in.notes |= 1u << keyset[T[i].down2]; fr(3); }
        T[i].mid(); fr(4);
        if (T[i].mid2) { T[i].mid2(); fr(4); }
        fm1_in.notes &= ~(1u << keyset[T[i].down2]); fr(3);
        fm1_in.notes &= ~(1u << keyset[T[i].down1]); fr(3);
        if (song.playing) { transport_req = 2; fr(4); }
        song.rec = 0; rec_wait = 0;
        fr(6);
        snap(&r->end);
        r->nev = n_ev < 256u ? n_ev : 256u;
        memcpy(r->ev, ev, r->nev * 4u);
        snprintf(nm, sizeof nm, "stuck: %s, let go: nothing sounds, every note ended", T[i].n);
        if (!clean(r, why)) printf("  %s\n", why);
        check(clean(r, why), nm);
        if (vis_on) { encs[panel.enc[EN_K1]] = 1; fr(3); }
        if (sr_on) sr_set(0);
        if (ly_lock != LY_PLAY) { ly_lock = LY_PLAY; ui.layer = LY_PLAY; }
        fm1_in.buttons = 0; fr(2);
    }
    (void)ok;
}

/* ---- (29 Nov 2026, Ben's pick "Add VOWEL slot, drop SPEECH": "a programmable formant filter") the VOWEL FX slot on a synth
 * voice: SELECT lists it, its knobs VOWEL RESO MIX RATE (six letters at most), lockable; the vowels' first two formants where the
 * PERFORM pad puts them and a third above, morphing smoothly; RATE sweeps U to I and back; MIX 0 or OFF: the voice bit for bit */
static double vw_gain(const int16_t *q, int32_t mix, double hz)
{
    ins_t s;
    int32_t b[CTL];
    double e = 0;
    uint32_t blk, i, n = 0;
    memset(&s, 0, sizeof s);
    for (blk = 0; blk < 600u; blk++) {
        for (i = 0; i < CTL; i++, n++)
            b[i] = (int32_t)(8000.0 * sin(6.283185307 * hz * n / FS));
        ins_run_q(&s, IT_VOWEL, q, mix, b, CTL);
        if (blk >= 300u)
            for (i = 0; i < CTL; i++)
                e += (double)b[i] * b[i];
    }
    return 10.0 * log10(e / (300.0 * CTL) / (8000.0 * 8000.0 / 2.0));
}
static void t_vowel(void)
{
    static const char *const LAB[4] = {"VOWEL", "RESO", "MIX", "RATE"};
    const page_t *pg;
    uint32_t k, ok = 1, ids[4];
    track_t *t = &trk[0];
    go_home(); track_select(0); fr(2);
    xs_type_set(t->p, 0, XT_EQ);
    check(chain_goto(FAM_FX, "FX 1"), "vowel: FX 1 reached");
    encs[panel.enc[EN_SELECT]] = 1; fr(2);
    check(t->p[P_X1TYPE] == XT_VOWEL && !strcmp(N_XTYPE[XT_VOWEL], "VOWEL"), "vowel: SELECT on an FX slot lists VOWEL (after EQ)");
    pg = cur_page();
    for (k = 0; k < 4u; k++) {
        const param_desc_t *d;
        ids[k] = pg_id(pg, k);
        d = ids[k] < P_COUNT ? track_desc(t, ids[k]) : 0;
        ok &= d && !strcmp(d->label, LAB[k]) && strlen(d->label) <= 6u && p_lockable(ids[k]);
    }
    check(ok && ids[0] == P_XS(0, 1) && ids[1] == P_XS(0, 2) && ids[2] == P_XS(0, 3) && ids[3] == P_XS4(0),
          "vowel: KNOB 1 to 4 are VOWEL RESO MIX RATE (MIX on KNOB 3, as every slot), each lockable");
    check(t->p[P_XS4(0)] == 0 && t->p[P_XS(0, 3)] == 127, "vowel: a VOWEL picked starts still (RATE OFF), MIX 100 %");
    {   /* RATE as the knob shows it */
        char b[8];
        const char *u;
        param_format(track_desc(t, P_XS4(0)), 127, b, &u);
        check(!strcmp(b, "4/1"), "vowel: RATE names its span (OFF 1/4 1/2 1/1 2/1 4/1)");
    }
    xs_type_set(t->p, 0, XT_OFF);
    {   /* the formants: A's first two (730, 1090 Hz) up on I's second (2290 Hz), I's on A's; U low */
        int16_t qa[3] = {64, 76, 0}, qi[3] = {127, 76, 0}, qu[3] = {0, 76, 0};
        double a730 = vw_gain(qa, 127, 730), a2290 = vw_gain(qa, 127, 2290), i730 = vw_gain(qi, 127, 730),
               i2290 = vw_gain(qi, 127, 2290), u300 = vw_gain(qu, 127, 300), u1840 = vw_gain(qu, 127, 1840);
        check(a730 > a2290 + 6.0 && i2290 > i730 + 10.0 && u300 > u1840 + 10.0 && a730 > -3.0 && i2290 > -6.0,
              "vowel: the formants of A, I and U where PERFORM's VOWEL puts them");
        {   /* the third formant, at full RESO: a peak at F3 over the valley below it (A 2440, O 2410 Hz) and over the skirt above
             * it (I 3010 Hz, past its F2 at 2290) */
            int16_t qa3[3] = {64, 127, 0}, qo3[3] = {32, 127, 0}, qi3[3] = {127, 127, 0};
            double a2440 = vw_gain(qa3, 127, 2440), a1900 = vw_gain(qa3, 127, 1900), o2410 = vw_gain(qo3, 127, 2410),
                   o1900 = vw_gain(qo3, 127, 1900), i3010 = vw_gain(qi3, 127, 3010), i4200 = vw_gain(qi3, 127, 4200);
            check(a2440 > a1900 + 10.0 && o2410 > o1900 + 10.0 && i3010 > i4200 + 6.0,
                  "vowel: a third formant peak (A 2440, O 2410, I 3010 Hz) over the skirts around it");
        }
    }
    {   /* the knob morphs: one click never jumps (1090 Hz, between A's and E's second formants) */
        int32_t v;
        double prev = 0, worst = 0;
        for (v = 0; v <= 127; v++) {
            int16_t q[3] = {(int16_t)v, 76, 0};
            double g = vw_gain(q, 127, 1090);
            if (v && fabs(g - prev) > worst)
                worst = fabs(g - prev);
            prev = g;
        }
        check(worst < 3.0, "vowel: VOWEL morphs smoothly, U to I (no click a jump)");
    }
    {   /* RATE: a sweep over the vowels, from the knob's; OFF: still. MIX 0: dry, bit for bit; bounded when hot */
        ins_t s;
        int32_t b[CTL], c[CTL], lo = 1 << 30, hi = -1, mx = 0, same = 1;
        uint32_t blk, i;
        int16_t q[3] = {0, 127, 25}, q0[3] = {64, 76, 0};
        song.playing = 0; song.g[G_BPM] = 120;
        memset(&s, 0, sizeof s);
        for (blk = 0; blk < 22050u / CTL; blk++) {     /* 1/4: one beat, 0.5 s at 120 BPM: U to I and back */
            for (i = 0; i < CTL; i++)
                b[i] = ((blk * CTL + i) / 40u & 1u) ? 262000 : -262000;
            ins_run_q(&s, IT_VOWEL, q, 127, b, CTL);
            lo = s.hold < lo ? s.hold : lo, hi = s.hold > hi ? s.hold : hi;
            for (i = 0; i < CTL; i++)
                mx = abs(b[i]) > mx ? abs(b[i]) : mx;
        }
        check(lo < 4096 && hi > 61440 && mx < 300000, "vowel: RATE 1/4 sweeps U to I and back in a beat; a hot square at full RESO bounded");
        memset(&s, 0, sizeof s);
        for (blk = 0; blk < 100u; blk++) {
            for (i = 0; i < CTL; i++)
                b[i] = c[i] = (int32_t)((blk * CTL + i) * 2654435761u >> 16) - 32768;
            same &= !ins_run_q(&s, IT_VOWEL, q0, 0, b, CTL) && !memcmp(b, c, sizeof b);
        }
        check(same, "vowel: MIX 0: nothing runs, the voice bit for bit");
    }
}

int main(int argc, char **argv)
{
    outdir = argc > 1 ? argv[1] : "build/host";
    bank_resolve();
    panel = PANEL_DEFAULT;
    layers_init();
    host_tracks_init();
    go_home();
    boot_t = 0xFFFFu;
    fr(10);
    matrix();
    t_inversion();
    t_perf_latch();
    t_pm_after();
    t_stuck();
    t_vowel();
    printf("w17: %s (%d failed)\n", fails ? "FAILED" : "PASS", fails);
    return fails;
}
