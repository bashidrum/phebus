/* SPDX-License-Identifier: GPL-3.0-only */
/* The chord tools of 29 Nov 2026 (Ben: "a feature that helps me write good Daft Punky / french touch chord sequences ... also
 * great if it could teach me how to write them"), on the real UI and sequencer (the ui_pages_test harness):
 *   SMOOTH   each chord the inversion and octave nearest the last (the least movement), kept in its register; played, PROG and
 *            recorded chords
 *   BORROW   F#5 held: each white key's chord from the parallel mode (major: i ii° bIII iv v bVI bVII; minor: I ii iii IV V)
 *   FOLLOW   voices 2 and 3 moved with voice 1's chord, CLASH CHORD NICE SCALE FREE against known chords, BASS ROOT 3RD 5TH
 *            7TH PEDAL and the three PEDAL rules, a bass line over a chord loop as played, nothing stuck across chord changes
 *   PROG     KEYS PROG: the white keys from C4 play the progression in order; the library in every root and scale; B-SIDE
 *   projects the settings kept, a project saved before loads with all of it off
 *   screens  KEY's pages, the big list's heading over every chooser that has groups
 * Exit status: the number of failed checks. Run: build/host/w18_test DIR (screens as DIR/w18-*.ppm).
 * Also, not run by tests/run_tests.sh: w18_test DIR md (the library as a Markdown table on stdout); w18_test DIR wav WAVDIR
 * (each progression as a WAV, and the four CLASH settings). */
