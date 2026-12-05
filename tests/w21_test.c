/* SPDX-License-Identifier: GPL-3.0-only */
/* 4 Dec 2026, the fills (Ben: "check that the fill command actually does something? It would be best if it just played a random
 * fill from a small library of drum fills, bass line fills, keys fills and lead fills that followed the key / chords"; pickers:
 * AUTO on by default, the Rytm's FILL / NOFL steps when set to STEPS; "Replace for the fill"; "Yours win if any are set"; "Last 1
 * or 2 beats of the bar"), on the real UI and sequencer (the ui_pages_test harness, as w18). What is heard is read from the notes
 * the sequencer sends out (MIDI OUT, each voice on its channel, the drums on 10), with the clock's 64th they fell in:
 *   default   FILL MODE is AUTO in a new project, a project saved before it loads AUTO, STEPS is kept by a project; SEQ >
 *             PATTERN 2/2 KNOB 4 turns it (FILL AUTO / STEPS), the SEQ hold screen says which while a fill is on
 *   replace   a fill bar (SEQ + D#4): the bar plays as written up to the last 1 or 2 beats, then all four parts play a fill
 *             instead of their pattern (none of the pattern's notes there), and the next bar is the pattern again from its one
 *   key       the fills' notes: the keys only the chord's tones (now or next), bass and lead in the KEY (or a semitone into the
 *             next chord's root), in two keys; each part in its register
 *   repeat    a latched fill: a fill every bar in its last beats, the pattern between; never the same fill twice in a row
 *   steps     STEPS: the fill exactly as before (no marks: as no fill at all; FILL steps play, NOFL steps rest), no library
 *   yours     AUTO, a voice with a FILL step: its own steps, the other parts the library's
 *   spice     SPICE at 100 % on every part: the fill's notes the same as at 0 % (SPICE adds nothing to a fill)
 *   mute      a muted voice stays silent through the fill; ARP on a voice: its fill notes go through the arp
 *   stuck     no note left on after a fill let go, STOP in the middle of one, a project changed under one
 * Exit status: the number of failed checks. Run: build/host/w21_test DIR. Not run by tests/run_tests.sh: w21_test DIR wav WAVDIR
 * (a 4-bar loop of the default sounds with a fill on its last bar, three different fills, and the loop without one). */
#define UI_PAGES_HARNESS_ONLY 1
#define REAL_PROJECT 1
#define UKIT_FLASH_TEST 1
#define W18_NO_MAIN 1
#include "w18_test.c"
#include <sys/stat.h>

/* ---- the notes sent: their 64th from PLAY (the clock before the block), channel, note, velocity (0: a note-off) */
typedef struct { uint32_t t; uint8_t ch, note, vel; } nev_t;
#define NNEV 40000u
static nev_t nev[NNEV];
static uint32_t nn, n_on[16][128], n_off[16][128];
static void drain(uint32_t t64)
{
    while (mo_r != mo_w) {
        uint32_t p = midi_out_q[mo_r % MQ], st = (p >> 8) & 0xF0u, ch = (p >> 8) & 15u, n = (p >> 16) & 127u;
        mo_r++;
        if (st != 0x90u && st != 0x80u)
            continue;
        if (st == 0x90u)
            n_on[ch][n]++;
        else
            n_off[ch][n]++;
        if (nn < NNEV)
            nev[nn].t = t64, nev[nn].ch = (uint8_t)ch, nev[nn].note = (uint8_t)n, nev[nn].vel = st == 0x90u ? (uint8_t)((p >> 24) & 127u) : 0, nn++;
    }
}
static uint32_t now64(void) { return clk_beat * 16u + clk_pos / FL_U64; }

