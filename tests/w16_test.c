/* SPDX-License-Identifier: GPL-3.0-only */
/* The screen's big words (Ben, 28 Nov 2026, 23:03, by picker), on the real UI (the ui_pages_test harness):
 *   steps     a lit step held 0.4 s (HOLD_MS) or more and let go untouched stays; a quick tap removes it (GRID, drum screen,
 *             STUTTER lane)
 *   overlays  what changes or erases your work, full screen in big letters for 1.2 s; hints stay small in the bar; any touch
 *             takes it away and still does its job; never over a hold's ring nor the screensaver
 *   choosers  a big list that stays: the first click shows it, 1.5 s after the last it goes; another control takes it away
 * Exit status: the number of failed checks. Run: build/host/w16_test DIR (screens as DIR/w16-*.ppm). */
#define UI_PAGES_HARNESS_ONLY 1
#define REAL_PROJECT 1
#define UKIT_FLASH_TEST 1
#include "ui_pages_test.c"
#include <sys/wait.h>
#include <sys/mman.h>
/* project.c's real flash code on a simulated NOR (as tests/bank_test.c) */
static uint8_t nor[0x100000];
static int32_t prog_left = -1;                     /* erases + programs allowed before the power goes (-1: no limit) */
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
/* the FM-1 switched off and on (tests/bank_test.c): RAM as at power-on, then what main.c does */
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
    for (i = 0; i < NPART; i++) {                  /* (as felucca_init) */
        track_defaults(&trk[i]);
        trk_def_sound(&trk[i], i);
        trk[i].engine = trk[i].eng_req;
    }
    track_defaults(TDRUM);
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    kit_set(DRUM_DEFAULT_KIT);
    song.g[G_BPM] = 90;
    stl.len = PAT_LEN_DEF;
    persist_boot();
    autosave_resume();
}
static void settle(void) { uint32_t i; for (i = 0; i < 8u; i++) frame(); transport_req = 0; song.playing = 0; }


static void fresh(void)                              /* a new project, voice 1 on HOME, stopped */
{
    if (song.playing) { tap(B_PLAY); frames(30); }
    project_new();
    song.g[G_BPM] = 120;
    song.sel = 0;
    go_home();
    ui.force = 1;
    frames(4);
}
static void save_octdn_w(void) { press(B_SAVE); frames(2); press(B_OCTDN); release(B_OCTDN); frames(2); release(B_SAVE); frames(2); }
static void save_octup_w(void) { press(B_SAVE); frames(2); press(B_OCTUP); release(B_OCTUP); frames(2); release(B_SAVE); frames(2); }
/* a white key w held ms then let go, nothing else touched */
static void hold_key(uint32_t w, uint32_t ms)
{
    uint32_t k = key_of_white(w), t0;
    fm1_in.notes |= 1u << k; frame();
    t0 = fm1_ms;
    while (fm1_ms - t0 + 16u < ms) frame();
    fm1_in.notes &= ~(1u << k); frame(); frames(2);
}