#define UI_PAGES_HARNESS_ONLY 1
#define REAL_PROJECT 1
#define UKIT_FLASH_TEST 1
#include "ui_pages_test.c"
#include <sys/wait.h>
#include <sys/mman.h>
/* project.c's real flash code on a simulated NOR (as tests/bank_test.c, tests/w15_test.c) */
static uint8_t nor[0x100000];
static int32_t prog_left = -1;
static uint32_t nor_ops;
static uint8_t flash_ok = 1;
static uint16_t out_quiet = 0xFFFFu;
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int nor_cut(void) { if (prog_left == 0) return 1; if (prog_left > 0) prog_left--; nor_ops++; return 0; }
static int st_erase(uint32_t off) { if (nor_cut()) return -5; memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if (nor_cut())
        return -5;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
#include "../firmware/src/storage.c"
static void up_boot(void) {}
#define FL_JEDEC_OK(x) 1
#define FL_FAR(f) f
static uint32_t fl_jedec_ram(void) { return 0; }
static void fl_plain_window_init(void) {}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
#define FELUCCA_FLASH 1
#include "../firmware/src/project.c"
static void power_cycle(void)
{
    uint32_t i;
    memset(proj_sec_a, 0, sizeof proj_sec_a);
    memset(&proj_sec_c, 0, sizeof proj_sec_c);
    memset(&proj_sec_d, 0, sizeof proj_sec_d);
    st_flip = 0, st_gen[0] = st_gen[1] = 0xFFFFFFFFu;
    autosave_hash = 0, sec_dirty = song_dirty = 0, stop_save = was_running = 0;
    memset(&bank_s, 0, sizeof bank_s);
    uk_cur = -2;
    live_sec = -1, live_req = -1;
    song.playing = 0, transport_req = 0;
    host_tracks_init();
    for (i = 0; i < NPART; i++) {
        track_defaults(&trk[i]);
        trk_def_sound(&trk[i], i);
        trk[i].engine = trk[i].eng_req;
    }
    track_defaults(TDRUM);
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    kit_set(DRUM_DEFAULT_KIT);
    song.g[G_BPM] = 120;
    stl.len = PAT_LEN_DEF;
    persist_boot();
    autosave_resume();
}
static void blocks(uint32_t nb)                         /* audio blocks, a UI frame every 22 (as frame()) */
{
    static int32_t o[CTL * 2];
    static uint32_t b;
    uint32_t q;
    for (q = 0; q < nb; q++) {
        mix_block(o, CTL);
        if ((++b % 22u) == 0u) {
            ui_input(); ui_leds(); ui_draw(); fm1_ms += 16;
        }
    }
}
static void fresh(void)                                 /* a new project, voice 1 on HOME, stopped */
{
    uint32_t i;
    if (song.playing) { transport_req = 2; frames(4); }
    fm1_in.notes = 0;
    project_new();
    song.g[G_BPM] = 120;
    song.sel = 0;
    song.octave = 0;
    go_home();
    ui.force = 1;
    frames(6);
    for (i = 0; i < NPART; i++)
        vl_n[i] = 0, hp_last[i] = 0xFF;
}
static uint32_t pcs_of(const uint8_t *n, uint32_t k)
{
    uint32_t i, m = 0;
    for (i = 0; i < k; i++)
        m |= 1u << (n[i] % 12u);
    return m;
}
#define PCS3(a, b, c) (1u << (a) | 1u << (b) | 1u << (c))
#define PCS4(a, b, c, d) (PCS3(a, b, c) | 1u << (d))
static uint32_t sounding(const track_t *t, uint8_t *o)  /* the notes t sounds, gate open, low to high */
{
    uint32_t v, k = 0;
    for (v = 0; v < NVOICE; v++)
        if (t->v[v].active && t->v[v].gate)
            o[k++] = t->v[v].note;
    sort_notes(o, k);
    return k;
}
static uint32_t gated(const track_t *t)
{
    uint32_t v, k = 0;
    for (v = 0; v < NVOICE; v++)
        k += t->v[v].gate != 0;
    return k;
}
static void hold_key(uint32_t k) { fm1_in.notes |= 1u << k; frames(2); }
static void let_key(uint32_t k) { fm1_in.notes &= ~(1u << k); frames(2); }

/* ---- SMOOTH */
/* the least movement of any close inversion of c (k notes) at any octave, its notes in lo .. hi, from prev (pk notes) */
static int32_t best_move(const uint8_t *c, uint32_t k, const uint8_t *prev, uint32_t pk, int32_t lo, int32_t hi)
{
    int32_t best = 0x7FFFFFFF, o;
    uint32_t inv, j;
    uint8_t cand[4];
    for (inv = 0; inv < k; inv++)
        for (o = -4; o <= 4; o++) {
            int32_t cost = 0, ok = 1;
            for (j = 0; j < k; j++) {
                int32_t v = c[j] + 12 * o + (j < inv ? 12 : 0);
                ok &= v >= lo && v <= hi;
                cand[j] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
            }
            sort_notes(cand, k);
            for (j = 0; j < k && ok; j++) {
                int32_t d = (int32_t)cand[j] - prev[j < pk ? j : pk - 1u];
                cost += d < 0 ? -d : d;
            }
            if (ok && cost < best)
                best = cost;
        }
    return best;
}
static int32_t move_of(const uint8_t *c, uint32_t k, const uint8_t *prev, uint32_t pk)
{
    int32_t cost = 0;
    uint32_t j;
    for (j = 0; j < k; j++) {
        int32_t d = (int32_t)c[j] - prev[j < pk ? j : pk - 1u];
        cost += d < 0 ? -d : d;
    }
    return cost;
}
static void t_smooth(void)
{
    static const uint8_t WK[15] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24};
    uint8_t c[4], prev[4], ref[4];
    uint32_t i, k, pk = 0, rnd = 12345u, inwin = 1, least = 1, sz = 1, notmore = 1;
    int32_t moved_on = 0, moved_off = 0;
    fresh();
    trk[0].p[P_CHORD] = 2, trk[0].p[P_VLEAD] = 1, trk[0].p[P_SCALE] = 1, trk[0].p[P_ROOT] = 0;
    for (i = 0; i < 400u; i++) {                         /* white keys at random: each chord the nearest, in F#3 .. E5 */
        uint32_t n = kb_pitch(&trk[0], WK[((rnd = rnd * 1103515245u + 12345u) >> 16) % 15u], 0);
        if (n == KB_SILENT)
            continue;
        {   /* (the chord as built, before SMOOTH: its inversions at any octave are the candidates) */
            uint8_t vp[4], vn = vl_n[0];
            memcpy(vp, vl_prev[0], 4);
            trk[0].p[P_VLEAD] = 0;
            chord_play_notes(&trk[0], n, 0, ref);
            trk[0].p[P_VLEAD] = 1;
            memcpy(vl_prev[0], vp, 4), vl_n[0] = vn;
        }
        k = chord_play_notes(&trk[0], n, 0, c);
        sz &= k >= 3u && k <= 4u;
        if (pk) {
            int32_t b = best_move(ref, k, prev, pk, 53, 76);
            least &= move_of(c, k, prev, pk) == b;
            if (move_of(c, k, prev, pk) != b && least == 0 && i < 400u) {
                printf("  smooth: %u %u %u %u from %u %u %u %u: %d, could be %d\n", c[0], c[1], c[2], k > 3 ? c[3] : 0, prev[0],
                       prev[1], prev[2], pk > 3 ? prev[3] : 0, move_of(c, k, prev, pk), b);
                least = 2;
            }
        }
        inwin &= c[0] >= 53u && c[k - 1u] <= 76u;
        memcpy(prev, c, k), pk = k;
    }
    check(sz && inwin, "SMOOTH: 400 chords at random, every one in F#3 .. E5 (two octaves round the key's C4: no drift)");
    check(least == 1, "SMOOTH: each the inversion and octave nearest the last (the least semitones moved of any in its register)");
    for (k = 0; k < 2u; k++) {                           /* FLOAT 4 by hand twice, SMOOTH on and off: it moves less on */
        static const uint8_t L[8] = {60, 64, 69, 65, 60, 64, 69, 65};
        uint32_t pkk = 0, q;
        trk[0].p[P_VLEAD] = (int16_t)(k == 0u);
        vl_n[0] = 0;
        for (i = 0; i < 8u; i++) {
            q = chord_play_notes(&trk[0], L[i], 0, c);
            if (pkk)
                *(k ? &moved_off : &moved_on) += move_of(c, q, ref, pkk);
            memcpy(ref, c, q), pkk = q;
        }
    }
    check(moved_on * 2 < moved_off, "SMOOTH: I iii vi IV twice by hand moves under half the semitones it moves without it");
    /* PROG: SUNSET 10 on the keys twice, SMOOTH on: each chord nearest the last, in the register */
    fresh();
    trk[0].p[P_VLEAD] = 1;
    kx[0][KX_KEYS] = 1, kx[0][KX_PROG] = 24;            /* (SUNSET 10) */
    nav_go(CT_KEY, 0); frames(2);
    pk = 0, inwin = 1, least = 1;
    for (i = 0; i < 20u; i++) {
        uint32_t key = key_of_white(4u + i % 10u), n;
        hold_key(key);
        n = sounding(&trk[0], c);
        if (pk && n) {
            uint8_t rp[4], vp[4], vn = vl_n[0];
            uint32_t ped;
            memcpy(vp, vl_prev[0], 4);
            hp_chord(&trk[0], 0, i % 10u, 0, 0, rp, &ped);
            if (move_of(c, n, prev, pk) != best_move(rp, n, prev, pk, 53, 76))
                printf("  prog smooth %u: moved %d, could %d\n", i, move_of(c, n, prev, pk), best_move(rp, n, prev, pk, 53, 76));
            least &= move_of(c, n, prev, pk) == best_move(rp, n, prev, pk, 53, 76);
            memcpy(vl_prev[0], vp, 4), vl_n[0] = vn;
        }
        if (!(n >= 3u && c[0] >= 53u && c[n - 1u] <= 76u) && inwin)
            printf("  prog smooth %u: %u notes %u .. %u\n", i, n, c[0], n ? c[n - 1u] : 0);
        inwin &= n >= 3u && c[0] >= 53u && c[n - 1u] <= 76u;
        memcpy(prev, c, n), pk = n;
        let_key(key);
    }
    check(inwin && least, "SMOOTH with KEYS PROG: SUNSET 10 twice on the white keys from C4, each chord nearest, in F#3 .. E5");
    /* recorded: what is played is what the steps keep */
    fresh();
    trk[0].p[P_CHORD] = 2, trk[0].p[P_VLEAD] = 1;
    transport_req = 1; frames(2);
    song.rec = 1;
    {
        uint8_t pl[4][4], pn[4];
        uint32_t j, s, okk = 1, found;
        static const uint8_t KS[4] = {7, 16, 12, 14};   /* C4 A4 F4 G4: I vi IV V */
        for (j = 0; j < 4u; j++) {
            hold_key(KS[j]);
            pn[j] = (uint8_t)sounding(&trk[0], pl[j]);
            frames(20);
            let_key(KS[j]);
            frames(6);
        }
        song.rec = 0;
        transport_req = 2; frames(3);
        for (j = 0; j < 4u; j++) {
            for (found = 0, s = 0; s < trk_len(&trk[0]) && !found; s++) {
                uint8_t st[4];
                const step_t *p = &trk[0].step[s];
                if (p->time != ST_NOTE || p->n != pn[j])
                    continue;
                memcpy(st, p->note, p->n);
                sort_notes(st, p->n);
                found = !memcmp(st, pl[j], pn[j]);
            }
            okk &= found;
        }
        notmore = okk;
    }
    check(notmore, "SMOOTH, recorded: the steps keep each chord as it was voiced and heard");
}

