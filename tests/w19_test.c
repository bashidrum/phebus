/* SPDX-License-Identifier: GPL-3.0-only */
/* HOME's knobs (Ben, 29 Nov 2026, 19:26: "The cut off tends to work, the decay doesn't, the stutter turns the perform lane on and
 * off ... Would be better if there were a "5th voice" for the fx play on the home screen that you turned algo all the way to the
 * right to get to"; by picker, 19:35), on the real UI, sequencer and audio (the ui_pages_test harness):
 *   positions  ALGORITHM on HOME: 1, 2, 3, DR, then FX (right of DR, the last); elsewhere it stops at DR
 *   voices     on 1, 2, 3 and DR: KNOB 1 CUTOFF, KNOB 2 DECAY, KNOB 3 SLICER (fully left off; right: on, depth 0 to 100 %),
 *              KNOB 4 SPICE; LEVEL not on HOME
 *   decay      heard: each synth voice's note and each drum sound (both kit machines, all 16) shorter and longer as DECAY turns
 *   FX         KNOB 1 LANE (the FX sequence on / off), KNOB 2 FILTER (centre clean, left low-pass, right high-pass: heard),
 *              KNOB 3 SPACE (the delay and reverb throws: heard), KNOB 4 FOLLOW (voices 2 and 3 together); a tap of FX there opens
 *              the FX step sequencer
 *   colours    the voices' dials in their colours (1 purple, 2 blue, 3 coral, DR teal), FX's white and grey, no red; the strip
 *   projects   every value kept and loaded as the project keeps a voice's and the global ones; a project from 1.0.2: no FILTER,
 *              no SPACE; NEW clears them
 *   spice      SPICE's added notes on voices 2 and 3 land on the chord's tones while FOLLOW is on (spice.c spice_chord_pcs)
 * Exit status: the number of failed checks. Run: build/host/w19_test DIR (screens as DIR/w19-*.ppm). */
#define UI_PAGES_HARNESS_ONLY 1
#define REAL_PROJECT 1
#define UKIT_FLASH_TEST 1
#include "ui_pages_test.c"
#include <sys/wait.h>
#include <unistd.h>
/* project.c's real flash code on a simulated NOR (as tests/bank_test.c, tests/w18_test.c) */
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
static void fresh(void)                                 /* a new project, voice 1 on HOME, stopped */
{
    if (song.playing) { transport_req = 2; frames(4); }
    fm1_in.notes = 0;
    project_new();
    song.g[G_BPM] = 120;
    song.sel = 0;
    song.octave = 0;
    home_fx = 0;
    go_home();
    ui.force = 1;
    frames(6);
}
/* a knob turned s detents, slowly (no acceleration: 100 ms between turns) */
static void turn(uint32_t role, int32_t s) { encs[panel.enc[role]] = s; frame(); frames(6); }
static void turn_n(uint32_t role, int32_t s, uint32_t n) { while (n--) turn(role, s); }
static int on_home_page(void) { return cur_page()->scope == SC_TRK; }
static const char *dial_lab(uint32_t k) { static char v[12]; const char *l; int32_t r; home_dial(k, &l, v, &r); return l; }
static const char *dial_val(uint32_t k) { static char v[12]; const char *l; int32_t r; home_dial(k, &l, v, &r); return v; }