/* ---- 1. a held step keeps */
static void t_keep(void)
{
    uint32_t drum, ok;
    for (drum = 0; drum < 2u; drum++) {
        track_t *t = drum ? TDRUM : &trk[0];
        const char *nm = drum ? "drum screen" : "GRID";
        char b[140];
        fresh();
        song.sel = drum ? TRK_DRUM : 0;
        go_home(); frames(2); tap(B_SEQ); frames(3);
        hold_key(2, 100);
        ok = sg_on(t, 2);
        hold_key(2, 100);
        snprintf(b, sizeof b, "%s: a quick tap sets a step, a quick tap on it removes it (as before)", nm);
        check(ok && !sg_on(t, 2), b);
        hold_key(3, 100);
        hold_key(3, HOLD_MS + 40u);
        ok = sg_on(t, 3);
        hold_key(3, HOLD_MS - 60u);
        snprintf(b, sizeof b, "%s: a lit step held 0.4 s+ and let go untouched stays; held under 0.4 s it goes", nm);
        check(ok && !sg_on(t, 3), b);
        hold_key(4, 100);
        hold_key(4, 1500u);                            /* (past the 8-bit clock's turn: still kept) */
        snprintf(b, sizeof b, "%s: a lit step held 1.5 s stays", nm);
        check(sg_on(t, 4), b);
        {   /* held with a knob turned (quick): kept, as before */
            uint32_t k = key_of_white(5);
            hold_key(5, 100);
            fm1_in.notes |= 1u << k; frame();
            encs[panel.enc[EN_K3]] = 1; frame();
            fm1_in.notes &= ~(1u << k); frame(); frames(2);
            snprintf(b, sizeof b, "%s: a lit step held briefly with a knob turned stays (as before)", nm);
            check(sg_on(t, 5), b);
        }
    }
    {   /* the STUTTER lane */
        uint32_t sel;
        fresh();
        go_home(); frames(2); nav_go(CT_STUT, 0); frames(3);
        sel = stl_sel();
        hold_key(0, 100);
        ok = ste_has(sel, 0);
        hold_key(0, 100);
        check(ok && !ste_has(sel, 0), "STUTTER lane: a quick tap lights a step, a quick tap on it takes it away (as before)");
        hold_key(1, 100);
        hold_key(1, HOLD_MS + 40u);
        ok = ste_has(sel, 1);
        hold_key(1, HOLD_MS - 60u);
        check(ok && !ste_has(sel, 1), "STUTTER lane: a lit step held 0.4 s+ untouched stays; held under 0.4 s it goes");
    }
}