/* ---- BORROW */
static void t_borrow(void)
{
    static const uint32_t MAJ_B[7] = {PCS3(0, 3, 7), PCS3(2, 5, 8), PCS3(3, 7, 10), PCS3(5, 8, 0), PCS3(7, 10, 2), PCS3(8, 0, 3),
                                      PCS3(10, 2, 5)};
    static const uint32_t MAJ_N[7] = {PCS3(0, 4, 7), PCS3(2, 5, 9), PCS3(4, 7, 11), PCS3(5, 9, 0), PCS3(7, 11, 2), PCS3(9, 0, 4),
                                      PCS3(11, 2, 5)};
    static const uint32_t MIN_B[7] = {PCS3(9, 1, 4), PCS3(11, 2, 6), PCS3(1, 4, 8), PCS3(2, 6, 9), PCS3(4, 8, 11), PCS3(6, 9, 1),
                                      PCS3(8, 11, 2)};
    uint8_t c[4];
    uint32_t j, ok1 = 1, ok2 = 1, ok3 = 1, k;
    fresh();
    trk[0].p[P_CHORD] = 1, trk[0].p[P_ROOT] = 0, trk[0].p[P_SCALE] = 1;
    for (j = 0; j < 7u; j++) {
        uint32_t n = kb_pitch(&trk[0], key_of_white(4u + j), 0);
        k = chord_play_notes(&trk[0], n, CM_BORROW, c);
        ok1 &= k == 3u && pcs_of(c, k) == MAJ_B[j];
        k = chord_play_notes(&trk[0], n, 0, c);
        ok3 &= k == 3u && pcs_of(c, k) == MAJ_N[j];
    }
    check(ok1, "BORROW in C major: i ii° bIII iv v bVI bVII (Cm Ddim Eb Fm Gm Ab Bb)");
    check(ok3, "BORROW let go: C Dm Em F G Am Bdim as before");
    trk[0].p[P_ROOT] = 9, trk[0].p[P_SCALE] = 2;
    for (j = 0; j < 7u; j++) {
        uint32_t n = kb_pitch(&trk[0], key_of_white(4u + j), 0);
        k = chord_play_notes(&trk[0], n, CM_BORROW, c);
        ok2 &= k == 3u && pcs_of(c, k) == MIN_B[j];
        if (pcs_of(c, k) != MIN_B[j])
            printf("  borrow minor %u: %u notes %03x (%u %u %u)\n", j, k, pcs_of(c, k), c[0], c[1], c[2]);
    }
    check(ok2, "BORROW in A minor: I ii iii IV V vi vii° (A Bm C#m D E F#m G#dim)");
    /* on the keys: KEY page, chord mode, F#5 held, C4: C minor; the strip draws it, lit; under the screensaver too */
    fresh();
    trk[0].p[P_CHORD] = 1, trk[0].p[P_SCALE] = 1;
    nav_go(CT_KEY, 0); frames(3);
    hold_key(KEY_BORROW);
    hold_key(7);
    k = sounding(&trk[0], c);
    check(k == 3u && pcs_of(c, k) == PCS3(0, 3, 7) && key_strip_on() && ((bk_drawn >> 10) & 1u),
          "BORROW on the keys: F#5 held (drawn BORROW in KEY's strip) and C4: C minor");
    ui.force = 1; frame(); ppm("w18-key-borrow");
    let_key(7);
    ui.idle_t0 = fm1_ms - SAVER_IDLE_MS - 1u; frames(3);
    hold_key(16);
    k = sounding(&trk[0], c);
    check(vis_shown() && k == 3u && pcs_of(c, k) == PCS3(8, 0, 3), "BORROW under the screensaver: still held, A4 plays Ab major");
    let_key(16); let_key(KEY_BORROW);
    fm1_in.buttons = 0; frames(2);
    /* KEYS PROG: FLOAT 4's Cmaj7 borrowed: Cm7 */
    fresh();
    kx[0][KX_KEYS] = 1, kx[0][KX_PROG] = 0;
    k = chord_play_notes(&trk[0], KB_PROG | 2u << 4 | 0u, CM_BORROW, c);
    check(k == 4u && pcs_of(c, k) == PCS4(0, 3, 7, 10), "BORROW with KEYS PROG: FLOAT 4's Imaj7 becomes i7 (Cm7)");
}