/* ---- the song: A minor (or moved up tr semitones), Am7 Fmaj7 Cmaj7 G, a bar each over 4 bars (64 steps of 1/16) */
static const uint8_t CHORD[4][4] = {{57, 60, 64, 67}, {53, 57, 60, 64}, {48, 52, 55, 59}, {50, 55, 59, 62}};
static const uint8_t BASSR[4] = {33, 29, 36, 31};
static const uint8_t ROOTPC[4] = {9, 5, 0, 7};      /* (the fourth: G over D) */
static const uint8_t LEADN[16] = {76, 0, 72, 0, 74, 0, 76, 0, 0, 79, 0, 76, 74, 0, 72, 0};
static int32_t song_tr;
static void note_step(track_t *t, uint32_t i, const uint8_t *n, uint32_t k, uint32_t vel)
{
    step_t *s = &t->step[i % NSTEP];
    uint32_t j;
    memset(s, 0, sizeof *s);
    s->time = ST_NOTE, s->n = (uint8_t)k, s->vel = (uint8_t)vel;
    for (j = 0; j < k; j++)
        s->note[j] = (uint8_t)(n[j] + song_tr);
}
static void song_set(int32_t tr, uint32_t root, uint32_t scale)
{
    uint32_t b, i;
    fresh();
    memset(fl.last, 0xFF, sizeof fl.last);                 /* (each run from the same start) */
    song_tr = tr;
    usb.config = 1;
    song.g[G_MIDI] = 1;
    song.g[G_BPM] = 120;
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_SLEN] = 64, trk[i].p[P_SDIV] = 2;
    for (i = 0; i < NPART; i++)
        trk[i].p[P_ROOT] = (int16_t)root, trk[i].p[P_SCALE] = (int16_t)scale;
    for (b = 0; b < 4u; b++) {
        uint32_t s0 = b * 16u;
        note_step(&trk[0], s0, CHORD[b], 4, 96);           /* keys: the chord on the one, tied a beat, and on the "and" of 3 */
        for (i = 1; i < 4u; i++)
            trk[0].step[s0 + i].time = ST_TIE;
        note_step(&trk[0], s0 + 10u, CHORD[b], 4, 90);
        trk[0].step[s0 + 11u].time = ST_TIE;
        for (i = 0; i < 16u; i += 2u) {                    /* bass: 8ths on the root, the octave on the last */
            uint8_t r = (uint8_t)(BASSR[b] + (i == 14u ? 12 : 0));
            note_step(&trk[1], s0 + i, &r, 1, 100);
        }
        for (i = 0; i < 16u; i++)                          /* lead: a phrase each bar */
            if (LEADN[i])
                note_step(&trk[2], s0 + i, &LEADN[i], 1, 92);
        for (i = 0; i < 16u; i++) {                        /* drums: four on the floor, 2 and 4, 8th hats, open hats off the beat */
            uint32_t st = s0 + i;
            if (i % 4u == 0u)
                dpat.vel[st][0] = 110;
            if (i == 4u || i == 12u)
                dpat.vel[st][2] = 105;
            if (i % 4u == 2u)
                dpat.vel[st][5] = 80;
            else if (i % 2u == 0u)
                dpat.vel[st][4] = 85;
        }
    }
    for (i = 0; i < NTRK; i++)
        trk[i].seq_active = 1;
}
/* play bars bars from PLAY (hook: called before every block with the bar), the notes into nev; STOP after it unless keep */
static void (*bar_hook)(uint32_t bar, uint32_t p64);
static uint8_t w0_seen[64], picks[64][NTRK];
static void play_bars(uint32_t bars, int keep)
{
    uint32_t guard = 0;
    nn = 0;
    memset(n_on, 0, sizeof n_on), memset(n_off, 0, sizeof n_off), memset(w0_seen, 0, sizeof w0_seen);
    mo_r = mo_w;
    transport_req = 1;
    blocks(1);
    drain(0);
    while (song.playing && clk_beat < bars * 4u && guard++ < 400000u) {
        uint32_t t = now64();
        if (bar_hook)
            bar_hook(clk_beat / 4u, t % 64u);
        blocks(1);
        drain(t);
        if (fl.on && fl.seen == t / 64u && t / 64u < 64u) {   /* (the bar the block began in) */
            w0_seen[t / 64u] = fl.w0;
            memcpy(picks[t / 64u], fl.pick, NTRK);
        }
    }
    if (!keep) {
        uint32_t t = now64();
        transport_req = 2;
        blocks(2);
        drain(t);
        blocks(400);
        drain(t);
    }
}
static nev_t refv[NNEV];
static uint32_t nref;
static void keep_ref(void) { memcpy(refv, nev, nn * sizeof nev[0]); nref = nn; }
/* the note-ons of channel ch (16: every channel) in 64ths [a, b) of list v (n) */
static uint32_t ons_in(const nev_t *v, uint32_t n, uint32_t ch, uint32_t a, uint32_t b, nev_t *out)
{
    uint32_t i, k = 0;
    for (i = 0; i < n; i++)
        if (v[i].vel && v[i].t >= a && v[i].t < b && (ch > 15u || v[i].ch == ch)) {
            if (out)
                out[k] = v[i];
            k++;
        }
    return k;
}
static int same_ons(uint32_t ch, uint32_t a, uint32_t b, uint8_t skip_crash_at)
{
    static nev_t x[4000], y[4000];
    uint32_t nx = ons_in(refv, nref, ch, a, b, x), ny = ons_in(nev, nn, ch, a, b, y), i, j;
    for (i = j = 0; i < ny; i++)                            /* (the crash a fill may put on the next one) */
        if (!(skip_crash_at && y[i].ch == 9u && y[i].note == 49u && y[i].t == a))
            y[j++] = y[i];
    ny = j;
    if (nx != ny)
        return 0;
    for (i = 0; i < nx; i++)
        if (x[i].t != y[i].t || x[i].ch != y[i].ch || x[i].note != y[i].note || x[i].vel != y[i].vel)
            return 0;
    return 1;
}
static int balanced(void)                                   /* every synth note sent on was sent off (the drums: one-shots) */
{
    uint32_t c, n;
    for (c = 0; c < 3u; c++)
        for (n = 0; n < 128u; n++)
            if (n_on[c][n] != n_off[c][n])
                return 0;
    return 1;
}
static int silent(void) { return !gated(&trk[0]) && !gated(&trk[1]) && !gated(&trk[2]); }