/* ---- 2. the big overlay */
static int ov_up(void) { return ui.ov_t && (ui.ov_on & 0x80u); }
static uint32_t screen_px(uint16_t c) { return px_count(0, 0, 240, 240, c); }
static void some_notes(track_t *t) { uint32_t i; for (i = 0; i < 16u; i += 4u) t->step[i].n = 1, t->step[i].time = ST_NOTE, t->step[i].note[0] = 60; }
static void t_overlay(void)
{
    track_t *t = &trk[0];
    uint32_t ok, n0, j, black;
    fresh();
    some_notes(t);
    press(B_EDIT); frames(2); press(B_OCTDN); release(B_OCTDN); frames(1);
    black = screen_px(C_BLACK);
    ok = ov_up() && !strcmp(ui.msg, "VOICE 1 CLEARED. UNDO: SAVE -") && screen_px(TE_COL[0]) > 4000u && black > 40000u &&
         px_count(0, 0, 240, 24, C_WHITE) == 0u;
    ppm("w16-ov-voice-cleared");
    check(ok, "overlay: EDIT + OCT- (VOICE 1 CLEARED): full screen, black, big letters in voice 1's colour, no white bar");
    press(B_OCTDN); release(B_OCTDN); frames(1);
    check(ov_up() && !strncmp(ui.msg, "VOICE 1 RESET", 13), "overlay: OCT- again (VOICE 1 RESET): a new overlay");
    release(B_EDIT); frames(2);
    check(ov_up(), "overlay: it stays when EDIT is let go");
    /* 1.2 s, then gone and the page whole again */
    fresh();
    some_notes(t);
    press(B_SEQ); frames(2); press(B_OCTDN); release(B_OCTDN); frames(1); release(B_SEQ);
    n0 = fm1_ms;
    while (ui.ov_t && fm1_ms - n0 < 3000u) frame();
    j = fm1_ms - n0;
    frame();
    check(j >= OV_MS - 48u && j <= OV_MS + 48u && !ov_up() && screen_px(C_BLACK) < 50000u,
          "overlay: SEQ + OCT- (the voice's steps cleared): shown 1.2 s, then gone, the page drawn again");
    /* a hint stays small */
    press(B_SEQ); frames(2); press(B_OCTDN); release(B_OCTDN); frames(1);
    ok = !ui.ov_t && !strcmp(ui.msg, "NOTHING TO CLEAR") && ui.msg_t;
    release(B_SEQ); frames(2);
    check(ok, "overlay: a hint (NOTHING TO CLEAR) stays small in the bar, no overlay");
    save_octdn_w();
    check(ov_up() && !strcmp(ui.msg, "VOICE 1 BACK") && (ui.ov_k & OV_REDO), "overlay: SAVE + OCT- (VOICE 1 BACK) is an overlay, its way back REDO");
    /* any touch takes it away at once and still does its job: a knob */
    {
        int16_t p0[P_COUNT];
        int32_t d1 = 0, d2 = 0;
        go_home(); frames(2); while (ui.ov_t) frame();
        frames(40);
        memcpy(p0, trk[0].p, sizeof p0);
        encs[panel.enc[EN_K1]] = -1; frame(); frames(2);   /* (CUTOFF, from the INIT's 127) */
        for (j = 0; j < P_COUNT; j++) d1 += trk[0].p[j] - p0[j];   /* (what one click does with no overlay) */
        memcpy(trk[0].p, p0, sizeof p0); frames(40);
        save_octup_w();
        frames(LY_QUIET_MS / 16u + 2u);                /* (the knobs quiet a moment after a layer, as ever) */
        ok = ov_up();
        memcpy(p0, trk[0].p, sizeof p0);
        encs[panel.enc[EN_K1]] = -1; frame();
        for (j = 0; j < P_COUNT; j++) d2 += trk[0].p[j] - p0[j];
        ok &= !ui.ov_t && d1 && d2 == d1;
        frame();
        check(ok && screen_px(C_BLACK) < 50000u, "overlay: KNOB 1 turned over it: gone at once, and the click moved the value once (not lost, not doubled)");
    }
    {   /* a key: plays */
        uint32_t k = 7, v, a0 = 0, a1 = 0;
        save_octdn_w();
        frames(40);
        ok = ov_up();
        for (v = 0; v < NVOICE; v++) a0 += trk[0].v[v].active && trk[0].v[v].gate;
        fm1_in.notes |= 1u << k; frame();
        for (v = 0; v < NVOICE; v++) a1 += trk[0].v[v].active && trk[0].v[v].gate;
        ok &= !ui.ov_t && a1 == a0 + 1u;
        fm1_in.notes &= ~(1u << k); frames(2);
        check(ok, "overlay: a key pressed over it: gone at once, the note plays");
    }
    {   /* a button: SEQ opens the steps */
        save_octup_w();
        ok = ov_up();
        tap(B_SEQ); frames(2);
        ok &= !ui.ov_t && kb_grid;
        check(ok, "overlay: SEQ tapped over it: gone at once, the steps open");
        go_home(); frames(2);
    }
    /* never over a hold's ring; never over the screensaver (the bar there, as before) */
    {
        uint32_t k;
        for (k = 0; k < NPAGES && strcmp(PAGES[k].title, "PROJECT"); k++)
            ;
        page_go(k); frames(10);
        bank_ask(0); frames(2);                         /* (COPY TO SPARE: a spare already there asks) */
        if (!ui.ask) { bank_do(0); frames(2); while (ui.ov_t) frame(); bank_ask(0); frames(2); }
        fm1_in.buttons |= BT(B_SAVE); edges_btn |= BT(B_SAVE); frames(3);
        ok = ui.hold_kind != 0;
        work_say("VOICE 1", " CLEARED", 0); frame();
        ok &= !ui.ov_t && ui.hold_kind;
        fm1_in.buttons &= ~BT(B_SAVE); frames(3);
        ask_drop(); frames(2);
        check(ok, "overlay: never over a hold's ring");
        go_home(); frames(2);
        vis_open(); frames(3);
        ok = vis_shown();
        work_say("VOICE 1", " CLEARED", 0); frame();
        ok &= !ui.ov_t && ui.msg_t;
        vis_on = 0; ui.force = 1; frames(3);
        check(ok, "overlay: never over the screensaver (the message's bar shows there, as before)");
    }
}