/* ---- audio: how long a sound lasts (to -20 dB of its peak), in a child process so nothing of it is left for the next */
#define WIN_BLK 4500u                                   /* 3 s of blocks */
static int32_t ab[CTL * 2];
static double blk_rms(void)
{
    double s = 0;
    uint32_t i;
    mix_block(ab, CTL);
    for (i = 0; i < CTL * 2u; i++)
        s += (double)ab[i] * ab[i];
    return s / (CTL * 2);
}
static uint32_t length_ms(void (*hit)(uint32_t), uint32_t arg)
{
    int fd[2];
    uint32_t r = 0;
    if (pipe(fd))
        return 0;
    fflush(stdout);
    if (!fork()) {
        uint32_t q, last = 0;
        double pk = 0, x;
        hit(arg);
        for (q = 0; q < WIN_BLK; q++) {
            x = blk_rms();
            if (x > pk)
                pk = x;
            if (x > pk * 0.01)                          /* (power: -20 dB) */
                last = q + 1u;
        }
        r = last * CTL * 1000u / FS;
        if (write(fd[1], &r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);
        _exit(0);
    }
    if (read(fd[0], &r, sizeof r) != (ssize_t)sizeof r)
        r = 0;
    wait(0);
    close(fd[0]);
    close(fd[1]);
    return r;
}
static uint32_t win_ms(void) { return WIN_BLK * CTL * 1000u / FS; }
static int32_t dec_goal;                                /* (hit_*: HOME's DECAY turned here first, through the UI) */
static void dec_to(int32_t pos)                         /* HOME's DECAY on the selected voice moved to pos (HOME_SUS: the top) */
{
    uint32_t g = 300;
    while (g-- && (song.sel == TRK_DRUM ? 0 : home_dec_pos(TSEL) != pos))
        turn(EN_K2, home_dec_pos(TSEL) < pos ? 1 : -1);
}
static void hit_note(uint32_t ti)                       /* voice ti: DECAY at dec_goal, a note held */
{
    song.sel = (uint8_t)ti;
    go_home();
    frames(2);
    dec_to(dec_goal);
    frames(30);
    trk_note_on(&trk[ti], ti == 1u ? 48u : 60u, 100);
}
static void hit_drum(uint32_t l)                        /* drum sound l: DECAY all the way (dec_goal < 0: left, > 0: right) */
{
    song.sel = TRK_DRUM;
    drum_lane = (uint8_t)l;
    go_home();
    frames(2);
    turn_n(EN_K2, dec_goal < 0 ? -40 : 40, 6);
    frames(30);
    drum_on(LANE_NOTE[l], 110);
}

static void hit_drum_env(uint32_t l)                    /* drum sound l: hold ENV, PRESETS (envelope LENGTH) all the way */
{
    song.sel = TRK_DRUM;
    drum_lane = (uint8_t)l;
    go_home();
    frames(2);
    press(B_ENV); frames(HOLD_MS / 16u + 4u);
    turn_n(EN_PRESET, dec_goal < 0 ? -40 : 40, 6);
    release(B_ENV); frames(4);
    frames(30);
    drum_on(LANE_NOTE[l], 110);
}

/* ---- the positions */
static void t_positions(void)
{
    uint32_t i, ok = 1;
    fresh();
    for (i = 0; i < 3u; i++) {
        ok &= song.sel == i && !home_fx;
        turn(EN_ALGO, 1);
    }
    ok &= song.sel == TRK_DRUM && !home_fx;
    turn(EN_ALGO, 1);
    check(ok && song.sel == TRK_DRUM && home_fx && on_home_page(), "positions: ALGORITHM on HOME: 1, 2, 3, DR, then FX");
    turn(EN_ALGO, 1);
    check(home_fx && song.sel == TRK_DRUM, "positions: FX is the last (fully right): further right stays there");
    ui.force = 1; frame(); ppm("w19-home-fx");
    turn(EN_ALGO, -1);
    check(!home_fx && song.sel == TRK_DRUM, "positions: left from FX: DR again");
    turn(EN_ALGO, 1);
    tap(B_EDIT); frames(3);
    turn(EN_ALGO, 1);
    check(!on_home_page() && song.sel == TRK_DRUM, "positions: off HOME, ALGORITHM stops at DR (FX is HOME's)");
    turn(EN_ALGO, -1);
    go_home(); frames(3);
    check(!home_fx && song.sel == 2u, "positions: another voice picked anywhere: HOME is on that voice, not FX");
}

/* ---- the voices' knobs */
static void t_voices(void)
{
    uint32_t v, ok;
    static const char *const LAB[4] = {"CUTOFF", "DECAY", "SLICER", "SPICE"};
    for (v = 0; v < NTRK; v++) {
        track_t *t = &trk[v];
        int16_t c0, l0, lv;
        uint32_t k;
        char what[120];
        fresh();
        song.sel = (uint8_t)v;
        go_home(); frames(3);
        for (ok = 1, k = 0; k < 4u; k++)
            ok &= str_eq(dial_lab(k), LAB[k]);
        snprintf(what, sizeof what, "voice %s: HOME's knobs read CUTOFF, DECAY, SLICER, SPICE", v == TRK_DRUM ? "DR" : v == 0 ? "1" : v == 1 ? "2" : "3");
        check(ok, what);
        /* KNOB 1 CUTOFF */
        c0 = v == TRK_DRUM ? t->p[P_TFLT] : t->p[P_FCUT];
        turn(EN_K1, -3);
        snprintf(what, sizeof what, "voice %u: KNOB 1 CUTOFF down (%s)", v + 1u, v == TRK_DRUM ? "the drums' FILTER" : "the voice filter");
        check(v == TRK_DRUM ? t->p[P_TFLT] < c0 : t->p[P_FCUT] < c0, what);
        /* KNOB 3 SLICER: off, then on at 0 %, then up to 100 %, then off again */
        t->p[P_SLCR] = SL_OFF;
        t->p[P_SLDEPTH] = 90;
        frames(2);
        ok = str_eq(dial_val(2), "OFF");
        turn(EN_K3, -1);
        ok &= t->p[P_SLCR] == SL_OFF;
        turn(EN_K3, 1);
        ok &= t->p[P_SLCR] == SL_STUT && t->p[P_SLDEPTH] == 0 && str_eq(dial_val(2), "0");
        snprintf(what, sizeof what, "voice %u: KNOB 3 SLICER: fully left off; one turn right: on (STUT), depth 0 %%", v + 1u);
        check(ok, what);
        turn_n(EN_K3, 10, 14);
        snprintf(what, sizeof what, "voice %u: KNOB 3 further right: depth up to 100 %% (and no further)", v + 1u);
        check(t->p[P_SLCR] == SL_STUT && t->p[P_SLDEPTH] == TP[P_SLDEPTH].max && str_eq(dial_val(2), "100"), what);
        turn_n(EN_K3, -10, 14);
        turn(EN_K3, -1);
        snprintf(what, sizeof what, "voice %u: KNOB 3 back fully left: off", v + 1u);
        check(t->p[P_SLCR] == SL_OFF && str_eq(dial_val(2), "OFF"), what);
        t->p[P_SLCR] = SL_GATE;
        turn(EN_K3, -100); turn(EN_K3, -1); turn(EN_K3, 1);
        snprintf(what, sizeof what, "voice %u: KNOB 3 on a GATE slicer: off, and on again as GATE", v + 1u);
        check(t->p[P_SLCR] == SL_GATE, what);
        t->p[P_SLCR] = SL_OFF;
        for (ok = 1, k = 0; k < NTRK; k++)
            ok &= k == v || trk[k].p[P_SLCR] == SL_OFF;
        snprintf(what, sizeof what, "voice %u: KNOB 3 is this voice's slicer only", v + 1u);
        check(ok, what);
        /* KNOB 4 SPICE, not LEVEL */
        lv = v == TRK_DRUM ? song.g[G_DRLVL] : t->p[P_LEVEL];
        l0 = (int16_t)spice_pct(t);
        turn_n(EN_K4, 1, 5);
        ok = spice_pct(t) == (uint32_t)l0 + 5u && (v == TRK_DRUM ? song.g[G_DRLVL] : t->p[P_LEVEL]) == lv;
        turn_n(EN_K4, 30, 8);
        ok &= spice_pct(t) == 100u;
        turn_n(EN_K4, -30, 8);
        ok &= spice_pct(t) == 0u;
        for (k = 0; k < NPART; k++)
            ok &= k == v || !mxt[k].spice;
        ok &= v == TRK_DRUM || !drum_spice;
        snprintf(what, sizeof what, "voice %u: KNOB 4 SPICE, this voice's, 0 to 100 %%; LEVEL untouched (LEVEL left HOME)", v + 1u);
        check(ok, what);
        ui.force = 1; frame();
        snprintf(what, sizeof what, "w19-home-voice%u", v + 1u);
        ppm(what);
    }
}

/* ---- DECAY heard */
static void t_decay(void)
{
    uint32_t v, l, ok, L[3];
    char what[160];
    for (v = 0; v < NPART; v++) {
        fresh();
        song.sel = (uint8_t)v; go_home(); frames(3);
        check(trk[v].p[P_SUS] > 0 && str_eq(dial_val(1), W_SUS) && home_dec_pos(&trk[v]) == HOME_SUS,
              v ? "DECAY: the dry start sustains: the dial at the top, SUS" : "DECAY, voice 1: the dry start sustains: the dial at the top, SUS");
        dec_goal = HOME_SUS; L[2] = length_ms(hit_note, v);
        dec_goal = 70; L[1] = length_ms(hit_note, v);
        dec_goal = 30; L[0] = length_ms(hit_note, v);
        snprintf(what, sizeof what, "DECAY heard, voice %u (%s): a held note lasts %u ms, %u ms, %u ms (of %u) as DECAY goes down from SUS",
                 v + 1u, ENGINES[trk[v].eng_req]->name, L[2], L[1], L[0], win_ms());
        check(L[2] >= win_ms() - 20u && L[1] < L[2] && L[0] * 2u < L[1] && L[0] > 0u, what);
        turn(EN_K2, -1);
        dec_to(40);
        ok = trk[v].p[P_SUS] == 0 && trk[v].p[P_DEC] == 40;
        dec_to(HOME_SUS);
        check(ok && trk[v].p[P_SUS] == TP[P_SUS].max && str_eq(dial_val(1), W_SUS),
              "DECAY: below the top SUSTAIN 0 and DECAY the dial's; turned back to the top the note holds again (SUS)");
    }
    for (l = 0; l < 2u; l++) {
        uint32_t kit = l ? 0u : DRUM_DEFAULT_KIT, s, bad = 0, shortest = 0;
        char list[80] = "";
        fresh();
        kit_set(kit); frames(3);
        for (s = 0; s < DRUM_LANES; s++) {
            uint32_t a, b;
            dec_goal = -1; a = length_ms(hit_drum, s);
            dec_goal = 1; b = length_ms(hit_drum, s);
            if (!(b > a + a / 2u + 20u)) {
                bad++;
                snprintf(list + str_len(list), sizeof list - str_len(list), " %s(%u/%u)", LANE_SHORT[s], a, b);
            }
            shortest += a;
        }
        snprintf(what, sizeof what, "DECAY heard, drums (%s): every one of the 16 sounds clearly longer with DECAY right than left%s",
                 l ? "HEX BOOM" : "606", list);
        check(!bad, what);
    }
}

/* ---- ENV LENGTH on the drums: tone and noise together, the same as HOME's DECAY */
static void t_envlen(void)
{
    uint32_t l;
    char what[160];
    for (l = 0; l < 2u; l++) {
        uint32_t kit = l ? 0u : DRUM_DEFAULT_KIT, s, bad = 0;
        char list[80] = "";
        fresh();
        kit_set(kit); frames(3);
        for (s = 0; s < DRUM_LANES; s++) {
            uint32_t a, b;
            dec_goal = -1; a = length_ms(hit_drum_env, s);
            dec_goal = 1; b = length_ms(hit_drum_env, s);
            if (!(b > a + a / 2u + 20u)) {
                bad++;
                snprintf(list + str_len(list), sizeof list - str_len(list), " %s(%u/%u)", LANE_SHORT[s], a, b);
            }
        }
        snprintf(what, sizeof what, "ENV LENGTH heard, drums (%s): every one of the 16 sounds clearly longer with LENGTH right than left%s",
                 l ? "HEX BOOM" : "606", list);
        check(!bad, what);
    }
}

/* ---- the FX position */
static double hf_ratio;                                 /* (fx_render) the high-frequency share of the last render */
static double fx_render(int32_t filt, uint32_t note)    /* voice 1 holds note through the DJ filter at filt: the mix's power */
{
    uint32_t q, i;
    double s = 0, d = 0;
    int32_t pl = 0;
    fresh();
    trk[0].p[P_FCUT] = 127;
    song.g[G_FILT] = (int16_t)filt;
    trk_note_on(&trk[0], note, 100);
    for (q = 0; q < 600u; q++)
        blk_rms();                                     /* (the filter glides there) */
    for (q = 0; q < 300u; q++) {
        mix_block(ab, CTL);
        for (i = 0; i < CTL * 2u; i += 2u) {
            s += (double)ab[i] * ab[i];
            d += (double)(ab[i] - pl) * (ab[i] - pl);
            pl = ab[i];
        }
    }
    trk_note_off(&trk[0], note);
    hf_ratio = s > 0 ? d / s : 0;
    return s;
}
static double tail_power(uint32_t space)                /* voice 1's short note, then its tail: SPACE throws it */
{
    uint32_t q;
    double t = 0;
    fresh();
    fx_space = (uint8_t)space;
    for (q = 0; q < 100u; q++)
        blk_rms();
    trk_note_on(&trk[0], 60, 110);
    for (q = 0; q < 200u; q++)
        blk_rms();
    trk_note_off(&trk[0], 60);
    for (q = 0; q < 600u; q++)                          /* (the release, 60: ~0.2 s) */
        blk_rms();
    for (q = 0; q < 1500u; q++)
        t += blk_rms();
    return t;
}
static void t_fx(void)
{
    uint32_t k, ok;
    static const char *const LAB[4] = {"LANE", "FILTER", "SPACE", "FOLLOW"};
    double p0, plp, hf0, hflp, php, pl0;
    fresh();
    song.sel = TRK_DRUM; go_home(); frames(2); turn(EN_ALGO, 1);
    for (ok = home_fx, k = 0; k < 4u; k++)
        ok &= str_eq(dial_lab(k), LAB[k]);
    check(ok, "FX: HOME's knobs read LANE, FILTER, SPACE, FOLLOW");
    /* LANE */
    stl.act = 1;
    turn(EN_K1, -1);
    ok = !stl.act && str_eq(dial_val(0), "OFF");
    turn(EN_K1, 1);
    check(ok && stl.act && str_eq(dial_val(0), "ON"), "FX KNOB 1 LANE: the FX sequence (the STUTTER lane) off left, on right");
    /* FILTER */
    ok = !song.g[G_FILT] && str_eq(dial_val(1), "OFF");
    turn(EN_K2, -10);
    ok &= song.g[G_FILT] == -10 && dial_val(1)[0] == 'L' && dial_val(1)[1] == 'P';
    turn(EN_K2, 20);
    ok &= song.g[G_FILT] == 10 && dial_val(1)[0] == 'H' && dial_val(1)[1] == 'P';
    turn(EN_K2, -10);
    check(ok && !song.g[G_FILT] && str_eq(dial_val(1), "OFF"),
          "FX KNOB 2 FILTER: centre OFF, left LP, right HP (the whole mix's DJ filter, G_FILT)");
    p0 = fx_render(0, 60); hf0 = hf_ratio;
    plp = fx_render(-56, 60); hflp = hf_ratio;
    pl0 = fx_render(0, 36);
    php = fx_render(56, 36);
    {
        char what[160];
        snprintf(what, sizeof what, "FX FILTER heard: left a low-pass (high share %.4f -> %.4f), right a high-pass (a low note's power x%.3f)",
                 hf0, hflp, pl0 > 0 ? php / pl0 : 0.0);
        check(hflp < hf0 * 0.25 && plp < p0 && php < pl0 * 0.5, what);
    }
    fx_render(0, 60);
    check(!djf_mix.mode, "FX FILTER at the centre: out of the mix (bypassed)");
    /* SPACE */
    fresh();
    song.sel = TRK_DRUM; go_home(); frames(2); turn(EN_ALGO, 1);
    turn_n(EN_K3, 10, 12);
    ok = fx_space == 100u && str_eq(dial_val(2), "100");
    frames(4);
    ok &= thr_rev == 32767 && thr_dly == 32767;
    turn_n(EN_K3, -10, 12);
    frames(4);
    check(ok && !fx_space && !thr_rev && !thr_dly, "FX KNOB 3 SPACE: 0 to 100 %, the reverb and delay throws held there");
    {
        double t0 = tail_power(0), t1 = tail_power(100);
        char what[120];
        snprintf(what, sizeof what, "FX SPACE heard: a dry voice's tail after its note (%.3g with none, %.3g at 100 %%)", t0, t1);
        check(t1 > t0 * 20.0 + 1e6, what);
    }
    /* FOLLOW */
    fresh();
    song.sel = TRK_DRUM; go_home(); frames(2); turn(EN_ALGO, 1);
    ok = str_eq(dial_val(3), "OFF") && !kx[1][KX_FOLLOW] && !kx[2][KX_FOLLOW];
    turn(EN_K4, 1);
    ok &= kx[1][KX_FOLLOW] && kx[2][KX_FOLLOW] && !kx[0][KX_FOLLOW] && str_eq(dial_val(3), "ON");
    turn(EN_K4, -1);
    check(ok && !kx[1][KX_FOLLOW] && !kx[2][KX_FOLLOW] && str_eq(dial_val(3), "OFF"),
          "FX KNOB 4 FOLLOW: voices 2 and 3 together, on right, off left");
    kx[2][KX_FOLLOW] = 1; frame();
    check(str_eq(dial_val(3), "V3"), "FX FOLLOW: one of them on from its KEY page: it says which (V3)");
    kx[2][KX_FOLLOW] = 0;
    /* a tap of FX */
    tap(B_FX); frames(3);
    check(stl_shown() && cur_cat() == CT_STUT, "FX tapped on HOME's FX position: the FX step sequencer");
    ui.force = 1; frame(); ppm("w19-fx-tap");
    go_home(); frames(3);
    check(home_fx && on_home_page(), "FX: HOME again from the FX step sequencer: back on the FX position");
    turn(EN_ALGO, -1); tap(B_FX); frames(3);
    check(!stl_shown(), "FX tapped on a voice's position: that voice's FX pages as ever (not the sequencer)");
}

/* ---- colours */
static void t_colours(void)
{
    uint32_t v, ok, k;
    fresh();
    for (v = 0; v < NTRK; v++) {
        char what[100];
        song.sel = (uint8_t)v; go_home(); ui.force = 1; frames(2);
        ok = px_count(0, OP_KNOB_Y, 240, OP_KNOB_H, TE_COL[v]) > 200u;
        for (k = 0; k < 4u; k++)
            ok &= k == v || px_count(0, OP_KNOB_Y, 240, OP_KNOB_H, TE_COL[k]) == 0u;
        ok &= px_count(0, OP_KNOB_Y, 240, OP_KNOB_H, TE_RED) == 0u;
        snprintf(what, sizeof what, "colours: voice %s's HOME knobs in its colour only (%s), no red", v == TRK_DRUM ? "DR" : v == 0 ? "1" : v == 1 ? "2" : "3",
                 v == 0 ? "purple" : v == 1 ? "blue" : v == 2 ? "coral" : "teal");
        check(ok, what);
    }
    turn(EN_ALGO, 1); ui.force = 1; frames(2);
    for (ok = 1, k = 0; k < 4u; k++)
        ok &= px_count(0, OP_KNOB_Y, 240, OP_KNOB_H, TE_COL[k]) == 0u;
    check(ok && px_count(0, OP_KNOB_Y, 240, OP_KNOB_H, TE_G4) > 200u && px_count(0, OP_KNOB_Y, 240, OP_KNOB_H, TE_RED) == 0u,
          "colours: FX's knobs white and grey (the whole mix), no voice's colour, no red");
    check(px_count(225, OP_BAR_Y + 24, 11, 3, TE_G4) == 11u * 3u && px_count(0, OP_BAR_Y + 24, 225, 3, TE_DRUM) == 0u &&   /* (1.0.15 review: 58 px places, FX the sliders at the right) */
          px_count(224, OP_BAR_Y + 4, 16, 18, C_WHITE) > 20u,
          "colours: the strip on HOME has FX past DR, underlined white-grey while on it (DR not underlined)");
    check(px_count(0, OP_BODY_Y + HZ_DECK + 2 * HZ_H, 80, 18, C_WHITE) > 100u, "FX position: the PERFORM zone's name inverted (selected), white");
    turn(EN_ALGO, -1); ui.force = 1; frames(2);
    check(px_count(178, OP_BAR_Y + 24, 42, 3, TE_DRUM) == 42u * 3u && px_count(225, OP_BAR_Y + 24, 11, 3, TE_G4) == 0u,
          "colours: back on DR, DR underlined in teal, FX not");
}

/* ---- projects */
static void t_projects(void)
{
    static project_t p;
    uint32_t ok, i;
    fresh();
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_SLCR] = (int16_t)(i == 1u ? SL_GATE : SL_STUT), trk[i].p[P_SLDEPTH] = (int16_t)(20 + i);
        trk[i].p[P_SUS] = 0, trk[i].p[P_DEC] = (int16_t)(30 + i);
        mxt[i].spice = (uint8_t)(10 + i);
    }
    TDRUM->p[P_SLCR] = SL_STUT, TDRUM->p[P_SLDEPTH] = 77, drum_spice = 44;
    stl.act = 0, song.g[G_FILT] = -21, fx_space = 63, kx[1][KX_FOLLOW] = kx[2][KX_FOLLOW] = 1;
    proj_capture(&p);
    project_new(); frames(2);
    ok = stl.act && !song.g[G_FILT] && !fx_space && !kx[1][KX_FOLLOW] && !kx[2][KX_FOLLOW] && !drum_spice && TDRUM->p[P_SLCR] == SL_OFF;
    for (i = 0; i < NPART; i++)
        ok &= trk[i].p[P_SLCR] == SL_OFF && !mxt[i].spice;
    check(ok, "projects: NEW: no slicers, no SPICE, the lane ON, FILTER clean, no SPACE, FOLLOW off");
    proj_apply(&p.c, 1);
    for (ok = 1, i = 0; i < NPART; i++)
        ok &= trk[i].p[P_SLCR] == (i == 1u ? SL_GATE : SL_STUT) && trk[i].p[P_SLDEPTH] == (int16_t)(20 + i) && !trk[i].p[P_SUS] &&
              trk[i].p[P_DEC] == (int16_t)(30 + i) && mxt[i].spice == 10u + i;
    ok &= TDRUM->p[P_SLCR] == SL_STUT && TDRUM->p[P_SLDEPTH] == 77 && drum_spice == 44;
    check(ok, "projects: each voice's SLICER, its depth, DECAY (and SUSTAIN), SPICE kept and loaded; the drums' too");
    check(!stl.act && song.g[G_FILT] == -21 && fx_space == 63 && kx[1][KX_FOLLOW] && kx[2][KX_FOLLOW],
          "projects: FX's LANE, FILTER, SPACE, FOLLOW kept and loaded");
    song.g[G_FILT] = 5, fx_space = 9;
    proj_apply(&p.c, 0);
    check(song.g[G_FILT] == 5 && fx_space == 9, "projects: a pattern (A-D) switched to leaves FILTER and SPACE as they are (the project's)");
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
        check(ok && !song.g[G_FILT] && !fx_space, "projects: one saved by 1.0.2 loads with FILTER clean and no SPACE");
    }
    {   /* saved to flash, the power off and on: as left */
        fresh();
        mxt[0].spice = 33, trk[0].p[P_SLCR] = SL_STUT, trk[0].p[P_SLDEPTH] = 64, song.g[G_FILT] = 30, fx_space = 50;
        persist_flush_now();
        power_cycle();
        check(mxt[0].spice == 33 && trk[0].p[P_SLCR] == SL_STUT && trk[0].p[P_SLDEPTH] == 64 && song.g[G_FILT] == 30 && fx_space == 50,
              "projects: through the power going off and on (flash): SPICE, SLICER, FILTER, SPACE as left");
    }
}