static uint32_t arm_bar = 0xFFu;
static void hook_arm(uint32_t bar, uint32_t p64) { if (bar + 1u == arm_bar && p64 == 8u) fill_arm = 1; }
static void hook_lat(uint32_t bar, uint32_t p64) { (void)bar, (void)p64; fill_lat = 1; }

/* ---- default */
static void t21_default(void)
{
    static project_t p;
    fresh();
    check(fill_mode == 0u, "default: a new project's FILL MODE is AUTO");
    fill_mode = 1;
    proj_capture(&p);
    fill_mode = 0;
    proj_apply(&p.c, 1);
    check(fill_mode == 1u, "default: STEPS is kept by the project");
    fill_mode = 0;
    proj_apply(&p.c, 0);
    check(fill_mode == 0u, "default: a pattern (A-D) switched to leaves it (the project's)");
    p.c.g[PROJ_FILLM] = 0;                                  /* (as saved before: the spare global 0) */
    fill_mode = 1;
    proj_apply(&p.c, 1);
    check(fill_mode == 0u, "default: a project saved before FILL MODE loads AUTO");
    fill_mode = 1;
    fresh();
    check(fill_mode == 0u, "default: NEW is AUTO again");
    /* the page: SEQ, SEQ (PATTERN), SEL (2/2): KNOB 4 */
    go_home(); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(2); tap(B_SCL); frames(3);
    check(cur_cat() == CT_PATT && syn_hcur() == TH_PATT + 1u, "default: SEQ, SEQ, SEL: PATTERN 2/2");
    encs[panel.enc[EN_K4]] = 1; frames(3);
    check(fill_mode == 1u && strstr(ui.msg, "FILL STEPS") != 0, "default: PATTERN 2/2 KNOB 4 right: FILL STEPS");
    ui.msg_t = 0; ui.force = 1; frame(); ppm("w21-pattern-fill-steps");
    encs[panel.enc[EN_K4]] = -1; frames(3);
    check(fill_mode == 0u && strstr(ui.msg, "FILL AUTO") != 0, "default: .. left: FILL AUTO");
    ui.msg_t = 0; ui.force = 1; frame(); ppm("w21-pattern-fill-auto");
    go_home(); frames(2);
    song_set(0, 9, 2);
    transport_req = 1; blocks(200);
    press(B_SEQ); frames(F_SHOW); press(B_PLAY); frames(3);
    check(fill_held && fill_now && song.playing && str_eq(sub_line(), "fill on: auto"),
          "default: SEQ + PLAY held: the fill, playing on; the SEQ screen says fill on: auto");
    ppm("w21-seq-fill-on");
    release(B_PLAY); frames(2); release(B_SEQ); frames(2);
    check(!fill_held && song.playing, "default: .. let go: the fill ends, the song plays on");
    transport_req = 2; blocks(400);
}