/* ---- FOLLOW */
static void v1_chord(const uint8_t *n, uint32_t k)    /* voice 1 sounds these */
{
    uint32_t i;
    trk_all_off(&trk[0]);
    for (i = 0; i < k; i++)
        trk_note_on(&trk[0], n[i], 100);
    hc.dirty = 1;
}
static int fol_is(uint32_t src, uint32_t clash, uint32_t want)
{
    uint32_t got;
    kx[1][KX_CLASH] = (int16_t)clash;
    got = fol_note(&trk[1], 1, src);
    if (got != want)
        printf("  follow: %u at %s gives %u, not %u (chord root %u)\n", src, N_CLASH[clash], got, want, hc.root);
    return got == want;
}
static void t_follow(void)
{
    static const uint8_t AM7[4] = {57, 60, 64, 67}, C[3] = {60, 64, 67}, EM[3] = {64, 67, 71}, AB[3] = {56, 60, 63},
                         F[3] = {53, 57, 60}, FM7[4] = {53, 57, 60, 64};
    uint32_t ok = 1, i;
    fresh();
    for (i = 0; i < NPART; i++)
        trk[i].p[P_ROOT] = 0, trk[i].p[P_SCALE] = 1;
    kx[1][KX_FOLLOW] = 1;
    v1_chord(AM7, 4);                                   /* vi7 over lines written over I */
    for (i = 0; i < 4u; i++)
        ok &= fol_is(60, i, 57) && fol_is(64, i, 60);
    check(ok && hc.root == 9u && hc.ref == 0u, "FOLLOW: over Am7 a line written over C moves down to A (C to A, E to C), every CLASH");
    ok = fol_is(62, 0, 60) && fol_is(62, 1, 59) && fol_is(62, 2, 59) && fol_is(62, 3, 59);
    check(ok, "CLASH over Am7: D (now B, the 9th): CHORD to C; NICE, SCALE, FREE keep the 9th");
    ok = fol_is(65, 0, 60) && fol_is(65, 1, 62) && fol_is(65, 2, 62) && fol_is(65, 3, 62);
    check(ok, "CLASH over Am7: F (now D, the 11th on a minor chord): NICE keeps it, CHORD to C");
    ok = fol_is(66, 0, 64) && fol_is(66, 1, 64) && fol_is(66, 2, 62) && fol_is(66, 3, 63);
    check(ok, "CLASH over Am7: F# (D#, outside the key): FREE keeps it, SCALE into the scale (D), NICE and CHORD to E");
    v1_chord(C, 3);
    ok = fol_is(65, 0, 64) && fol_is(65, 1, 64) && fol_is(65, 2, 65) && fol_is(65, 3, 65);
    check(ok, "CLASH over C: F, the 4th over a major 3rd, an avoid note: NICE and CHORD to E; SCALE and FREE keep it");
    ok = fol_is(62, 1, 62) && fol_is(69, 1, 69) && fol_is(62, 0, 60) && fol_is(69, 0, 67);
    check(ok, "CLASH over C: the 9th (D) and the 13th (A) are NICE; CHORD takes them to C and G");
    v1_chord(EM, 3);
    ok = fol_is(62, 1, 64) && fol_is(62, 0, 64) && fol_is(62, 2, 65) && fol_is(62, 3, 65);
    check(ok, "CLASH over Em: D moves to F, a b9 over the root: NICE and CHORD to E; SCALE and FREE keep the clash");
    v1_chord(AB, 3);                                    /* bVI, borrowed: the parallel minor's notes */
    ok = fol_is(60, 3, 56) && fol_is(64, 3, 60) && fol_is(67, 3, 63) && fol_is(62, 2, 58);
    check(ok, "FOLLOW over a borrowed bVI (Ab): C to Ab, E to C, G to Eb, D to Bb (C minor's notes, the parallel mode)");
    /* BASS */
    v1_chord(F, 3);
    kx[1][KX_BASS] = 0;
    ok = fol_is(48, 0, 53);
    kx[1][KX_BASS] = 1;
    ok &= fol_is(48, 0, 57);
    kx[1][KX_BASS] = 2;
    ok &= fol_is(48, 0, 48);
    kx[1][KX_BASS] = 3;
    ok &= fol_is(48, 0, 52);
    v1_chord(FM7, 4);
    ok &= fol_is(48, 0, 52) && fol_is(55, 0, 60);
    check(ok, "BASS over F: C3 (the root) plays F3 at ROOT, A3 at 3RD, C3 at 5TH, E3 at 7TH (the scale's, then Fmaj7's)");
    /* the PEDAL rules over voice 1's loop I vi IV V */
    {
        static const uint8_t ST[4][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {55, 59, 62}};
        uint32_t s;
        trk[0].p[P_SLEN] = 16;
        for (s = 0; s < 4u; s++) {
            step_t *p = &trk[0].step[s * 4u];
            memcpy(p->note, ST[s], 3), p->n = 3, p->time = ST_NOTE, p->vel = 100;
        }
        v1_chord(F, 3);
        hc_resolve();
        ok = hc.ped[0] == 0u && hc.ped[1] == 7u && hc.ped[2] == 4u && hc.ref == 0u;
        kx[1][KX_BASS] = 4;
        kx[1][KX_PEDAL] = 0;
        ok &= fol_is(48, 0, 48);
        kx[1][KX_PEDAL] = 1;
        ok &= fol_is(48, 0, 55);
        kx[1][KX_PEDAL] = 2;
        ok &= fol_is(48, 0, 52);
        check(ok, "PEDAL over I vi IV V: COMMON C (in three of four), 5TH G (the key's), 3RD E (of the first chord); the root plays it");
        kx[1][KX_BASS] = 0;
        /* written over the pattern's first chord: Am first, then a line on A follows as written over Am */
        memcpy(trk[0].step[0].note, AM7, 3);
        v1_chord(C, 3);
        hc_resolve();
        check(hc.ref == 9u && fol_is(57, 0, 60), "FOLLOW: the lines are written over voice 1's first chord (its pattern's: Am, A to C over C)");
        memset(trk[0].step, 0, sizeof trk[0].step);
        steps_clear(&trk[0]);
    }
    /* as played: voice 1's loop C Am F G (a bar each beat), voice 2's C3 on each beat, FOLLOW CHORD BASS ROOT: C3 A2 F3 G2 */
    {
        static const uint8_t ST[4][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {55, 59, 62}};
        static const uint8_t WANT[4] = {48, 45, 53, 43};
        uint8_t got[4] = {0, 0, 0, 0};
        uint32_t s, b, okp = 1;
        fresh();
        for (i = 0; i < NPART; i++)
            trk[i].p[P_ROOT] = 0, trk[i].p[P_SCALE] = 1, trk[i].p[P_SLEN] = 16, trk[i].p[P_SDIV] = 2;
        for (s = 0; s < 4u; s++) {
            step_t *p = &trk[0].step[s * 4u], *q = &trk[1].step[s * 4u];
            memcpy(p->note, ST[s], 3), p->n = 3, p->time = ST_NOTE, p->vel = 100;
            trk[0].step[s * 4u + 1u].time = trk[0].step[s * 4u + 2u].time = ST_TIE;
            q->note[0] = 48, q->n = 1, q->time = ST_NOTE, q->vel = 100;
        }
        kx[1][KX_FOLLOW] = 1, kx[1][KX_CLASH] = 0, kx[1][KX_BASS] = 0;
        transport_req = 1;
        for (b = 0; b < 4000u && (got[0] == 0 || got[1] == 0 || got[2] == 0 || got[3] == 0); b++) {
            blocks(1);
            if (song.playing && trk[1].mono_note && trk[1].seq_idx % 4u == 0u)
                got[trk[1].seq_idx / 4u % 4u] = trk[1].mono_note;
        }
        for (s = 0; s < 4u; s++)
            okp &= got[s] == WANT[s];
        if (!okp)
            printf("  as played: %u %u %u %u (playing %u idx %u)\n", got[0], got[1], got[2], got[3], song.playing, trk[1].seq_idx);
        check(okp, "FOLLOW as played: voice 1's C Am F G, voice 2's C3 each beat plays C3 A2 F3 G2 (CHORD, BASS ROOT)");
        transport_req = 2; frames(3);
    }
}

/* ---- nothing stuck: chords changing under held and sequenced follower notes, settings turned, voices switched */
static void t_stuck(void)
{
    static const uint8_t ST[4][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {56, 60, 63}};
    uint32_t s, it, rnd = 777u, bad = 0, ends = 0, mid = 0;
    fresh();
    for (s = 0; s < NPART; s++)
        trk[s].p[P_ROOT] = 0, trk[s].p[P_SCALE] = 1, trk[s].p[P_SLEN] = 16, trk[s].p[P_SDIV] = 2;
    for (s = 0; s < 4u; s++) {
        step_t *p = &trk[0].step[s * 4u];
        memcpy(p->note, ST[s], 3), p->n = 3, p->time = ST_NOTE, p->vel = 100;
        trk[0].step[s * 4u + 1u].time = ST_TIE;
        trk[2].step[s * 4u + 2u].note[0] = (uint8_t)(72 + s), trk[2].step[s * 4u + 2u].n = 1, trk[2].step[s * 4u + 2u].time = ST_NOTE;
        trk[2].step[s * 4u + 2u].vel = 100;
    }
    kx[1][KX_FOLLOW] = kx[2][KX_FOLLOW] = 1;
    trk[2].p[P_SGATE] = 127;
    transport_req = 1; frames(2);
    song.sel = 1;
    for (it = 0; it < 3000u; it++) {
        uint32_t r = (rnd = rnd * 1103515245u + 12345u) >> 8;
        switch (r % 16u) {
        case 0: case 1: case 2: case 3: case 4: case 5:
            fm1_in.notes ^= 1u << ((r >> 4) % 25u);
            break;
        case 6:
            kx[1][KX_CLASH] = (int16_t)((r >> 4) & 3u);
            kx[2][KX_CLASH] = (int16_t)((r >> 6) & 3u);
            break;
        case 7:
            kx[1][KX_BASS] = (int16_t)((r >> 4) % 5u);
            kx[1][KX_PEDAL] = (int16_t)((r >> 7) % 3u);
            break;
        case 8:
            kx[1][KX_FOLLOW] = (int16_t)((r >> 4) & 1u);
            break;
        case 9:
            trk[1].p[P_VOICE] = (int16_t)((r >> 4) % 4u);
            break;
        case 10:
            trk[2].p[P_AMODE] = (int16_t)((r >> 4) % 3u);
            break;
        case 11:
            trk[0].step[((r >> 4) % 4u) * 4u].note[0] = (uint8_t)(52 + (r >> 8) % 12u);
            break;
        case 12:
            song.sel = (r >> 4) % 3u;
            fm1_in.notes = 0;
            break;
        case 13:
            if (!fm1_in.notes) {                        /* nothing held: what voice 2 sounds is its own (no pattern) */
                frames(3);
                if (gated(&trk[1]) || fol[0].n) {
                    if (bad++ < 3)
                        printf("  stuck: voice 2 sounds %u notes (%u kept) with no key down\n", gated(&trk[1]), fol[0].n);
                }
                mid++;
            }
            break;
        default:
            break;
        }
        frames(1 + (r >> 12) % 4u);
    }
    fm1_in.notes = 0;
    frames(4);
    transport_req = 2; frames(30);
    for (s = 1; s < NPART; s++)
        ends += gated(&trk[s]) + fol[s - 1u].n;
    check(!bad && mid > 10u, "FOLLOW: 3000 random moves (keys, CLASH, BASS, FOLLOW, VOICE, the arp, voice 1's chords): never a "
                              "note left with no key down");
    check(!ends, "FOLLOW: at STOP with nothing held, voices 2 and 3 silent, nothing kept");
    /* one held note across four chord changes: it moves, then ends */
    fresh();
    for (s = 0; s < NPART; s++)
        trk[s].p[P_ROOT] = 0, trk[s].p[P_SCALE] = 1;
    kx[1][KX_FOLLOW] = 1;
    trk[1].p[P_VOICE] = V_POLY;
    song.sel = 1;
    {
        uint32_t ok = 1, j;
        uint8_t o[8];
        v1_chord(ST[0], 3);
        frames(2);
        hold_key(7);                                    /* C4 (TRN -12 on voice 2: C3) */
        for (j = 1; j < 4u; j++) {
            v1_chord(ST[j], 3);
            frames(2);
            ok &= sounding(&trk[1], o) == 1u;
        }
        ok &= o[0] == 44u || o[0] == 56u;               /* (Ab, the bVI's root, the nearer way) */
        let_key(7);
        frames(3);
        ok &= !gated(&trk[1]) && !fol[0].n;
        check(ok, "FOLLOW: a held note moves with each chord (one note at a time), and ends when let go");
    }
}