/* ---- 3. the choosers' big list */
static int lst_up(uint32_t kind) { return lst_on() && (lst_k & 7u) == kind && (lst_k & 0x80u); }
static void lst_gone(void) { while (lst_on()) frame(); frames(2); }
static void turn(uint32_t role, int32_t s) { encs[panel.enc[role]] = s; frame(); }
static uint32_t sheet_n;
static void sheet(void) { char b[48]; ui.force = 1; frame(); snprintf(b, sizeof b, "w16-sheet-ls-%02u", sheet_n++); ppm(b); }
static void t_lists(void)
{
    uint32_t ok, j, t0, k;
    char b[160];
    /* the behaviour, on PRESETS on HOME (voice 1) */
    fresh();
    frames(40);
    turn(EN_PRESET, 1);
    {
        uint32_t e, pk;
        char nm[24];
        e = preset_at(preset_pos(&j), &pk);
        str_cpy(nm, e == NENGINES ? "" : ENGINES[e]->presets[pk].name, sizeof nm);
        ok = lst_up(LK_PRESET) && lst_is(LK_PRESET, nm) && screen_px(C_BLACK) > 25000u;   /* (the screen's cues: the band, the bar) */
    }
    check(ok, "list: PRESETS on HOME, the first click: the big list, the sound loaded large in the middle");
    for (j = 0, ok = 1; j < 3u; j++) {                  /* a click a second: it stays */
        t0 = fm1_ms;
        while (fm1_ms - t0 < 1000u) { frame(); ok &= lst_on() != 0; }
        turn(EN_PRESET, 1);
    }
    t0 = fm1_ms;
    while (lst_on() && fm1_ms - t0 < 3000u) frame();
    j = fm1_ms - t0;
    frame();
    check(ok && j >= LST_MS - 48u && j <= LST_MS + 48u && screen_px(C_BLACK) < 50000u,
          "list: it stays while turning (a click a second, 3 s) and 1.5 s after the last click, then HOME comes back");
    {   /* another knob takes it away and does its job (one click, not lost, not doubled) */
        int16_t p0[P_COUNT];
        int32_t d1 = 0, d2 = 0;
        memcpy(p0, trk[0].p, sizeof p0);
        turn(EN_K1, -1); frames(2);
        for (j = 0; j < P_COUNT; j++) d1 += trk[0].p[j] - p0[j];
        memcpy(trk[0].p, p0, sizeof p0); frames(40);
        turn(EN_PRESET, 1);
        ok = lst_up(LK_PRESET);
        memcpy(p0, trk[0].p, sizeof p0);
        turn(EN_K1, -1);
        for (j = 0; j < P_COUNT; j++) d2 += trk[0].p[j] - p0[j];
        frame();
        check(ok && !lst_on() && d1 && d2 == d1 && screen_px(C_BLACK) < 50000u,
              "list: KNOB 1 turned over it: gone at once, the click moved CUTOFF once (not lost, not doubled)");
    }
    {   /* a key: gone, the note plays; a button: gone, it does its job */
        uint32_t v, a0 = 0, a1 = 0, kk = 7;
        turn(EN_PRESET, 1);
        ok = lst_up(LK_PRESET);
        for (v = 0; v < NVOICE; v++) a0 += trk[0].v[v].active && trk[0].v[v].gate;
        fm1_in.notes |= 1u << kk; frame();
        for (v = 0; v < NVOICE; v++) a1 += trk[0].v[v].active && trk[0].v[v].gate;
        ok &= !lst_on() && a1 == a0 + 1u;
        fm1_in.notes &= ~(1u << kk); frames(2);
        check(ok, "list: a key pressed over it: gone at once, the note plays");
        turn(EN_PRESET, 1);
        ok = lst_up(LK_PRESET);
        tap(B_SEQ); frames(2);
        check(ok && !lst_on() && kb_grid, "list: SEQ over it: gone at once, the steps open");
        turn(EN_PRESET, 1);
        ok = lst_up(LK_PRESET) && kb_grid;
        lst_gone();
        check(ok && kb_grid && !lst_on(), "list: on the GRID too, PRESETS shows it; it goes, the GRID is back");
        go_home(); frames(2);
    }
    {   /* the drums: a kit over a changed one says LOADED (the undo) in the foot, never as the overlay over the list */
        song.sel = TRK_DRUM; go_home(); frames(4);
        drum_param_set(DSP_S0 + DS_DECAY, 20); frames(40);
        turn(EN_PRESET, 1);
        ok = lst_up(LK_BRW) && !ui.ov_t && strstr(ui.msg, " LOADED. UNDO: SAVE -") != 0;
        sheet();
        lst_gone();
        check(ok && !ui.ov_t, "list: HOME's kits over a changed kit: the list, its LOADED and the way back in the bar, no overlay over it");
        song.sel = 0; go_home(); frames(2);
    }
    /* every chooser: the list shows (the contact sheet) */
    {
        static const struct { uint8_t ct, pg, trk, role, kind; const char *what; } C[] = {
            {0, 0, 0, EN_PRESET, LK_PRESET, "PRESETS on HOME, voice 1"},
            {CT_PRESETS, 0, 1, EN_K1, LK_PRESET, "SAVE > PRESETS: KNOB 1, voice 2"},
            {CT_PRESETS, 0, 2, EN_K2, LK_PRESET, "SAVE > PRESETS: KNOB 2 (the engine), voice 3"},
            {CT_SRC, 0, TRK_DRUM, EN_PRESET, LK_BRW, "the drum screen's sound"},
            {0, 0, TRK_DRUM, EN_PRESET, LK_BRW, "HOME's kits"},
            {CT_OSC, 0, 0, EN_SELECT, LK_SEL, "SELECT: OSC's Type"},
            {CT_FILT, 0, 1, EN_SELECT, LK_SEL, "SELECT: FILT's TYPE"},
            {CT_LFO1, 0, 2, EN_SELECT, LK_SEL, "SELECT: LFO 1's WAVE"},
            {CT_INS, 0, 0, EN_SELECT, LK_SEL, "SELECT: an FX slot's TYPE"},
            {CT_SLICER, 0, 1, EN_SELECT, LK_SEL, "SELECT: the SLICER's mode"},
            {CT_DINS, 0, TRK_DRUM, EN_SELECT, LK_SEL, "SELECT: the kit's INSERT"},
            {CT_DSLICER, 0, TRK_DRUM, EN_SELECT, LK_SEL, "SELECT: the kit's SLICER"},
            {CT_SRC, 0, TRK_DRUM, EN_SELECT, LK_SEL, "SELECT: the drum screen's sound"},
            {CT_STUT, 0, 0, EN_SELECT, LK_SEL, "SELECT: the lane's pad"},
            {CT_USER, 0, 0, EN_K1, LK_USER, "SAVE > USER: KNOB 1"},
            {CT_GLOBAL, 0, 0, EN_K2, LK_GLO, "GLO > GLOBAL: CLICK"},
            {CT_SYSTEM, 0, 0, EN_K1, LK_GLO, "GLO > SYSTEM: SYNC"},
            {CT_MIDI, 1, 0, EN_K1, LK_GLO, "GLO > MIDI 2: IN"},
            {CT_DEVICE, 1, 0, EN_K1, LK_GLO, "GLO > DEVICE > LIGHTS: DISCO"},
            {CT_DEVICE, 1, 0, EN_K3, LK_GLO, "GLO > DEVICE > LIGHTS: KEYS"},
        };
        for (k = 0; k < sizeof C / sizeof C[0]; k++) {
            fresh();
            song.sel = C[k].trk;
            go_home(); frames(2);
            if (C[k].ct)
                nav_go(C[k].ct, C[k].pg);
            frames(40);
            ui.idle_t0 = fm1_ms;
            turn(C[k].role, 1);
            if (!lst_up(C[k].kind))
                turn(C[k].role, -1);                     /* (at the end of a list: the other way) */
            ok = lst_up(C[k].kind);
            sheet();
            lst_gone();
            snprintf(b, sizeof b, "list: %s shows the big list", C[k].what);
            check(ok, b);
        }
        /* not a list: a number (BPM), a two-way setting (SAVER), the MIDI channel numbers */
        fresh();
        nav_go(CT_GLOBAL, 0); frames(40);
        turn(EN_K1, 1);
        ok = !lst_on();
        nav_go(CT_MIDI, 0); frames(40);
        turn(EN_K1, 1);
        ok &= !lst_on();
        nav_go(CT_DEVICE, 0); frames(40);
        turn(EN_K3, 1);
        ok &= !lst_on();
        check(ok, "list: none for a number (BPM), a MIDI channel (CH1) or a setting of two (SAVER)");
        go_home(); frames(2);
    }
}