/* ---- replace, and the pattern back on the one */
static void t21_replace(void)
{
    uint32_t c, ok_before = 1, ok_win = 1, ok_after, w;
    static nev_t x[2000], y[2000];
    song_set(0, 9, 2);
    bar_hook = 0;
    play_bars(4, 0);
    keep_ref();
    check(ons_in(refv, nref, 0, 0, 256, 0) && ons_in(refv, nref, 1, 0, 256, 0) && ons_in(refv, nref, 2, 0, 256, 0) &&
          ons_in(refv, nref, 9, 0, 256, 0), "replace: the song plays on every part (the reference)");
    song_set(0, 9, 2);
    arm_bar = 1, bar_hook = hook_arm;
    fl_seed = 0x1234567u;
    play_bars(4, 0);
    bar_hook = 0;
    w = w0_seen[1];
    check(w == 32u || w == 48u, "replace: the fill bar's fill starts on beat 3 or 4 (the last 2 or 1 beats)");
    check(!w0_seen[0] && !w0_seen[2] && !w0_seen[3], "replace: no fill in the bars around it");
    for (c = 0; c < 16u; c++)
        ok_before &= same_ons(c, 0, 64u + w, 0);
    check(ok_before, "replace: the bars before and the fill bar up to the fill exactly as written");
    for (c = 0; c < 4u; c++) {
        uint32_t ch = c < 3u ? c : 9u, nx = ons_in(refv, nref, ch, 64u + w, 128, x), ny = ons_in(nev, nn, ch, 64u + w, 128, y), i, j, shared = 0;
        for (i = 0; i < ny; i++)
            for (j = 0; j < nx; j++)
                shared += x[j].t == y[i].t && x[j].note == y[i].note;
        ok_win &= ny > 0u && (nx != ny || shared != ny);
        printf("  fill part %u: %u notes in the window (the pattern had %u, %u at the same time and pitch)\n", (unsigned)c,
               (unsigned)ny, (unsigned)nx, (unsigned)shared);
    }
    check(ok_win, "replace: in the fill's beats every part (keys, bass, lead, drums) plays a fill, not its pattern");
    ok_after = 1;
    for (c = 0; c < 16u; c++)
        ok_after &= same_ons(c, 128, 256, 1);
    check(ok_after, "replace: the next bar is the pattern again from its one (the bars after exactly as written)");
    check(balanced() && silent(), "replace: nothing left on (MIDI balanced, every voice let go)");
}