/* ---- SPICE's added notes on the chord's tones under FOLLOW */
#define PCS(a, b, c) (1u << (a) | 1u << (b) | 1u << (c))
static void t_spice(void)
{
    track_t *t = &trk[1];
    static const uint8_t N[16] = {48, 0, 0, 0, 52, 0, 0, 0, 55, 0, 0, 0, 52, 0, 0, 0};   /* C E G E: the chord's own */
    uint32_t i, j, out = 0, added = 0, outoff = 0, addedoff = 0;
    uint32_t chord = PCS(0, 4, 7);
    fresh();
    for (i = 0; i < 16u; i++)
        if (N[i]) {
            step_t *s = &t->step[i];
            s->time = ST_NOTE, s->n = 1, s->note[0] = N[i], s->vel = 100;
        }
    t->p[P_SLEN] = 16;
    t->p[P_SCALE] = 1;                                  /* (a 7-note scale: SPICE's own notes would be any of it) */
    t->p[P_ROOT] = 0;
    mxt[1].spice = 100;
    hc.rtones = (uint16_t)chord;
    kx[1][KX_FOLLOW] = 0;
    check(!spice_chord_pcs(t) && !spice_chord_pcs(&trk[0]), "SPICE hook: FOLLOW off: no chord (the scale as before); voice 1: never");
    for (i = 0; i < 16u; i++) {
        step_t c;
        uint8_t g;
        if (!N[i] && spice_step(t, i, &c, &g) == 2u && c.time == ST_NOTE)
            for (j = 0; j < c.n; j++)
                addedoff++, outoff += !((chord >> (c.note[j] % 12u)) & 1u);
    }
    kx[1][KX_FOLLOW] = 1;
    check(spice_chord_pcs(t) == chord, "SPICE hook: voice 2 with FOLLOW on: the chord its lines are written over");
    for (i = 0; i < 16u; i++) {
        step_t c;
        uint8_t g;
        if (!N[i] && spice_step(t, i, &c, &g) == 2u && c.time == ST_NOTE)
            for (j = 0; j < c.n; j++)
                added++, out += !((chord >> (c.note[j] % 12u)) & 1u);
    }
    {
        char what[160];
        snprintf(what, sizeof what, "SPICE on voice 2 with FOLLOW: every note it plays on an empty step a tone of the chord (%u notes, %u off; "
                 "FOLLOW off: %u of %u off it)", added, out, outoff, addedoff);
        check(added >= 3u && !out && outoff > 0u, what);
    }
    kx[1][KX_FOLLOW] = 0;
    mxt[1].spice = 0;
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
    t_positions();
    t_voices();
    t_decay();
    t_envlen();
    t_fx();
    t_colours();
    t_projects();
    t_spice();
    printf("w19: %s (%d failed)\n", fails ? "FAILED" : "PASS", fails);
    return fails;
}