/* ---- the contact sheets: every overlay (DIR/w16-sheet-ov-NN.ppm) */
static void t_sheet_ov(void)
{
    static const struct { const char *a, *b; uint8_t k, did; } M[] = {
        {"VOICE 1", " CLEARED", 0, 1}, {"VOICE 2", " RESET", 1, 1}, {"DRUMS", " CLEARED", 3, 1}, {"PADS", " CLEARED", OV_MIX, 1},
        {"808", " LOADED", 3, 1}, {"INIT", " LOADED", 2, 1}, {"VOICE 2", " BACK", 1 | OV_REDO, 0},
        {"DRUMS", " REDONE", 3 | OV_UNDO, 0}, {"KIT", " BACK", 3 | OV_REDO, 0}, {"MAPPING", " BACK", OV_MIX | OV_REDO, 0},
        {"VOICE 3", " PROG 5", 2, 0}, {"STEP", " ERASED", 0, 0}, {"3", " STEPS ERASED", 1, 0},
        {"LOCK OFF: ", "CUTOFF", 0, 0}, {"3", " LOCKS OFF", 3, 0}, {"PAGE LOCKS", " CLEARED", 2, 0},
        {"STEP EXTRAS", " CLEARED", 3, 0}, {"LOCKS, NUDGE, COND", " CLEARED", 0, 0}, {"CELL", " CLEARED", 0, 0}, {"LFO 1:", " MAPPINGS OFF", 1, 0},
        {"ERASED", "", 0, 0}, {"CRUSH", " ERASED", OV_MIX, 0}, {"32", " STEPS", 0, 0}, {"CLONED: STEPS ", "32", 1, 0},
        {"DOUBLED:", " SOME LOCKS LEFT OUT", 2, 0}, {"PATTERN", " +1 SEMITONE", 0, 0}, {"PATTERN A", " LOADED", OV_MIX, 0},
        {"PATTERN B", " STORED", OV_MIX, 0}, {"COPIED", " TO SPARE", OV_MIX, 0}, {"SWITCHED", " TO SPARE", OV_MIX, 0},
        {"NEW PROJECT", " STARTED", OV_RED, 0}, {"NEW,", " OLD ONE IS YOUR SPARE", OV_MIX, 0},
        {"NEW,", " NOT SAVED YET", OV_MIX, 0}, {"KIT SAVED:", " MY KIT 2", 3, 0}, {"ERASED ", "MY KIT 2", OV_RED, 0},
        {"SAVED ", "U07", 0, 0}, {"ERASED ", "U07", OV_RED, 0}, {"SAVED", " (RAM)", 1, 0}, {"LEARN", " CLEARED", OV_RED, 0},
    };
    uint32_t i;
    char b[48];
    fresh();
    for (i = 0; i < sizeof M / sizeof M[0]; i++) {
        ui.idle_t0 = fm1_ms;                           /* (no screensaver: it would take the overlay away) */
        if (M[i].did)
            did_say(M[i].a, M[i].b, M[i].k);
        else
            work_say(M[i].a, M[i].b, M[i].k);
        frame();
        snprintf(b, sizeof b, "w16-sheet-ov-%02u", i);
        ppm(b);
        while (ui.ov_t) frame();
    }
    check(1, "(the overlays' contact sheet: DIR/w16-sheet-ov-*.ppm)");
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
    frames(4);
    t_keep();
    t_overlay();
    t_sheet_ov();
    t_lists();
    printf("w16: %s (%d failed)\n", fails ? "FAILED" : "all ok", fails);
    return fails;
}