/* ---- the key, the register */
static uint32_t pcs(const uint8_t *n, uint32_t k, int32_t tr)
{
    uint32_t m = 0, i;
    for (i = 0; i < k; i++)
        m |= 1u << ((n[i] + tr + 120) % 12);
    return m;
}
static void key_run(int32_t tr, uint32_t root, uint32_t scale, uint32_t *bad, uint32_t *count, uint32_t *reg)
{
    uint32_t i, sm = 0;
    for (i = 0; i < 12u; i++)
        if ((SCALE_MASK[scale] >> i) & 1u)
            sm |= 1u << ((i + root) % 12u);
    song_set(tr, root, scale);
    bar_hook = hook_lat;
    fl_seed = 0xBEEF + (uint32_t)tr;
    play_bars(24, 0);
    bar_hook = 0;
    fill_lat = 0;
    for (i = 0; i < nn; i++) {
        uint32_t bar = nev[i].t / 64u, at = nev[i].t % 64u, b4 = bar % 4u, cur, nxt, nr, pc = nev[i].note % 12u, okp;
        if (!nev[i].vel || nev[i].ch > 2u || !w0_seen[bar % 64u] || at < w0_seen[bar % 64u])
            continue;
        cur = pcs(CHORD[b4], 4, tr), nxt = pcs(CHORD[(b4 + 1u) % 4u], 4, tr), nr = (ROOTPC[(b4 + 1u) % 4u] + (uint32_t)tr) % 12u;
        if (nev[i].ch == 0u)
            okp = ((cur | nxt) >> pc) & 1u;               /* keys: the chord's tones */
        else
            okp = ((sm >> pc) & 1u) || pc == (nr + 1u) % 12u || pc == (nr + 11u) % 12u;
        bad[nev[i].ch] += !okp;
        if (!okp || getenv("W21_V"))
            printf("    %s ch %u bar %u at %u note %u (tr %d) picks %u %u %u w0 %u\n", okp ? "  " : "OUT", nev[i].ch, (unsigned)bar, (unsigned)at, nev[i].note, (int)tr,
                   picks[bar % 64u][0], picks[bar % 64u][1], picks[bar % 64u][2], w0_seen[bar % 64u]);
        count[nev[i].ch]++;
        if (getenv("W21_R"))
            printf("    reg ch %u note %u tr %d\n", nev[i].ch, nev[i].note, (int)tr);
        if (nev[i].ch == 1u)                              /* the register: the bass about its line (29 .. 48), the lead about its */
            *reg += nev[i].note + 0u < 29u + tr - 7 || nev[i].note > 48u + tr + 7;
        else if (nev[i].ch == 2u)
            *reg += nev[i].note + 0u < 72u + tr - 7 || nev[i].note > 84u + tr + 12;
        else
            *reg += nev[i].note + 0u < 48u + tr - 7 || nev[i].note > 67u + tr + 12;
    }
}
static void t21_key(void)
{
    uint32_t bad[3] = {0}, cnt[3] = {0}, reg = 0;
    key_run(0, 9, 2, bad, cnt, &reg);                      /* A minor */
    key_run(7, 7, 1, bad, cnt, &reg);                      /* the same 7 up, in G major (Em7 Cmaj7 Gmaj7 D) */
    printf("  keys %u notes (%u out), bass %u (%u out), lead %u (%u out), %u out of register\n", (unsigned)cnt[0], (unsigned)bad[0],
           (unsigned)cnt[1], (unsigned)bad[1], (unsigned)cnt[2], (unsigned)bad[2], (unsigned)reg);
    check(cnt[0] > 40u && !bad[0], "key: the keys' fills play only the chord's tones (the chord now or the next), in two keys");
    check(cnt[1] > 40u && !bad[1], "key: the bass fills in the KEY (or a semitone into the next chord's root), in two keys");
    check(cnt[2] > 40u && !bad[2], "key: the lead fills in the KEY (or a semitone into the next chord's root), in two keys");
    check(!reg, "key: each part's fill in its register (around its pattern's notes)");
}

/* ---- repeat */
static void t21_repeat(void)
{
    uint32_t b, every = 1, rep = 0, between = 1;
    song_set(0, 9, 2);
    bar_hook = 0;
    play_bars(12, 0);
    keep_ref();
    song_set(0, 9, 2);
    bar_hook = hook_lat;
    fl_seed = 99;
    play_bars(12, 0);
    bar_hook = 0;
    fill_lat = 0;
    for (b = 0; b < 12u; b++) {
        every &= w0_seen[b] == 32u || w0_seen[b] == 48u;
        if (b) {
            uint32_t k;
            for (k = 0; k < NTRK; k++)
                rep += picks[b][k] == picks[b - 1u][k] && w0_seen[b] == w0_seen[b - 1u];
        }
        between &= same_ons(16, b * 64u, b * 64u + w0_seen[b], b > 0u);
    }
    check(every, "repeat: a latched fill plays a fill in the last beats of every bar");
    check(between, "repeat: .. and the pattern as written between them");
    check(!rep, "repeat: never the same fill twice in a row on a part");
    check(balanced() && silent(), "repeat: nothing left on");
}