/* ---- KEYS PROG and the library */
static void t_prog(void)
{
    uint8_t c[4];
    uint32_t k, j, ok = 1, p, r, sc, rest = 1;
    fresh();
    kx[0][KX_KEYS] = 1, kx[0][KX_PROG] = 0;           /* FLOAT 4: Cmaj7 Em7 Am7 Fmaj7 */
    {
        static const uint32_t W[4] = {PCS4(0, 4, 7, 11), PCS4(4, 7, 11, 2), PCS4(9, 0, 4, 7), PCS4(5, 9, 0, 4)};
        for (j = 0; j < 4u; j++) {
            hold_key(key_of_white(4u + j));
            k = sounding(&trk[0], c);
            ok &= k == 4u && pcs_of(c, k) == W[j];
            let_key(key_of_white(4u + j));
        }
        for (j = 0; j < 15u; j++)
            if (j < 4u || j >= 8u) {                    /* (F3 to B3, and G4 on) */
                hold_key(key_of_white(j));
                rest &= !gated(&trk[0]);
                let_key(key_of_white(j));
            }
    }
    check(ok, "KEYS PROG: C4 D4 E4 F4 play FLOAT 4 in order (Cmaj7 Em7 Am7 Fmaj7)");
    check(rest, "KEYS PROG: the keys under C4 and past the last chord play nothing");
    kx[0][KX_PROG] = 24;                                /* SUNSET 10: ten chords, C4 to E5 */
    for (ok = 1, j = 0; j < 10u; j++) {
        hold_key(key_of_white(4u + j));
        ok &= gated(&trk[0]) >= 3u;
        let_key(key_of_white(4u + j));
    }
    check(ok, "KEYS PROG: a 10-chord progression on the ten white keys C4 to E5");
    /* the library in every root and scale: 3 or 4 notes, rising, each in its scale (the parallel mode's if borrowed), its root
     * the written degree; and in C major as written */
    ok = 1;
    for (p = 0; p < NHPROG; p++)
        for (r = 0; r < 12u; r++)
            for (sc = 0; sc < NSCALES; sc++) {
                uint8_t cc[HP_MAXN];
                uint32_t minor, ped, n, tp, off, m;
                trk[0].p[P_ROOT] = (int16_t)r, trk[0].p[P_SCALE] = (int16_t)sc;
                kx[0][KX_PROG] = (int16_t)p, kx[0][KX_BSIDE] = 0;
                n = hp_get(p, 0, cc, &minor, &ped);
                m = hp_scale(&trk[0], minor, &tp, &off);
                ok &= n >= 4u && n <= 10u;
                for (j = 0; j < n; j++) {
                    uint32_t mm = (cc[j] & HPB) ? hm_par(m) : m, q;
                    int32_t ch, d;
                    k = hp_chord(&trk[0], 0, j, 0, 0, c, &ped);
                    ok &= k >= 3u && k <= 4u;
                    for (q = 0; q < k; q++)
                        ok &= hm_in(mm, tp, c[q]) && (!q || c[q] > c[q - 1u]);
                    d = hm_deg(mm, tp, c[0], &ch);
                    ok &= !ch && (uint32_t)(d % 7) == (cc[j] & 7u);
                }
            }
    check(ok, "the library (27) in every ROOT and SCALE: each chord 3 or 4 notes in its scale (borrowed: the parallel mode), on its degree");
    {   /* as written: C major and A minor */
        static const uint32_t FL[4] = {PCS4(0, 4, 7, 11), PCS4(4, 7, 11, 2), PCS4(9, 0, 4, 7), PCS4(5, 9, 0, 4)};
        static const uint32_t SR[4] = {PCS4(9, 0, 7, 11), PCS4(5, 9, 0, 4), PCS4(0, 4, 7, 11), PCS3(7, 11, 2)};
        static const uint32_t SRC[4] = {PCS4(0, 3, 10, 2), PCS4(8, 0, 3, 7), PCS4(3, 7, 10, 2), PCS3(10, 2, 5)};
        uint32_t ok2 = 1, ped;
        trk[0].p[P_ROOT] = 0, trk[0].p[P_SCALE] = 1;
        for (j = 0; j < 4u; j++) {
            kx[0][KX_PROG] = 0;
            k = hp_chord(&trk[0], 0, j, 0, 0, c, &ped);
            ok2 &= pcs_of(c, k) == FL[j];
            kx[0][KX_PROG] = 13;                        /* SAD ROBOT in C major: on the relative minor, A */
            k = hp_chord(&trk[0], 0, j, 0, 0, c, &ped);
            ok2 &= pcs_of(c, k) == SR[j];
        }
        trk[0].p[P_SCALE] = 2;                          /* .. in C minor: on C */
        for (j = 0; j < 4u; j++) {
            k = hp_chord(&trk[0], 0, j, 0, 0, c, &ped);
            ok2 &= pcs_of(c, k) == SRC[j];
        }
        check(ok2, "the library as written: FLOAT 4 in C (Cmaj7 Em7 Am7 Fmaj7); SAD ROBOT on A in C major, on C in C minor");
    }
}
static void t_bside(void)
{
    uint8_t c[HP_MAXN], o[4];
    uint32_t minor, ped, n, j, ok = 1, p, b, k, dims = 0;
    n = hp_get(0, HBS_REL, c, &minor, &ped);
    ok &= n == 4u && (c[0] & 7u) == 5u && (c[1] & 7u) == 0u && (c[2] & 7u) == 3u && (c[3] & 7u) == 1u;
    n = hp_get(0, HBS_BOR, c, &minor, &ped);
    ok &= !(c[0] & HPB) && (c[1] & HPB) && (c[2] & HPB) && (c[3] & HPB);
    n = hp_get(0, HBS_PIV, c, &minor, &ped);
    ok &= (c[0] & 7u) == 3u && (c[1] & 7u) == 5u && (c[2] & 7u) == 1u && (c[3] & 7u) == 6u && (c[3] & HPB);
    n = hp_get(0, HBS_CIR, c, &minor, &ped);
    ok &= n == 4u && (c[0] & 7u) == 2u && (c[1] & 7u) == 5u && (c[2] & 7u) == 1u && (c[3] & 7u) == 4u;
    n = hp_get(0, HBS_PED, c, &minor, &ped);
    ok &= ped && (c[0] & 7u) == 0u;
    check(ok, "B-SIDE of FLOAT 4 (I iii vi IV): RELATV vi I IV ii, BORROW I bIII bVI iv, PIVOT IV vi ii bVII, CIRCLE iii vi ii V7, PEDAL");
    fresh();
    trk[0].p[P_ROOT] = 0, trk[0].p[P_SCALE] = 1;
    kx[0][KX_KEYS] = 1, kx[0][KX_PROG] = 0, kx[0][KX_BSIDE] = HBS_PED;
    k = chord_play_notes(&trk[0], KB_PROG | 2u << 4 | 1u, 0, o);
    check(k == 4u && o[0] % 12u == 4u && o[0] < o[1] && pcs_of(o + 1, 3) == PCS3(4, 7, 2),
          "B-SIDE PEDAL: FLOAT 4's chords over E (the note they share most), the chord's 5th making room");
    for (ok = 1, p = 0; p < NHPROG; p++)               /* every suggestion of every progression: plays, cycles, no bare dim triad */
        for (b = 1; b < HBS_N; b++) {
            n = hp_get(p, b, c, &minor, &ped);
            ok &= n >= 4u && n <= 10u;
            kx[0][KX_PROG] = (int16_t)p, kx[0][KX_BSIDE] = (int16_t)b;
            for (j = 0; j < n; j++) {
                uint32_t pcs, r;
                k = hp_chord(&trk[0], 0, j, 0, 0, o, &ped);
                ok &= k >= 3u;
                pcs = pcs_of(o, k);
                r = hm_root(pcs, o[0]);
                if (k == 3u && hm_quality(hm_rot(pcs, r)) == HQ_DIM && dims++ < 8)
                    printf("  dim: %s B-SIDE %s chord %u\n", N_PROG[p], N_BSIDE[b], j);
            }
            if (b == HBS_BOR) {                         /* (BORROW changes something) */
                uint8_t a[HP_MAXN];
                uint32_t mi2, pe2;
                hp_get(p, 0, a, &mi2, &pe2);
                if (!memcmp(a, c, n))
                    printf("  BORROW leaves %s as it is\n", N_PROG[p]);
                ok &= memcmp(a, c, n) != 0;
            }
        }
    check(ok && !dims, "B-SIDE: five suggestions for each of the 27, 4 to 10 chords, none a bare diminished triad, BORROW always "
                       "changes some");
    kx[0][KX_BSIDE] = 0;
}