/* ---- steps, yours */
static void marks(void)                                    /* the bass: an extra note on step 23 FILL ONLY, step 24 NO FILL */
{
    uint8_t n = 40;
    note_step(&trk[1], 23, &n, 1, 100);
    step_fill_set(&trk[1], 23, FC_FILL);
    step_fill_set(&trk[1], 24, FC_NOFILL);
}
static void t21_steps(void)
{
    uint32_t c, ok = 1;
    song_set(0, 9, 2);
    play_bars(4, 0);
    keep_ref();
    song_set(0, 9, 2);
    fill_mode = 1;
    bar_hook = hook_lat;
    play_bars(4, 0);
    bar_hook = 0;
    fill_lat = 0;
    for (c = 0; c < 16u; c++)
        ok &= same_ons(c, 0, 256, 0);
    check(ok && !w0_seen[0] && !w0_seen[1] && !w0_seen[2] && !w0_seen[3],
          "steps: STEPS, no step marked: a latched fill changes nothing (as before), no library fill");
    /* the marks: STEPS + the fill: step 23 plays, step 24 rests */
    song_set(0, 9, 2);
    marks();
    fill_mode = 1;
    bar_hook = hook_lat;
    play_bars(2, 0);
    bar_hook = 0;
    fill_lat = 0;
    {
        static nev_t y[200];
        uint32_t ny = ons_in(nev, nn, 1, 23u * 4u, 25u * 4u, y), i, s23 = 0, s24 = 0;
        for (i = 0; i < ny; i++)
            s23 += y[i].t == 23u * 4u, s24 += y[i].t == 24u * 4u;
        check(s23 == 1u && s24 == 0u, "steps: STEPS + the fill: a FILL step plays, a NO FILL step rests (the Rytm's way)");
        keep_ref();                                        /* (the bass with its own steps under a fill: for yours) */
    }
    song_set(0, 9, 2);
    marks();
    fill_mode = 0;
    bar_hook = hook_lat;
    fl_seed = 5;
    play_bars(2, 0);
    bar_hook = 0;
    fill_lat = 0;
    check(same_ons(1, 0, 128, 0), "yours: AUTO, the bass has FILL / NOFL steps: it plays its own steps under the fill");
    {
        static const uint8_t CH3[3] = {0, 2, 9};
        static nev_t x[2000], y[2000];
        uint32_t w = w0_seen[0], c2, okw = w != 0u;
        for (c2 = 0; c2 < 3u; c2++) {
            uint32_t nx = ons_in(refv, nref, CH3[c2], w, 64, x), ny = ons_in(nev, nn, CH3[c2], w, 64, y);
            okw &= ny > 0u && (nx != ny || memcmp(x, y, nx * sizeof x[0]) != 0);
        }
        check(okw, "yours: .. and the keys, lead and drums play the library's fills");
    }
}