/* ---- projects */
static void t_projects(void)
{
    static project_t p;
    uint32_t i, ok = 1;
    fresh();
    for (i = 0; i < NPART; i++)
        kx[i][KX_KEYS] = 1, kx[i][KX_PROG] = (int16_t)(5 + i), kx[i][KX_BSIDE] = (int16_t)(1 + i), kx[i][KX_FOLLOW] = 1,
        kx[i][KX_CLASH] = (int16_t)i, kx[i][KX_BASS] = (int16_t)(2 + i), kx[i][KX_PEDAL] = (int16_t)(i % 3u);
    proj_capture(&p);
    memset(kx, 0, sizeof kx);
    proj_apply(&p.c, 1);
    for (i = 0; i < NPART; i++)
        ok &= kx[i][KX_KEYS] == 1 && kx[i][KX_PROG] == (int16_t)(5 + i) && kx[i][KX_BSIDE] == (int16_t)(1 + i) &&
              kx[i][KX_FOLLOW] == 1 && kx[i][KX_CLASH] == (int16_t)i && kx[i][KX_BASS] == (int16_t)(2 + i) &&
              kx[i][KX_PEDAL] == (int16_t)(i % 3u);
    check(ok, "projects: every voice's KEYS, PROG, B-SIDE, FOLLOW, CLASH, BASS, PEDAL saved and loaded");
    memset(kx, 0, sizeof kx);
    proj_apply(&p.c, 0);
    check(kx[2][KX_BASS] == 4 && kx[1][KX_PROG] == 6, "projects: a pattern (A-D) switched to brings its own");
    for (i = 0; i < NPART; i++)
        kx[i][KX_KEYS] = kx[i][KX_FOLLOW] = 1;
    {
        static project_t blob;
        proj_core_t *q = (proj_core_t *)(void *)proj_tmp.raw;
        FILE *f = fopen("tests/w15_ref/v102.fun8", "rb");
        size_t n = f ? fread(&blob, 1, sizeof blob, f) : 0;
        if (f)
            fclose(f);
        ok = n == sizeof blob;
        memcpy(proj_tmp.raw, &blob, sizeof blob);
        ok = ok && proj_import(q, proj_tmp.raw, (int)sizeof blob, PROJ_V7_TMP);
        if (ok) {
            proj_kit_take(proj_tmp.raw, (int)sizeof blob, q);
            project_apply(q);
        }
        for (i = 0; i < NPART * KX_N; i++)
            ok &= !kx[i / KX_N][i % KX_N];
        check(ok, "projects: one saved by 1.0.2 loads with KEYS OPEN, FOLLOW OFF, everything of the chord tools off");
    }
    fresh();
    for (i = 0; i < NPART; i++)
        kx[i][KX_FOLLOW] = 1;
    project_new(); frames(3);
    for (ok = 1, i = 0; i < NPART * KX_N; i++)
        ok &= !kx[i / KX_N][i % KX_N];
    check(ok, "a NEW project: the chord tools off");
}