/* ---- spice */
static void t21_spice(void)
{
    static nev_t a[3000];
    uint32_t na, b, ok = 1, c;
    song_set(0, 9, 2);
    bar_hook = hook_lat;
    fl_seed = 777;
    play_bars(4, 0);
    memcpy(a, nev, (nn < 3000u ? nn : 3000u) * sizeof a[0]);
    na = nn < 3000u ? nn : 3000u;
    memcpy(refv, a, na * sizeof a[0]);
    nref = na;
    song_set(0, 9, 2);
    for (c = 0; c < NPART; c++)
        mxt[c].spice = 100;
    drum_spice = 100;
    fl_seed = 777;
    play_bars(4, 0);
    bar_hook = 0;
    fill_lat = 0;
    for (b = 0; b < 4u; b++)
        for (c = 0; c < 16u; c++) {
            ok &= same_ons(c, b * 64u + w0_seen[b], b * 64u + 64u, 0);
            if (getenv("W21_S") && !same_ons(c, b * 64u + w0_seen[b], b * 64u + 64u, 0)) {
                static nev_t x[300], y[300];
                uint32_t nx = ons_in(refv, nref, c, b * 64u + w0_seen[b], b * 64u + 64u, x), ny = ons_in(nev, nn, c, b * 64u + w0_seen[b], b * 64u + 64u, y), i;
                printf("  bar %u ch %u w0 %u\n", b, c, w0_seen[b]);
                for (i = 0; i < nx || i < ny; i++)
                    printf("    %3u %3u   |  %3u %3u\n", i < nx ? x[i].t : 0, i < nx ? x[i].note : 0, i < ny ? y[i].t : 0, i < ny ? y[i].note : 0);
            }
        }
    check(ok && w0_seen[0], "spice: SPICE 100 % on every part: the fills' notes exactly as at 0 % (SPICE adds nothing to a fill)");
    for (c = 0; c < NPART; c++)
        mxt[c].spice = 0;
    drum_spice = 0;
}

/* ---- mute, arp */
static void t_mute_arp(void)
{
    uint32_t b, loud = 0, arped = 0, notes = 0;
    song_set(0, 9, 2);
    trk[2].p[P_MUTE] = 1;
    fill_lat = 1;
    transport_req = 1;
    for (b = 0; b < 4u * 2756u; b++) {
        blocks(1);
        if (fl.on)
            loud += gated(&trk[2]) != 0u;
    }
    transport_req = 2; blocks(400);
    fill_lat = 0;
    check(!loud, "mute: a muted voice stays silent through its fill");
    song_set(0, 9, 2);
    trk[2].p[P_AMODE] = 1, trk[2].p[P_ARATE] = 3;
    fill_lat = 1;
    mo_r = mo_w;
    transport_req = 1;
    for (b = 0; b < 4u * 2756u; b++) {
        blocks(1);
        if (getenv("W21_A") && fl.on && b % 50u == 0u)
            printf("  b %u own %x amode %d seq_arp %u seq_n %u arp_note %u gated %u role %u\n", b, fl.own, trk[2].p[P_AMODE], trk[2].seq_arp, trk[2].seq_n, trk[2].arp_note, gated(&trk[2]), fl.role[2]);
        if (fl.on && (fl.own & 4u)) {
            arped += trk[2].seq_arp && trk[2].arp_note;
            notes += gated(&trk[2]) != 0u;
        }
    }
    transport_req = 2; blocks(400);
    fill_lat = 0;
    check(arped > 100u, "arp: ARP on a voice: its fill's notes go through the arp (as sequenced steps)");
    check(silent() && !trk[2].arp_note, "arp: .. nothing left on after STOP");
}

/* ---- stuck */
static void t21_stuck(void)
{
    uint32_t b;
    song_set(0, 9, 2);
    trk[0].p[P_REL] = 0;
    fill_held = 1;                                         /* held, let go in the middle of a fill */
    nn = 0, mo_r = mo_w;
    memset(n_on, 0, sizeof n_on), memset(n_off, 0, sizeof n_off);
    transport_req = 1;
    for (b = 0; b < 2756u * 2u; b++) {
        uint32_t t = now64();
        if (clk_beat == 7u && clk_pos > BEAT_U / 2u)
            fill_held = 0;
        blocks(1);
        drain(t);
    }
    {
        uint32_t t = now64();
        transport_req = 2; blocks(400); drain(t);
    }
    check(balanced() && silent(), "stuck: a held fill let go in the middle: nothing left on");
    song_set(0, 9, 2);
    fill_lat = 1;
    nn = 0, mo_r = mo_w;
    memset(n_on, 0, sizeof n_on), memset(n_off, 0, sizeof n_off);
    transport_req = 1;
    for (b = 0; b < 2756u * 4u && !(fl.on && clk_pos > BEAT_U / 3u && (clk_beat & 3u) == 3u); b++) {
        uint32_t t = now64();
        blocks(1);
        drain(t);
    }
    {
        uint32_t t = now64(), was = fl.on;
        transport_req = 2; blocks(400); drain(t);
        check(was && balanced() && silent() && !fl.on && !fill_lat, "stuck: STOP in the middle of a fill: it ends, nothing left on");
    }
    song_set(0, 9, 2);
    fill_lat = 1;
    transport_req = 1;
    for (b = 0; b < 2756u * 4u && !(fl.on && (clk_beat & 3u) == 3u); b++)
        blocks(1);
    panic_req = (uint8_t)((1u << NTRK) - 1u);              /* (a project loaded under it: every note let go) */
    blocks(1);
    fill_lat = 0;
    blocks(2756u);
    transport_req = 2; blocks(400);
    check(silent(), "stuck: every note let go under a fill (a project changed): nothing left on");
}

/* ---- the previews: the default sounds, the song, a fill on bar 4 */
static void w21_wav_one(const char *dir, const char *name, uint32_t seed, int fill)
{
    static int32_t o[2u * CTL];
    char path[600];
    FILE *f;
    uint32_t nb = 0, b, frames = 0, w = 0;
    snprintf(path, sizeof path, "%s/%s.wav", dir, name);
    f = fopen(path, "wb");
    if (!f)
        return;
    song_set(0, 9, 2);
    song.g[G_MIDI] = 0;
    fl_seed = seed;
    wav_hdr(f, 0);
    transport_req = 1;
    for (b = 0; b < 4000000u; b++) {
        uint32_t i;
        if (fill && clk_beat == 9u)
            fill_arm = 1;                                  /* (SEQ + D#4 in bar 3: bar 4 is the fill bar) */
        if (song.playing && clk_beat >= 16u)
            break;
        mix_block(o, CTL);
        if (fl.on)
            w = fl.w0;
        for (i = 0; i < CTL; i++)
            wav_put(f, o[2u * i], o[2u * i + 1u]);
        frames += CTL;
        nb++;
    }
    for (b = 0; b < 1378u; b++) {                          /* (and the next one: the crash, the pattern back) */
        uint32_t i;
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            wav_put(f, o[2u * i], o[2u * i + 1u]);
        frames += CTL;
    }
    transport_req = 2;
    fseek(f, 0, SEEK_SET);
    wav_hdr(f, frames);
    fclose(f);
    blocks(400);
    if (fill)
        printf("  %s: the fill over the last %u beat%s (drums %u, keys %u, bass %u, lead %u)\n", path, (unsigned)(64u - w) / 16u,
               w == 48u ? "" : "s", (unsigned)fl.last[3], (unsigned)fl.last[0], (unsigned)fl.last[1], (unsigned)fl.last[2]);
}
static void w21_wavs(const char *dir)
{
    static const uint32_t SEEDS[3] = {0x51ED, 0xF111, 0x3C3C};
    mkdir(dir, 0755);
    w21_wav_one(dir, "loop_no_fill", 1, 0);
    w21_wav_one(dir, "fill_1", SEEDS[0], 1);
    w21_wav_one(dir, "fill_2", SEEDS[1], 1);
    w21_wav_one(dir, "fill_3", SEEDS[2], 1);
}

int main(int argc, char **argv)
{
    outdir = argc > 1 ? argv[1] : "build/host";
    memset(nor, 0xFF, sizeof nor);
    bank_resolve();
    panel = PANEL_DEFAULT;
    layers_init();
    power_cycle();
    go_home();
    frames(10);
    if (argc > 3 && !strcmp(argv[2], "wav")) {
        w21_wavs(argv[3]);
        return 0;
    }
    t21_default();
    t21_replace();
    t21_key();
    t21_repeat();
    t21_steps();
    t21_spice();
    t_mute_arp();
    t21_stuck();
    printf("w21: %s (%d failed)\n", fails ? "FAILED" : "PASS", fails);
    return fails;
}