/* ---- the screens and the knobs */
static int lst_cat_is(uint32_t kind, const char *want)
{
    lst_s L;
    char b[24];
    lst_open(&L, kind);
    if (!lst_cat(&L, L.cur, b))
        b[0] = 0;
    if (!str_eq(b, want))
        printf("  heading: \"%s\", not \"%s\"\n", b, want);
    return str_eq(b, want);
}
static void t_ui(void)
{
    uint32_t j, ok = 1, seen;
    uint8_t c[8];
    fresh();
    nav_go(CT_KEY, 0); frames(2);
    for (seen = 0, j = 0; j < 6u; j++) {
        seen |= str_eq(cur_page()->title, "PROG") ? 1u : str_eq(cur_page()->title, "FOLLOW") ? 2u : 0u;
        tap(B_SCL); frames(1);
    }
    check(seen == 1u, "KEY on voice 1: SEL walks KEY, KEY 2, PROG (no FOLLOW: voice 1 is the chords)");
    track_select(1); frames(2);
    nav_go(CT_KEY, 0); frames(2);
    for (seen = 0, j = 0; j < 6u; j++) {
        seen |= str_eq(cur_page()->title, "PROG") ? 1u : str_eq(cur_page()->title, "FOLLOW") ? 2u : 0u;
        tap(B_SCL); frames(1);
    }
    check(seen == 3u, "KEY on voice 2: SEL walks KEY, KEY 2, PROG, FOLLOW");
    track_select(0); frames(2);
    nav_go(CT_KEY, 0); frames(2);
    while (!str_eq(cur_page()->title, "PROG")) { tap(B_SCL); frames(1); }
    ui.force = 1; frame(); ppm("w18-prog-open");
    encs[panel.enc[EN_K1]] = 1; frames(2);
    encs[panel.enc[EN_K2]] = 13; frames(2);
    ok = kx[0][KX_KEYS] == 1 && kx[0][KX_PROG] == 13 && lst_on() && lst_cat_is(LK_GLO, "MELANCHOLY") && lst_is(LK_GLO, "SAD ROBOT");
    check(ok, "PROG page: KNOB 1 KEYS PROG, KNOB 2 the progression, the big list with its group at the top (MELANCHOLY)");
    ui.force = 1; frame(); ppm("w18-list-prog");
    frames(120);
    hold_key(key_of_white(5));
    ok = gated(&trk[0]) == 4u;
    ui.force = 1; frame(); ppm("w18-prog-sad-robot");
    let_key(key_of_white(5));
    kx[0][KX_PROG] = 24;
    hold_key(key_of_white(9));
    ui.force = 1; frame(); ppm("w18-prog-sunset10");
    let_key(key_of_white(9));
    encs[panel.enc[EN_K3]] = 2; frames(2);
    ok &= kx[0][KX_BSIDE] == 2 && lst_on();
    frames(120);
    kx[0][KX_PROG] = 0;
    hold_key(key_of_white(6));
    ui.force = 1; frame(); ppm("w18-prog-bside");
    let_key(key_of_white(6));
    check(ok, "PROG page: the keys play it, KNOB 3 B-SIDE turns (its list), the screens drawn");
    kx[0][KX_BSIDE] = 0, kx[0][KX_KEYS] = 0;
    /* KEY: the chord sounding, its numeral and name */
    trk[0].p[P_CHORD] = 3, trk[0].p[P_SCALE] = 1;
    nav_go(CT_KEY, 0); frames(2);
    hold_key(key_of_white(9));                          /* A4, 9TH: Am9 */
    {
        char num[8], nm[10];
        chord_look(0);
        chord_words(&trk[0], ch_pcs[0], ch_lo[0], num, nm);
        if (!str_eq(num, "vi") || !str_eq(nm, "Am9"))
            printf("  key: %s %s (pcs %03x lo %u)\n", num, nm, ch_pcs[0], ch_lo[0]);
        check(str_eq(num, "vi") && str_eq(nm, "Am9"), "KEY: the chord sounding named, vi  Am9 (A4 in chord mode 9TH)");
    }
    ui.force = 1; frame(); ppm("w18-key-chord");
    let_key(key_of_white(9));
    tap(B_SCL); frames(2);
    trk[0].p[P_VLEAD] = 1;
    hold_key(key_of_white(7));
    ui.force = 1; frame(); ppm("w18-key2-smooth");
    let_key(key_of_white(7));
    trk[0].p[P_VLEAD] = 0;
    trk[0].p[P_CHORD] = 0;
    {   /* the names of a few chords (lower case where it means something) */
        char num[8], nm[10];
        uint32_t ok2 = 1;
        static const struct { uint32_t pcs, lo; const char *num, *nm; } N[] = {
            {PCS4(0, 4, 7, 11), 60, "I", "Cmaj7"}, {PCS3(8, 0, 3), 56, "bVI", "Ab"}, {PCS4(5, 8, 0, 3), 53, "iv", "Fm7"},
            {PCS4(11, 2, 5, 9), 59, "vii\xf8", "Bm7b5"}, {PCS3(7, 0, 2), 55, "V", "Gsus4"}, {PCS4(10, 2, 5, 0), 58, "bVII", "Bbadd9"},
            {PCS4(2, 5, 0, 4), 50, "ii", "Dm9"}, {PCS3(11, 2, 5), 59, "vii\xb0", "Bdim"}};
        for (j = 0; j < NELEM(N); j++) {
            chord_words(&trk[0], N[j].pcs, N[j].lo, num, nm);
            if (!str_eq(num, N[j].num) || !str_eq(nm, N[j].nm))
                printf("  name: %s %s, not %s %s\n", num, nm, N[j].num, N[j].nm), ok2 = 0;
        }
        check(ok2, "names: I Cmaj7, bVI Ab, iv Fm7, viiø Bm7b5, V Gsus4, bVII Bbadd9, ii Dm9, vii° Bdim");
    }
    /* FOLLOW page on voice 2, voice 1 sounding Am7 */
    track_select(1); frames(2);
    kx[1][KX_FOLLOW] = 1, kx[1][KX_CLASH] = 1, kx[1][KX_BASS] = 1;
    nav_go(CT_KEY, 0); frames(2);
    while (!str_eq(cur_page()->title, "FOLLOW")) { tap(B_SCL); frames(1); }
    {
        static const uint8_t AM7[4] = {57, 60, 64, 67};
        v1_chord(AM7, 4);
        frames(3);
        ui.force = 1; frame(); ppm("w18-follow");
        check(hc.valid && hc.root == 9u, "FOLLOW page: voice 1's chord (Am7) shown");
        trk_all_off(&trk[0]);
    }
    kx[1][KX_FOLLOW] = 0;
    ui.force = 1; frame(); ppm("w18-follow-off");
    encs[panel.enc[EN_K1]] = 1; frames(2);
    check(kx[1][KX_FOLLOW] == 1, "FOLLOW page: KNOB 1 FOLLOW ON");
    encs[panel.enc[EN_K2]] = -5; frames(2);
    encs[panel.enc[EN_K3]] = 9; frames(2);
    encs[panel.enc[EN_K4]] = 1; frames(2);
    check(kx[1][KX_CLASH] == 0 && kx[1][KX_BASS] == 4 && kx[1][KX_PEDAL] == 1, "FOLLOW page: KNOB 2 CLASH, 3 BASS, 4 PEDAL");
    track_select(0); frames(2);
    /* the big list's heading over every chooser with groups */
    ok = 1;
    go_home(); frames(2);
    chain_goto(FAM_OSC, "OSC"); frames(2);
    encs[panel.enc[EN_SELECT]] = 1; frames(2);
    ok &= lst_cat_is(LK_SEL, N_ENGNAME[VTYPES[vtype_of(TSEL)].eng]);
    ui.force = 1; frame(); ppm("w18-list-type");
    frames(120);
    chain_goto(FAM_FX, "FX 1"); frames(2);
    encs[panel.enc[EN_SELECT]] = 2; frames(2);
    ok &= lst_cat_is(LK_SEL, TSEL->p[P_X1TYPE] == XT_PHASER || TSEL->p[P_X1TYPE] == XT_CHORUS ? "MOD" : "?");
    ui.force = 1; frame(); ppm("w18-list-fxtype");
    frames(120);
    go_home(); frames(2);
    encs[panel.enc[EN_PRESET]] = 1; frames(2);
    {
        lst_s L;
        uint32_t kk, e;
        lst_open(&L, LK_PRESET);
        e = preset_at(L.cur, &kk);
        ok &= lst_cat_is(LK_PRESET, e == NENGINES ? "MY SOUNDS" : N_ENGNAME[e]);
    }
    ui.force = 1; frame(); ppm("w18-list-preset");
    check(ok, "big lists: the chosen one's group at the top (a Type's engine, an FX slot type's family, a sound's engine)");
    frames(120);
    (void)c;
}

/* ---- for Ben: the library as a table, and each progression heard */
static void lib_md(void)
{
    uint32_t p, j, k, ped, minor, n;
    uint8_t c[HP_MAXN], o[4];
    char num[8], nm[10];
    printf("| # | Group | Name | Home | Chords | Numerals |\n| --- | --- | --- | --- | --- | --- |\n");
    for (p = 0; p < NHPROG; p++) {
        n = hp_get(p, 0, c, &minor, &ped);
        trk[0].p[P_ROOT] = minor ? 9 : 0, trk[0].p[P_SCALE] = minor ? 2 : 1;
        kx[0][KX_PROG] = (int16_t)p, kx[0][KX_BSIDE] = 0;
        printf("| %u | %s | %s | %s | ", p + 1, HG_NAME[HPROG[p].grp], N_PROG[p], minor ? "A minor" : "C major");
        for (j = 0; j < n; j++) {
            k = hp_chord(&trk[0], 0, j, 0, 0, o, &ped);
            chord_words(&trk[0], pcs_of(o, k), 0x80u | o[0] % 12u, num, nm);
            printf("%s%s", j ? " - " : "", nm);
        }
        printf(" | ");
        for (j = 0; j < n; j++) {
            k = hp_chord(&trk[0], 0, j, 0, 0, o, &ped);
            chord_words(&trk[0], pcs_of(o, k), 0x80u | o[0] % 12u, num, nm);
            printf("%s%s", j ? " " : "", num);
        }
        printf(" |\n");
    }
}
/* progression p, two loops at 110 BPM, a bar a chord: voice 1 JUNO chords (SMOOTH), voice 2 a bass written on the first chord's
 * root following it (CHORD, BASS ROOT); lead (voice 3, FOLLOW, CLASH clash) when clash < 4 */
static void render(uint32_t p, int32_t clash, const char *path)
{
    static int32_t o[CTL * 2];
    static const int8_t BASS[8] = {0, 0, 12, 0, 7, 0, 12, 0};
    static const uint8_t LEAD[16] = {76, 74, 72, 71, 69, 71, 72, 74, 67, 69, 71, 72, 74, 76, 77, 76};
    uint8_t cc[HP_MAXN], c[4];
    uint32_t minor, ped, n, j, k, s, frames_n, b, nb, rr, lo;
    FILE *w;
    fresh();
    n = hp_get(p, 0, cc, &minor, &ped);
    for (j = 0; j < NPART; j++)
        trk[j].p[P_ROOT] = minor ? 9 : 0, trk[j].p[P_SCALE] = minor ? 2 : 1;
    song.g[G_BPM] = 110;
    trk[0].p[P_VLEAD] = 1;
    kx[0][KX_KEYS] = 1, kx[0][KX_PROG] = (int16_t)p;
    trk[0].p[P_SDIV] = 0, trk[0].p[P_SLEN] = (int16_t)(4u * n), trk[0].p[P_SGATE] = 120;   /* (a step a beat, a bar a chord) */
    steps_clear(&trk[0]);
    vl_n[0] = 0;
    for (j = 0; j < n; j++) {
        step_t *st = &trk[0].step[4u * j];
        k = chord_play_notes(&trk[0], KB_PROG | 2u << 4 | j, 0, c);
        memcpy(st->note, c, k), st->n = (uint8_t)k, st->time = ST_NOTE, st->vel = 100;
        trk[0].step[4u * j + 1u].time = trk[0].step[4u * j + 2u].time = trk[0].step[4u * j + 3u].time = ST_TIE;
    }
    {   /* (the root FOLLOW takes the first chord to have: the same reading of its notes) */
        uint8_t c0[4];
        k = hp_chord(&trk[0], 0, 0, 0, 0, c0, &ped);
        rr = hm_root(pcs_of(c0, k), c0[0]);
    }
    steps_clear(&trk[1]);
    trk[1].p[P_SDIV] = 1, trk[1].p[P_SLEN] = 8, trk[1].p[P_SGATE] = 70;
    for (s = 0; s < 8u; s++) {
        step_t *st = &trk[1].step[s];
        st->note[0] = (uint8_t)(36 + (int32_t)rr + BASS[s]), st->n = 1, st->time = ST_NOTE, st->vel = 100;
    }
    kx[1][KX_FOLLOW] = 1, kx[1][KX_CLASH] = 0, kx[1][KX_BASS] = 0;
    steps_clear(&trk[2]);
    if (clash >= 0) {
        trk[2].p[P_SDIV] = 1, trk[2].p[P_SLEN] = 16, trk[2].p[P_SGATE] = 90;
        for (s = 0; s < 16u; s++) {
            step_t *st = &trk[2].step[s];
            st->note[0] = (uint8_t)(LEAD[s] + (minor ? -3 : 0)), st->n = 1, st->time = ST_NOTE, st->vel = 100;
        }
        kx[2][KX_FOLLOW] = 1, kx[2][KX_CLASH] = (int16_t)clash;
    }
    frames(4);
    w = fopen(path, "wb");
    if (!w)
        return;
    nb = 2u * 4u * n * (uint32_t)(BEAT_U / 110u / CTL) + 200u;
    frames_n = nb * CTL;
    wav_hdr(w, frames_n);
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        uint32_t i;
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            wav_put(w, o[2 * i], o[2 * i + 1]);
        if (b % 22u == 21u) {
            ui_input(); ui_leds(); fm1_ms += 16;
        }
        if (b + 200u == nb)
            transport_req = 2;                          /* (the tail: the release rings out) */
    }
    fclose(w);
}
static void wavs(const char *dir)
{
    char path[512], nm[24];
    uint32_t p, i;
    for (p = 0; p < NHPROG; p++) {
        str_cpy(nm, N_PROG[p], sizeof nm);
        for (i = 0; nm[i]; i++)
            nm[i] = nm[i] == ' ' ? '-' : nm[i];
        snprintf(path, sizeof path, "%s/%02u-%s.wav", dir, p + 1, nm);
        render(p, -1, path);
        printf("wrote %s\n", path);
    }
    for (i = 0; i < 4u; i++) {
        snprintf(path, sizeof path, "%s/tension-%u.wav", dir, i);
        render(0, (int32_t)i, path);
        printf("wrote %s (%s)\n", path, N_CLASH[i]);
    }
}

#ifndef W18_NO_MAIN                                     /* (tests/w20_test.c: these helpers, its own main) */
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
    if (argc > 2 && !strcmp(argv[2], "md")) {
        lib_md();
        return 0;
    }
    if (argc > 3 && !strcmp(argv[2], "wav")) {
        wavs(argv[3]);
        return 0;
    }
    t_smooth();
    t_borrow();
    t_follow();
    t_prog();
    t_bside();
    t_stuck();
    t_projects();
    t_ui();
    printf("w18: %s (%d failed)\n", fails ? "FAILED" : "PASS", fails);
    return fails;
}
#endif
