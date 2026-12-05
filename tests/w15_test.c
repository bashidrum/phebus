/* SPDX-License-Identifier: GPL-3.0-only */
/* The changes of 28 Nov 2026 to the arp, the starting state and the sequencer (the real UI and sequencer on the
 * ui_pages_test harness):
 *   arp      a recorded arp is one note a step (a POLY voice too), hand-played chords still stack; OCT is RANGE +0..+3;
 *            MODE ORD plays the keys in the order pressed
 * Exit status: the number of failed checks. Run: build/host/w15_test DIR (screens as DIR/w15-*.ppm). */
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
#ifndef W15_REF
    stl.len = PAT_LEN_DEF;
#endif
    persist_boot();
    autosave_resume();
}
static void settle(void) { uint32_t i; for (i = 0; i < 8u; i++) frame(); transport_req = 0; song.playing = 0; }

#ifndef W15_REF
static uint32_t bar_blocks(void) { return 4u * (uint32_t)(BEAT_U / (uint32_t)song.g[G_BPM] / CTL); }
static void blocks(uint32_t nb)                      /* audio blocks, a UI frame every 22 (as frame()) */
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
static uint32_t most_notes(const track_t *t)          /* the most notes in one step of t */
{
    uint32_t i, m = 0;
    for (i = 0; i < trk_len(t); i++)
        if (t->step[i].time == ST_NOTE && t->step[i].n > m)
            m = t->step[i].n;
    return m;
}
static uint32_t steps_with_notes(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < trk_len(t); i++)
        n += t->step[i].time == ST_NOTE && t->step[i].n;
    return n;
}

/* ---- 1. the arp ---- */
static void t_arp(void)
{
    static const uint32_t K3 = (1u << 7) | (1u << 11) | (1u << 14);   /* three white keys: a chord */
    uint32_t i, ti, n0, ok;
    char val[16];
    const char *unit;
    track_t *t;
    /* (i) recorded on a POLY voice, 4 bars of ARP UP over a 16-step pattern (it passes every step four times) */
    for (ti = 0; ti < NPART; ti++) {
        fresh();
        song.sel = (uint8_t)ti;
        t = &trk[ti];
        t->p[P_VOICE] = V_POLY;
        t->p[P_SLEN] = 16;
        t->p[P_AMODE] = 1;
        t->p[P_AOCT] = 2;
        go_home(); frames(2);
        tap(B_PLAY); blocks(bar_blocks() / 2u);
        tap(B_REC); frames(2);
        fm1_in.notes |= K3; frames(1);
        blocks(4u * bar_blocks());
        fm1_in.notes &= ~K3; frames(2);
        tap(B_REC); frames(2); tap(B_PLAY); frames(30);
        t->p[P_AMODE] = 0;
        printf("w15: voice %u: %u steps hold notes, the most in one step %u\n", ti + 1u, steps_with_notes(t), most_notes(t));
        check(steps_with_notes(t) >= 12u && most_notes(t) == 1u,
              "arp: 4 bars recorded on a POLY voice: at most one arp note a step (the latest), every step written");
    }
    /* the same at RATE 1/32 (two arp notes a step): still one, the later one */
    fresh();
    t = &trk[0];
    t->p[P_VOICE] = V_POLY, t->p[P_SLEN] = 16, t->p[P_AMODE] = 1, t->p[P_ARATE] = 3;
    tap(B_PLAY); blocks(bar_blocks() / 2u);
    tap(B_REC); frames(2);
    fm1_in.notes |= K3; frames(1);
    blocks(2u * bar_blocks());
    fm1_in.notes &= ~K3; frames(2);
    tap(B_REC); frames(2); tap(B_PLAY); frames(30);
    t->p[P_AMODE] = 0, t->p[P_ARATE] = 2;
    check(most_notes(t) == 1u && steps_with_notes(t) >= 12u, "arp: RATE 1/32 recorded: still one note a step");
    /* played by hand (no arp): a chord still stacks into its step, as before */
    fresh();
    t = &trk[0];
    t->p[P_VOICE] = V_POLY, t->p[P_SLEN] = 16;
    tap(B_PLAY); blocks(bar_blocks() / 2u);
    tap(B_REC); frames(2);
    fm1_in.notes |= K3; frames(3);
    fm1_in.notes &= ~K3; frames(2);
    blocks(bar_blocks() / 4u);
    tap(B_REC); frames(2); tap(B_PLAY); frames(30);
    check(most_notes(t) == 3u, "arp off: a chord played by hand still records as a chord in its step");
    /* (ii) OCT shows as a range: RANGE +0 .. +3, stored 1 .. 4 as before */
    ok = !strcmp(TP[P_AOCT].label, "RANGE") && TP[P_AOCT].min == 1 && TP[P_AOCT].max == 4 && TP[P_AOCT].def == 1;
    for (i = 1; i <= 4u; i++) {
        char want[4] = {'+', (char)('0' + i - 1u), 0, 0};
        param_format(&TP[P_AOCT], (int32_t)i, val, &unit);
        ok &= !strcmp(val, want) && !*unit;
    }
    check(ok, "arp: RANGE shows +0, +1, +2, +3 (stored 1 .. 4: old projects mean the same)");
    /* (iii) MODE ORD: the order pressed (G, C, E), never sorted; UP sorts unless ARP 2's ORD is PLAY */
    fresh();
    t = &trk[0];
    t->nheld = 3, t->held[0] = 67, t->held[1] = 60, t->held[2] = 64;
    for (i = 0; i < 3u; i++)
        held_key[0][i] = 0, held_dt[0][i] = 0;
    t->p[P_AOCT] = 1;
    t->p[P_AMODE] = 5, t->p[P_AORDER] = 0, t->arp_idx = 0xFFFFFFFFu;
    n0 = arp_next(t);
    ok = n0 == 67u && arp_next(t) == 60u && arp_next(t) == 64u && arp_next(t) == 67u;
    check(ok, "arp: MODE ORD plays G C E as pressed (ARP 2 ORD on NOTE)");
    t->p[P_AMODE] = 1, t->arp_idx = 0xFFFFFFFFu;
    ok = arp_next(t) == 60u && arp_next(t) == 64u && arp_next(t) == 67u;
    t->p[P_AORDER] = 1, t->arp_idx = 0xFFFFFFFFu;
    ok &= arp_next(t) == 67u && arp_next(t) == 60u && arp_next(t) == 64u;
    t->p[P_AMODE] = 2, t->p[P_AORDER] = 1, t->arp_idx = 0xFFFFFFFFu;
    ok &= arp_next(t) == 64u && arp_next(t) == 60u && arp_next(t) == 67u;
    check(ok, "arp: UP sorts low to high; ARP 2 ORD PLAY: UP / DN walk the order pressed");
    t->p[P_AMODE] = 5, t->p[P_AOCT] = 2, t->p[P_AORDER] = 0, t->arp_idx = 0xFFFFFFFFu;
    ok = arp_next(t) == 67u && arp_next(t) == 60u && arp_next(t) == 64u && arp_next(t) == 79u && arp_next(t) == 72u;
    check(ok, "arp: ORD with RANGE +1: the order pressed, then an octave up");
    t->nheld = 0, t->p[P_AMODE] = 0, t->p[P_AOCT] = 1;
    /* the ARP page: its picture and RANGE */
    t->p[P_AMODE] = 5, t->p[P_AOCT] = 3;
    chain_goto(FAM_ARP, "ARP");
    frames(3);
    ppm("w15-1-arp");
    t->p[P_AMODE] = 0, t->p[P_AOCT] = 1;
}


/* ---- 2. the starting state: voice 1 chords (JUNO poly), voice 2 bass (ACID mono, -12, open), voice 3 lead (JUNO poly), dry,
 * 4-bar patterns ---- */
static int load_blob(const char *path)               /* a project file, as a project loads (project_apply) */
{
    static project_t blob;
    proj_core_t *q = (proj_core_t *)(void *)proj_tmp.raw;
    FILE *f = fopen(path, "rb");
    size_t n;
    if (!f)
        return 0;
    n = fread(&blob, 1, sizeof blob, f);
    fclose(f);
    if (n != sizeof blob)
        return 0;
    memcpy(proj_tmp.raw, &blob, sizeof blob);
    if (!proj_import(q, proj_tmp.raw, (int)sizeof blob, PROJ_V7_TMP))
        return 0;
    proj_kit_take(proj_tmp.raw, (int)sizeof blob, q);
    project_apply(q);
    return 1;
}
static void t_start(void)
{
    uint32_t i, ok = 1;
    power_cycle();                                     /* (a fresh FM-1: nothing in flash) */
    check(plain_defaults(), "first run: JUNO chords (poly), ACID bass (mono, -12, CUTOFF 100, RESO 0), JUNO lead (poly), dry");
    for (i = 0; i < NTRK; i++)
        ok &= trk[i].p[P_SLEN] == 64;
    check(ok && stl.len == 64u, "first run: every voice, the drums and the STUTTER lane 64 steps (4 bars)");
    for (i = 0; i < NPART; i++)
        trk[i].p[P_REV] = 40, trk[i].p[P_CHORD] = 3, trk[i].p[P_AMODE] = 2, trk[i].p[P_SLEN] = 16, trk[i].p[P_SSWING] = 30;
    stl.len = 16;
    project_new();
    frames(2);
    ok = plain_defaults() && stl.len == 64u && !song.g[G_SWING];
    for (i = 0; i < NTRK; i++)
        ok &= trk[i].p[P_SLEN] == 64 && !trk[i].p[P_SSWING];
    check(ok, "NEW: the same dry start, no chord, no arp, no swing, 4 bars everywhere");
    /* HOME and the GRID at 4 bars */
    go_home(); frames(3);
    ppm("w15-2-home");
    song.sel = 1; go_home(); frames(3);
    ppm("w15-2-home-v2");
    song.sel = 0; go_home(); frames(2);
    /* a project saved by 1.0.2 (tests/w15_ref/v102.fun8, by tests/w15_ref.sh) loads as it was: its sounds, its 16 steps */
    ok = load_blob("tests/w15_ref/v102.fun8");
    frames(2);
    ok = ok && trk[0].eng_req == ENGI_ACID && trk[1].eng_req == ENGI_JUNO && trk[2].eng_req == ENGI_PRISM &&
         trk[0].p[P_VOICE] == V_LEGATO && trk[0].p[P_TRANS] == -12 && trk[0].p[P_FCUT] == 45 && trk[0].p[P_FRES] == 45 &&
         trk[1].p[P_VOICE] == V_POLY && trk[1].p[P_REV] == 33 && song.g[G_BPM] == 97 && stl.len == 16u &&
         trk[0].step[0].n == 1 && trk[1].step[4].n == 3 && trk[2].step[8].note[0] == 72 && dt_has(0, 0) && dt_has(12, 2);
    for (i = 0; i < NTRK; i++)
        ok &= trk[i].p[P_SLEN] == 16;
    check(ok, "a project saved by 1.0.2 loads unchanged: ACID / JUNO / PLAITS as saved, 16 steps, its steps and sends");
    project_new();
    frames(2);
}

/* ---- 3. INIT is dry: loading an INIT preset leaves no send and every FX slot off; the other factory presets as before;
 * SAVE > TOOLS > INIT loads the engine's INIT ---- */
static void make_wet(track_t *t)
{
    t->p[P_REV] = 50, t->p[P_DLY] = 40, t->p[P_CHOR] = 30, t->p[P_DIST] = 20;
    xs_defaults(t->p, 0, XT_DELAY);
    xs_defaults(t->p, 1, XT_REVERB);
}
static int is_dry(const track_t *t)
{
    uint32_t k;
    int ok = !t->p[P_REV] && !t->p[P_DLY] && !t->p[P_CHOR] && !t->p[P_DIST];
    for (k = 0; k < NXSLOT; k++)
        ok &= t->p[P_XS(k, 0)] == XT_OFF;
    return ok;
}
static void t_init_dry(void)
{
    static const uint8_t ENG[4] = {ENGI_ACID, ENGI_JUNO, ENGI_ELEM, ENGI_PRISM};
    uint32_t i, k, ok = 1, wet = 0, pg;
    track_t *t = &trk[0];
    fresh();
    for (i = 0; i < 4u; i++) {
        const engine_t *e = ENGINES[ENG[i]];
        uint32_t pi = eng_init_preset(ENG[i]);
        set_engine_of(t, ENG[i]);
        make_wet(t);
        apply_preset_to(t, pi);
        ok &= !strncmp(e->presets[pi].name, "INIT ", 5) && is_dry(t);
        for (k = 0; k < e->npresets; k++) {              /* the others: as their own sends say (some wet) */
            if (!strncmp(e->presets[k].name, "INIT ", 5))
                continue;
            make_wet(t);
            apply_preset_to(t, k);
            wet += !is_dry(t);
        }
    }
    check(ok, "INIT ACID, INIT JUNO, INIT ELEMNT, INIT PLAITS load dry: every send 0, every FX slot off");
    check(wet > 20u, "the other factory presets load with their own sends (wet), as before");
    /* SAVE > TOOLS > INIT: the engine's INIT, dry (it was the first factory preset) */
    for (i = 0; i < 4u; i++) {
        set_engine_of(t, ENG[i]);
        apply_preset_to(t, (eng_init_preset(ENG[i]) + 1u) % ENGINES[ENG[i]]->npresets);   /* (another preset loaded) */
        make_wet(t);
        song.sel = 0;
        for (pg = 0; pg < NPAGES && strcmp(PAGES[pg].title, "TOOLS"); pg++)
            ;
        go_home(); page_go(pg); frames(16);
        {
            uint32_t p0 = t->preset;
            int16_t rev = t->p[P_REV];
            encs[panel.enc[EN_K2]] = 1; frame();
            ok = !ui.ask && !strcmp(ui.msg, "INIT LOADED. UNDO: SAVE -");   /* (28 Nov 2026: at once, undone) */
            ok &= t->eng_req == ENG[i] && t->preset == eng_init_preset(ENG[i]) && is_dry(t);
            encs[panel.enc[EN_K2]] = 1; frame(); frames(2);  /* (the knob's next click: the same INIT, the same undo) */
            press(B_SAVE); frames(2); press(B_OCTDN); release(B_OCTDN); frames(2); release(B_SAVE); frames(2);
            ok &= !strcmp(ui.msg, "VOICE 1 BACK") && t->preset == p0 && t->p[P_REV] == rev && t->eng_req == ENG[i];
            press(B_SAVE); frames(2); press(B_OCTUP); release(B_OCTUP); frames(2); release(B_SAVE); frames(2);
            ok &= t->preset == eng_init_preset(ENG[i]) && is_dry(t);
        }
        if (i == 0u)
            check(ok, "SAVE > TOOLS > INIT on ACID: INIT ACID, dry, at once; SAVE + OCT- the sound before (two clicks: one undo); OCT+ again");
        else if (i == 3u)
            check(ok, "SAVE > TOOLS > INIT on PLAITS: INIT PLAITS, dry");
        else
            check(ok, i == 1u ? "SAVE > TOOLS > INIT on JUNO: INIT JUNO, dry" : "SAVE > TOOLS > INIT on ELEMENTS: INIT ELEMNT, dry");
    }
    go_home(); frames(2);
}

/* ---- 4. (Ben, 28 Nov 2026, 20:51: "It should only check if I want to do something, if it can't be undone with undo") hold
 * EDIT + OCT-: VOICE n CLEARED at once (the steps); OCT- again, EDIT still held: VOICE n RESET at once (the sound too, back to
 * the voice's start); a third press: nothing more. No question, no ring. One SAVE + OCT- brings the steps AND the sound back
 * as they were before the first press; SAVE + OCT+ does it again ---- */
static void some_steps(track_t *t)
{
    uint32_t i;
    for (i = 0; i < 16u; i += 4u)
        t->step[i].n = 1, t->step[i].time = ST_NOTE, t->step[i].note[0] = (uint8_t)(48 + i);
}
static void octdn(void) { press(B_OCTDN); frames(1); release(B_OCTDN); frames(2); }
static void edit_octdn(void) { press(B_EDIT); frames(2); octdn(); release(B_EDIT); frames(2); }
static void save_octdn(void) { press(B_SAVE); frames(2); press(B_OCTDN); release(B_OCTDN); frames(2); release(B_SAVE); frames(2); }
static void save_octup(void) { press(B_SAVE); frames(2); press(B_OCTUP); release(B_OCTUP); frames(2); release(B_SAVE); frames(2); }
static int said(const char *m) { int r = ui.msg_t && !strcmp(ui.msg, m); if (!r) printf("w15:   bar \"%s\" (%u), not \"%s\"\n", ui.msg, ui.msg_t, m); return r; }
static void t_reset(void)
{
    static track_t before;
    static mxt_t mxb;
    uint32_t ti, ok, i;
    char m[32];
    for (ti = 0; ti < NPART; ti++) {
        track_t *t = &trk[ti];
        fresh();
        song.sel = (uint8_t)ti;
        go_home(); frames(2);
        set_engine_of(t, ENGI_ELEM);                      /* a sound of its own: another engine, a preset, wet, an arp */
        apply_preset_to(t, 2);
        t->p[P_REV] = 60, t->p[P_AMODE] = 1, t->p[P_CHORD] = 2, t->p[P_LEVEL] = 90, t->p[P_FCUT] = 30, t->p[P_SLEN] = 32;
        mx_set(ti, 0, 4, 20);
        some_steps(t);
        frames(4);
        before = *t, mxb = mxt[ti];
        press(B_EDIT); frames(2); octdn();
        snprintf(m, sizeof m, "VOICE %u CLEARED. UNDO: SAVE -", ti + 1u);
        ok = !ui.ask && !ui.hold_kind && said(m) && steps_with_notes(t) == 0u && t->eng_req == ENGI_ELEM && t->p[P_REV] == 60;
        if (ti == 0u) { ui.force = 1; frame(); ppm("w15-4-cleared"); }
        check(ok, "EDIT + OCT-: the steps cleared at once, no question; the bar says VOICE n CLEARED. UNDO: SAVE -");
        octdn();
        snprintf(m, sizeof m, "VOICE %u RESET. UNDO: SAVE -", ti + 1u);
        ok = !ui.ask && said(m);
        if (ti == 0u) { ui.force = 1; frame(); ppm("w15-4-reset"); }
        octdn();
        ok &= !ui.ask && t->eng_req == TRK_DEF[ti][0];
        release(B_EDIT); frames(2);
        check(ok, "... OCT- again, EDIT still held: VOICE n RESET at once; a third press: nothing more");
        ok = !ui.ask && steps_with_notes(t) == 0u && t->eng_req == TRK_DEF[ti][0] && t->preset == TRK_DEF[ti][1] &&
             is_dry(t) && !t->p[P_AMODE] && !t->p[P_CHORD] && t->p[P_VOICE] == (ti == 1u ? V_MONO : V_POLY) &&
             t->p[P_TRANS] == (ti == 1u ? -12 : 0) && !mx_get(ti, 0, 4) &&
             t->p[P_FCUT] == (ti == 1u ? 100 : 127) && t->p[P_LEVEL] == 90 && t->p[P_SLEN] == 32;
        check(ok, ti == 0u ? "RESET VOICE 1: steps gone, INIT JUNO poly, dry, no arp, no chord; LEVEL and STEPS kept"
                  : ti == 1u ? "RESET VOICE 2: steps gone, INIT ACID MONO -12 CUTOFF 100, dry; LEVEL and STEPS kept"
                             : "RESET VOICE 3: steps gone, INIT JUNO poly, dry; LEVEL and STEPS kept");
        frames(4);
        save_octdn();
        snprintf(m, sizeof m, "VOICE %u BACK", ti + 1u);
        ok = said(m) && steps_with_notes(t) == 4u && t->eng_req == ENGI_ELEM && t->preset == before.preset && t->p[P_REV] == 60 &&
             t->p[P_AMODE] == 1 && t->p[P_CHORD] == 2 && t->p[P_FCUT] == 30 && mx_get(ti, 0, 4) == 20 &&
             !memcmp(&mxt[ti], &mxb, __builtin_offsetof(mxt_t, l2ph)) && !memcmp(t->step, before.step, sizeof t->step) &&
             !memcmp(t->lock, before.lock, sizeof t->lock);
        for (i = 0; i < P_COUNT; i++)
            if (t->p[i] != before.p[i]) { printf("w15:   p[%u] %s %d, was %d\n", i, TP[i].label ? TP[i].label : "?", t->p[i], before.p[i]); ok = 0; }
        check(ok, "CLEAR then RESET, then ONE SAVE + OCT-: the steps and the whole sound as before the first press (VOICE n BACK)");
        frames(10);
        save_octup();
        snprintf(m, sizeof m, "VOICE %u REDONE", ti + 1u);
        check(said(m) && steps_with_notes(t) == 0u && t->eng_req == TRK_DEF[ti][0] && is_dry(t), "... SAVE + OCT+: the reset again (VOICE n REDONE)");
    }
    /* CLEAR only (OCT- once, EDIT let go): the sound stays; undo brings the steps back; EDIT + OCT- again (EDIT let go in
     * between): a new first press, nothing to clear, nothing reset */
    fresh();
    some_steps(&trk[0]);
    set_engine_of(&trk[0], ENGI_PRISM);
    edit_octdn();
    check(steps_with_notes(&trk[0]) == 0u && trk[0].eng_req == ENGI_PRISM, "CLEAR VOICE 1 (OCT- once): the steps go at once, the sound stays");
    edit_octdn();
    check(said("NOTHING TO CLEAR") && trk[0].eng_req == ENGI_PRISM, "EDIT let go, EDIT + OCT- again: a first press again (NOTHING TO CLEAR), the sound stays");
    save_octdn();
    check(steps_with_notes(&trk[0]) == 4u && said("VOICE 1 BACK"), "... SAVE + OCT-: the cleared steps back (NOTHING TO CLEAR left the undo alone)");
    save_octdn();
    check(said("NOTHING TO UNDO") && steps_with_notes(&trk[0]) == 4u, "... SAVE + OCT- again: NOTHING TO UNDO (one step)");
    /* an empty voice: OCT- then OCT- again resets the sound, and the undo brings that sound back */
    fresh();
    set_engine_of(&trk[0], ENGI_PRISM);
    press(B_EDIT); frames(2); octdn(); ok = said("NOTHING TO CLEAR"); octdn(); release(B_EDIT); frames(2);
    ok &= said("VOICE 1 RESET. UNDO: SAVE -") && trk[0].eng_req == TRK_DEF[0][0];
    save_octdn();
    check(ok && trk[0].eng_req == ENGI_PRISM, "an empty voice: NOTHING TO CLEAR, OCT- again RESET; SAVE + OCT-: its sound back");
    /* the drums: CLEAR only, at once */
    fresh();
    song.sel = TRK_DRUM; go_home(); frames(2);
    dt_set(0, 0, 100);
    press(B_EDIT); frames(2); octdn();
    ok = !ui.ask && said("DRUMS CLEARED. UNDO: SAVE -") && !dt_has(0, 0);
    octdn();
    ok &= !ui.ask && pkit.base == DRUM_DEFAULT_KIT;
    release(B_EDIT); frames(2);
    check(ok && !dt_has(0, 0) && pkit.base == DRUM_DEFAULT_KIT, "the drums: DRUMS CLEARED at once; OCT- again: nothing (no reset of the kit)");
    save_octdn();
    check(dt_has(0, 0) && said("DRUMS BACK"), "... SAVE + OCT-: the hits back (DRUMS BACK)");
    song.sel = 0; go_home(); frames(2);
}

/* ---- 4b. (28 Nov 2026, 20:51) at once, one undo: a second undoable action replaces the first, whichever store it is (the
 * kit, a voice's steps and sound, the lane's pads); PRESETS turned on a synth voice is undone (one turn, one undo); SAVE >
 * KITS LOAD at once; the bar's words for each (w15-undo-*.ppm, the sheet) ---- */
static void shot(const char *n) { char b[64]; snprintf(b, sizeof b, "w15-undo-%s", n); ui.force = 1; frame(); ppm(b); }
static void t_atonce(void)
{
    track_t *t = &trk[0];
    uint32_t ok, k, pos0, total;
    int16_t rev;
    /* the voice cleared, then a whole kit loaded over a changed one: SAVE + OCT- takes back the kit (the last), not the voice */
    fresh();
    some_steps(t);
    press(B_EDIT); frames(2); octdn(); shot("voice-cleared"); octdn(); shot("voice-reset"); release(B_EDIT); frames(2);
    save_octdn(); shot("voice-back");
    save_octup(); shot("voice-redone");
    save_octdn();
    check(steps_with_notes(t) == 4u, "(voice 1's steps back)");
    press(B_EDIT); frames(2); octdn(); release(B_EDIT); frames(2);
    song.sel = TRK_DRUM; go_home(); frames(4);
    drum_param_set(DSP_S0 + DS_DECAY, 20); frames(2);
    ok = kit_changed();
    frames(40); encs[panel.enc[EN_PRESET]] = 1; frame();
    ok &= !ui.ask && !kit_changed() && strstr(ui.msg, " LOADED. UNDO: SAVE -") != 0;
    shot("kit-loaded");
    save_octdn(); shot("kit-back");
    ok &= said("KIT BACK") && kit_changed() && steps_with_notes(t) == 0u;
    save_octdn();
    ok &= said("NOTHING TO UNDO") && steps_with_notes(t) == 0u;
    shot("nothing");
    check(ok, "voice 1 cleared, then a kit loaded over a changed one at once: SAVE + OCT- brings the kit back (the last), voice 1 stays cleared; again: NOTHING TO UNDO");
    /* the other way round: a kit loaded, then the voice cleared: the undo is the voice's */
    song.sel = TRK_DRUM; go_home(); frames(40);
    encs[panel.enc[EN_PRESET]] = 1; frame(); frames(2);
    k = pkit.base;
    song.sel = 0; go_home(); frames(2);
    some_steps(t);
    press(B_SEQ); frames(2); octdn(); release(B_SEQ); frames(2);
    ok = said("VOICE 1 CLEARED. UNDO: SAVE -") && steps_with_notes(t) == 0u;
    save_octdn();
    ok &= said("VOICE 1 BACK") && steps_with_notes(t) == 4u && pkit.base == k;
    check(ok, "a kit loaded, then SEQ + OCT- on voice 1: SAVE + OCT- brings voice 1's steps back, the kit stays");
    /* the lane's pads cleared, then voice 1 cleared: the undo is voice 1's, the pads stay cleared */
    memset(&stl, 0, sizeof stl); stl.len = 16; stl.act = 1;
    stl.ev[0].fx = (uint8_t)(PF_CRUSH + 1u); stl.ev[0].st = 0; stl.ev[0].len = 4;
    nav_go(CT_STUT, 0); frames(20);
    encs[panel.enc[EN_K3]] = 1; frame();
    ok = said("PADS CLEARED. UNDO: SAVE -") && !stl.ev[0].fx;
    shot("pads-cleared");
    save_octdn(); shot("pads-back");
    ok &= said("PADS BACK") && stl.ev[0].fx;
    frames(20); encs[panel.enc[EN_K3]] = 1; frame(); frames(2);   /* (the knobs quiet a moment after a layer) */
    press(B_EDIT); frames(2); octdn(); release(B_EDIT); frames(2);
    save_octdn();
    ok &= said("VOICE 1 BACK") && steps_with_notes(t) == 4u && !stl.ev[0].fx;
    check(ok, "pads cleared (undo: PADS BACK), cleared again, then voice 1 cleared: SAVE + OCT- brings voice 1 back, the pads stay cleared");
    go_home(); frames(2);
    /* PRESETS on a synth voice: one turn, one undo, back to the sound before it (an edited sound is never lost to a careless
     * turn); a pause, an edit, another turn: its own undo, back to the edited sound of that moment */
    fresh();
    t->p[P_REV] = 77, rev = 77;
    pos0 = preset_pos(&total);
    encs[panel.enc[EN_PRESET]] = 1; frame(); encs[panel.enc[EN_PRESET]] = 1; frame(); encs[panel.enc[EN_PRESET]] = 1; frame();
    ok = preset_pos(&total) != pos0 && !ui.ask;
    save_octdn();
    ok &= said("VOICE 1 BACK") && t->p[P_REV] == rev && preset_pos(&total) == pos0;
    check(ok, "PRESETS turned three clicks over an edited sound: SAVE + OCT- brings the edited sound back (one turn, one undo)");
    save_octup();
    frames(60);
    t->p[P_REV] = 50;
    encs[panel.enc[EN_PRESET]] = 1; frame();
    save_octdn();
    check(t->p[P_REV] == 50, "... a pause, an edit (REV 50), another turn: SAVE + OCT- brings that edited sound back");
    /* SAVE > KITS: LOAD at once over a changed kit; the knob's next click: nothing more; SAVE + OCT-: the changed kit back */
    fresh();
    song.sel = TRK_DRUM; go_home(); frames(4);
    ukit_do(UKOP_SAVE, 0); frames(2);
    drum_param_set(DSP_S0 + DS_DECAY, 20); frames(2);
    go_home(); frames(40); tap(B_SAVE); tap(B_SAVE); frames(40);
    ok = cur_cat() == CT_KITS && kit_changed();
    ukit_sel = 0;
    encs[panel.enc[EN_K2]] = 1; frame();
    ok &= !ui.ask && !kit_changed() && strstr(ui.msg, " LOADED. UNDO: SAVE -") != 0;
    shot("ukit-loaded");
    frames(2); encs[panel.enc[EN_K2]] = 1; frame(); frames(2);
    save_octdn();
    ok &= said("KIT BACK") && kit_changed();
    check(ok, "SAVE > KITS: LOAD over a changed kit at once (MY KIT 1 LOADED. UNDO: SAVE -), the next click nothing more; SAVE + OCT-: the changed kit back");
    /* what still asks: ERASE a user kit (flash), the hold screen as before */
    frames(20); encs[panel.enc[EN_K3]] = 1; frame();
    ok = ui.ask == ASK_UKIT && !strncmp(ui.msg, "HOLD SAVE TO ERASE ", 19);
    shot("ukit-erase-asks");
    ask_drop(); frames(2);
    check(ok, "SAVE > KITS: ERASE (flash, no undo) still asks: HOLD SAVE TO ERASE ...");
    /* the SAVE > TOOLS and USER messages (the sheet) */
    song.sel = 0; go_home(); frames(2);
    some_steps(t);
    for (k = 0; k < NPAGES && strcmp(PAGES[k].title, "TOOLS"); k++)
        ;
    page_go(k); frames(16);
    encs[panel.enc[EN_K1]] = 1; frame(); shot("tools-clear");
    frames(40); encs[panel.enc[EN_K2]] = 1; frame(); shot("tools-init");
    for (k = 0; k < NPAGES && strcmp(PAGES[k].title, "USER"); k++)
        ;
    page_go(k); frames(40);
    did_say("U01", " LOADED", OV_SEL()); shot("user-loaded");               /* (the stub has no presets: the words as up_ui says them) */
    song.sel = TRK_DRUM; go_home(); frames(4);
    dt_set(0, 0, 100);
    press(B_EDIT); frames(2); octdn(); shot("drums-cleared"); release(B_EDIT); frames(2);
    save_octdn(); shot("drums-back");
    song.sel = 0; go_home(); frames(2);
}

/* ---- 5. NEW: the spare empty, the old one saved as the spare first; the spare used, this one erased for good ---- */
typedef struct { int n[5]; uint8_t b[5][7936]; } five_t;
static five_t *fz;
static void five(int b, five_t *f)                   /* the five objects of the live (b 0) or the bank (b 1) as flash has them */
{
    uint32_t i;
    for (i = 0; i < 5u; i++)
        f->n[i] = st_load((b ? OBJ_BPRJ0 : OBJ_PRJ0) + i, f->b[i], sizeof f->b[i]);
}
static int five_eq(const five_t *a, const five_t *b)
{
    uint32_t i;
    for (i = 0; i < 5u; i++)
        if ((a->n[i] > 0 ? a->n[i] : 0) != (b->n[i] > 0 ? b->n[i] : 0) || (a->n[i] > 0 && memcmp(a->b[i], b->b[i], (uint32_t)a->n[i])))
            return 0;
    return 1;
}
static project_t live_now(void) { project_t p; proj_capture(&p); return p; }
static void my_project(void)                         /* a project of its own: steps, a sound, patterns A and C stored */
{
    uint32_t i;
    song.g[G_BPM] = 111;
    for (i = 0; i < 16u; i += 3u)
        trk[1].step[i].n = 1, trk[1].step[i].time = ST_NOTE, trk[1].step[i].note[0] = (uint8_t)(40 + i);
    dt_set(4, 2, 100);
    trk[0].p[P_REV] = 44;
    section_store(0);
    trk[2].step[5].n = 1, trk[2].step[5].time = ST_NOTE, trk[2].step[5].note[0] = 70;
    section_store(2);
    settle();
    persist_flush_now();
}
static void project_page(void)
{
    go_home(); frames(2); tap(B_SAVE); frames(40);
}
static int bank_full(uint32_t *np)
{
    int32_t b;
    char k[9];
    bank_s.known = 0;
    return bank_summary(np, &b, k);
}
static void t_new(void)
{
    static five_t l_old, b_empty, l_new;
    project_t old, x;
    uint32_t np = 0, ok, k, nops = 0, okc = 1, kept = 0, left = 0;
    memset(nor, 0xFF, sizeof nor);                     /* a fresh FM-1: the bank empty */
    power_cycle();
    go_home(); frames(3);
    my_project();
    old = live_now();
    five(0, &l_old);
    five(1, &b_empty);
    check(!bank_full(&np), "NEW: the bank empty to start with");
    project_page();
    encs[panel.enc[EN_K4]] = 1; frames(3);
    check(ui.ask == ASK_BANK && !strcmp(ui.msg, "HOLD SAVE TO START NEW") && ask_q == Q_NEWSP && ask_keeps,
          "NEW, the spare empty: asks HOLD SAVE TO START NEW (a white ring: THIS ONE IS SAVED AS YOUR SPARE)");
    ui.force = 1; frame(); ppm("w15-5-new-kept-ask");
    press(B_SAVE); frames(40); ui.force = 1; frame(); ppm("w15-5-new-kept-ring"); frames(60); release(B_SAVE); frames(3);
    ok = !ui.ask && strstr(ui.msg, "NEW, OLD ONE IS YOUR SPARE") && bank_full(&np) && np == 2u && plain_defaults() &&
         !project_used(0) && !project_used(2) && song.g[G_BPM] == 90 && trk[1].p[P_SLEN] == 64 && !steps_with_notes(&trk[1]);
    check(ok, "NEW confirmed: the old project (A and C too) in the bank, the live one new (the dry start, 4 bars)");
    power_cycle();
    ok = bank_full(&np) && np == 2u && plain_defaults() && !project_used(0) && !project_used(2);
    check(ok, "... power off and on: the new one live, the old one in the bank");
    ok = bank_op(1) == 0;                              /* SWAP: the old one back, bit for bit */
    settle();
    x = live_now();
    ok &= !memcmp(&x, &old, sizeof x) && project_used(0) && project_used(2);
    check(ok, "... SWAP brings the old project back bit for bit, A and C with it");
    bank_op(1);                                        /* (back: the new one live, the old in the bank) */
    settle();
    /* the spare used: NEW asks, the hold screen says THIS ONE AND ITS PATTERNS WILL BE ERASED FOR GOOD; the spare untouched */
    five(1, &b_empty);
    project_page();
    encs[panel.enc[EN_K4]] = 1; frames(3);
    ok = ui.ask == ASK_BANK && !strcmp(ui.msg, "HOLD SAVE TO START NEW") && ask_q == Q_NEWER && !ask_keeps && strlen(ui.msg) <= 29u;
    ui.force = 1; frame(); ppm("w15-5-new-full-ask");
    press(B_SAVE); frames(40); ui.force = 1; frame(); ppm("w15-5-new-full-ring");
    {
        uint32_t y, n = 0;
        for (y = 20; y < 60; y++)
            for (k = 0; k < 240u; k++)
                n += swap16(screen[y * 240u + k]) == TE_RED;
        ok &= n > 300u;
    }
    frames(60); release(B_SAVE); frames(3);
    five(1, fz);
    ok &= five_eq(fz, &b_empty) && strstr(ui.msg, "NEW PROJECT STARTED") != 0;
    check(ok, "NEW, the spare used: HOLD SAVE TO START NEW (red; the hold screen THIS ONE AND ITS PATTERNS WILL BE ERASED FOR GOOD); the spare untouched");
    /* a power cut at every flash write of NEW + its keep: the old project is never lost (live whole, or whole in the bank) */
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    my_project();
    five(0, &l_old);
    {
        static uint32_t *sh;
        pid_t p;
        int st;
        if (!sh)
            sh = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
        p = fork();
        if (!p) { nor_ops = 0; sh[0] = bank_op(2) == 0 ? nor_ops : 0u; _exit(0); }
        waitpid(p, &st, 0);
        nops = sh[0];
    }
    for (k = 0; k <= nops; k++) {
        pid_t p = fork();
        int st;
        if (!p) {
            int r;
            five_t *f = malloc(sizeof *f);
            prog_left = (int32_t)k;
            (void)bank_op(2);
            prog_left = -1;
            power_cycle();
            five(1, f);
            r = five_eq(f, &l_old) ? 1 : 0;            /* the old one whole in the bank, */
            five(0, f);
            if (!r)
                r = five_eq(f, &l_old) ? 2 : 0;        /* or still whole live (the bank not yet committed) */
            _exit(r);
        }
        waitpid(p, &st, 0);
        if (!WIFEXITED(st) || !WEXITSTATUS(st))
            okc = 0;
        else if (WEXITSTATUS(st) == 1)
            kept++;
        else
            left++;
    }
    printf("w15: NEW with its keep: %u flash writes; cut at each: %u with the old one in the bank, %u with it still live\n",
           nops, kept, left);
    check(nops > 10u && okc && kept && left, "NEW: a power cut at any of its flash writes never loses the project being left");
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    go_home(); frames(3);
}

/* ---- 6. pages: black keys 1 to 4 pick bar 1 to 4 on the GRID and the drum screen, drawn as tiles; a page picked stays in view
 * (the playhead still shows); picking the playhead's page or leaving the screen follows again; OCT- / OCT+ still step ---- */
static void bkey(uint32_t i) { key(PUNCH_BLACK[i]); }
static uint32_t ph_page(const track_t *t) { return t->seq_idx % trk_len(t) / 16u; }
static void t_pages(void)
{
    uint32_t j, ok, saw_other, saw_ph, drum;
    for (drum = 0; drum < 2u; drum++) {
        track_t *t = drum ? TDRUM : &trk[0];
        const char *nm = drum ? "drum screen" : "GRID";
        char b[120];
        fresh();
        for (j = 0; j < 64u; j += 5u) {
            if (drum)
                dt_set(j, 0, 100);
            else
                trk[0].step[j].n = 1, trk[0].step[j].note[0] = 60, trk[0].step[j].time = ST_NOTE;
        }
        song.sel = drum ? TRK_DRUM : 0;
        go_home(); frames(2); tap(B_SEQ); frames(3);
        ok = on_drum_page() && kb_grid && sg_pages_live() && page_keys() == (1u << 1 | 1u << 3 | 1u << 5 | 1u << 8) &&
             !(keys_dead() & page_keys());
        snprintf(b, sizeof b, "%s, 4 bars: four page tiles drawn, black keys 1 to 4 live (lit), the others dark", nm);
        check(ok && led_lv[14u + 1u] >= LL_LIT && led_lv[14u + 3u] == LL_GLOW && led_lv[14u + 10u] == LL_OFF, b);
        ui.force = 1; frame(); ppm(drum ? "w15-6-drum-pages" : "w15-6-grid-pages");
        bkey(2);
        snprintf(b, sizeof b, "%s, stopped: black key 3 shows bar 3 (steps 33-48), lit", nm);
        check(sg_page() == 2u && sg_pin == 2u && led_lv[14u + 5u] >= LL_LIT, b);
        tap(B_PLAY);
        saw_other = saw_ph = 0;
        for (j = 0; j < 8u * 60u; j++) {               /* two bars at 120 */
            frame();
            saw_other |= sg_page() != 2u;
            saw_ph |= ph_page(t) == 2u;
            if (j == 40u) { ui.force = 1; frame(); ppm(drum ? "w15-6-drum-playing" : "w15-6-grid-playing"); }
        }
        snprintf(b, sizeof b, "%s, playing: bar 3 picked stays in view while the playhead goes through bars 1 and 2", nm);
        check(!saw_other && ph_page(t) != 2u, b);
        while (ph_page(t) != 2u) frame();
        frames(3); ui.force = 1; frame();
        ppm(drum ? "w15-6-drum-ph-in-view" : "w15-6-grid-ph-in-view");
        snprintf(b, sizeof b, "%s: the playhead shows as it passes through the bar in view", nm);
        check(sg_page() == 2u && cue_head_n == 4u && px_count(0, 25, 240, 3, C_BLACK) == 39u &&   /* (the screen's cues: the band's
                                                         * third dot, the bar that plays, underlined) */
              (drum || px_count(0, CUE_STAGE_Y, 240, CUE_STAGE_H, C_WHITE) > 0u), b);
        while (ph_page(t) == 2u) frame();
        frames(2);
        snprintf(b, sizeof b, "%s: ... and the view stays on bar 3 after the playhead has left it", nm);
        check(sg_page() == 2u, b);
        j = ph_page(t);
        bkey(j);                                          /* the playhead's bar picked: following again */
        snprintf(b, sizeof b, "%s: the bar the playhead is on picked: the view follows it again", nm);
        ok = sg_pin == 0xFFu && sg_page() == j;
        while (ph_page(t) == j) frame();
        frames(2);
        check(ok && sg_page() == ph_page(t), b);
        tap(B_OCTUP); frames(2);                          /* OCT+ steps a page, and it stays too */
        j = sg_page();
        snprintf(b, sizeof b, "%s: OCT+ still steps a page, and the page stays put as picked", nm);
        ok = j == (ph_page(t) + 1u) % 4u && sg_pin == j;
        while (ph_page(t) != (j + 1u) % 4u) frame();
        frames(2);
        check(ok && sg_page() == j, b);
        go_home(); frames(2); tap(B_SEQ); frames(3);      /* the screen left and opened again: following */
        snprintf(b, sizeof b, "%s: left and opened again: following the playhead", nm);
        ok = sg_pin == 0xFFu && sg_page() == ph_page(t);
        j = ph_page(t);
        while (ph_page(t) == j) frame();
        frames(2);
        check(ok && sg_page() == ph_page(t), b);
        tap(B_PLAY); frames(10);
        t->p[P_SLEN] = 32;                                 /* 2 bars: two tiles, black keys 3 and 4 do nothing */
        frames(3);
        bkey(0);
        bkey(3);
        snprintf(b, sizeof b, "%s, 2 bars: two tiles; black key 4 does nothing (dark)", nm);
        check(page_keys() == (1u << 1 | 1u << 3) && sg_page() == 0u && led_lv[14u + 8u] == LL_OFF, b);
        ui.force = 1; frame(); ppm(drum ? "w15-6-drum-2bars" : "w15-6-grid-2bars");
        t->p[P_SLEN] = 64;
    }
    /* SEQ > A-D (the patterns) and the STUTTER lane: the black keys are theirs, no page tiles */
    fresh();
    go_home(); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(3);
    check(!sg_pages_live() && !page_keys(), "SEQ > A-D: no page tiles (the patterns' screen)");
    go_home(); frames(2);
}

/* ---- 7. CHAIN (SEQ > A-D, KNOB 4; OFF by default): A > B > C > D in a row, each its own length, empty ones skipped, the sounds
 * kept across, the pattern left keeps its steps (a take is not lost), a recording goes on; the project keeps it ---- */
static void cframe(void) { frame(); sections_flush(); }
static void one_note(track_t *t, uint32_t i, uint32_t n) { t->step[i].n = 1, t->step[i].time = ST_NOTE, t->step[i].note[0] = (uint8_t)n; }
static void t_chain(void)
{
    uint32_t i, ok, f, n, seq_n = 0, dur[12], who[12], last, engB = 0, cutB = 0, lenB = 0, stepsB = 1;
    project_t x;
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    song.g[G_BPM] = 120;
    go_home(); frames(3);
    check(!song.g[G_CHAIN] && !load_blob("/nonexistent"), "CHAIN: OFF on a fresh FM-1");
    check(load_blob("tests/w15_ref/v102.fun8") && !song.g[G_CHAIN], "CHAIN: a 1.0.2 project loads with CHAIN OFF");
    project_new(); frames(2);
    song.g[G_BPM] = 120;
    /* A: 1 bar, JUNO; B: 2 bars, voice 1 on ACID (its own sound stored with it); C empty; D: 1 bar */
    for (i = 0; i < NTRK; i++) trk[i].p[P_SLEN] = 16;
    one_note(&trk[0], 0, 60);
    section_store(0);
    steps_clear(&trk[0]);
    for (i = 0; i < NTRK; i++) trk[i].p[P_SLEN] = 32;
    one_note(&trk[0], 20, 62);
    set_engine_of(&trk[0], ENGI_ACID);
    section_store(1);
    steps_clear(&trk[0]);
    for (i = 0; i < NTRK; i++) trk[i].p[P_SLEN] = 16;
    one_note(&trk[0], 4, 65);
    set_engine_of(&trk[0], ENGI_JUNO);
    section_store(3);
    settle();
    section_load(0);                                    /* (stopped, CHAIN off: A whole, its JUNO) */
    frames(2);
    trk[0].p[P_FCUT] = 33;                              /* a sound edit on A, not stored */
    /* SEQ > A-D, KNOB 4: CHAIN */
    go_home(); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(3);
    encs[panel.enc[EN_K4]] = 1; frames(3);
    ok = song.g[G_CHAIN] == 1 && strstr(ui.msg, "CHAIN ON") != 0;
    ui.msg_t = 0; ui.force = 1; frame(); ppm("w15-7-chain-stopped");
    check(ok, "CHAIN: SEQ > A-D, KNOB 4 right: CHAIN ON");
    /* play: A 1 bar, B 2 bars, (C skipped), D 1 bar, A again */
    tap(B_PLAY);
    last = (uint32_t)live_sec;
    for (f = 0, n = 0; f < 6u * 130u && seq_n < 6u; f++, n++) {
        cframe();
        if (f == 60u) { ui.force = 1; frame(); ppm("w15-7-chain-playing-a"); }
        if ((uint32_t)live_sec != last) {
            who[seq_n] = last, dur[seq_n++] = n, n = 0;
            last = (uint32_t)live_sec;
            if (live_sec == 1) {                       /* B playing: its steps, the sound carried from A */
                frames(3);
                engB = trk[0].eng_req, cutB = (uint32_t)trk[0].p[P_FCUT], lenB = (uint32_t)trk[0].p[P_SLEN];
                stepsB = step_on(&trk[0].step[20]) && !step_on(&trk[0].step[0]);
                ui.force = 1; frame(); ppm("w15-7-chain-playing-b");
                n += 4;
            }
        }
    }
    printf("w15: chain:");
    for (i = 0; i < seq_n; i++) printf(" %c %u frames;", 'A' + who[i], dur[i]);
    printf("\n");
    ok = seq_n >= 4u && who[1] == 1u && who[2] == 3u && who[3] == 0u;
    for (i = 1; i < seq_n && i < 4u; i++)               /* (a bar at 120 BPM: 2 s, 125 frames) */
        ok &= dur[i] + 4u >= (who[i] == 1u ? 250u : 125u) && dur[i] <= (who[i] == 1u ? 250u : 125u) + 4u;
    check(ok, "CHAIN on, playing: A (1 bar), B (2 bars), C empty skipped, D (1 bar), A again: each its own length");
    check(engB == ENGI_JUNO && cutB == 33u && lenB == 32u && stepsB,
          "CHAIN: B's steps and length came in, the sounds stayed (JUNO with its edit, not B's stored ACID)");
    /* recording across a change: a note into A's last beat, the change, a note into B: both kept */
    while (live_sec != 0) cframe();
    while (live_sec == 0 && (clk_beat & 3u) != 3u) cframe();
    tap(B_REC); frames(2);
    ok = (song.rec & 1u) != 0;
    key(key_of_white(0) + 7u);                          /* (a white key: a note at the step playing, A's last beat) */
    while (live_sec == 0) cframe();
    ok &= live_sec == 1 && (song.rec & 1u);
    for (i = 0; i < 20u; i++) cframe();
    key(key_of_white(4) + 7u);
    for (i = 0; i < 4u; i++) cframe();
    {
        uint32_t a = 0, b = 0;
        for (i = 8; i < 16u; i++) a += step_on(&PSLOT(0)->t[0].step[i]);
        for (i = 0; i < 32u; i++) b += step_on(&trk[0].step[i]);
        ok &= proj_ok(PSLOT(0)) && a >= 1u && b >= 2u;
        printf("w15: chain take: A keeps %u note(s) in its second half, B live %u\n", a, b);
    }
    check(ok, "CHAIN: a take across the change: A keeps the note recorded into it (stored as it was left), REC goes on into B");
    tap(B_REC); frames(2);
    tap(B_PLAY); frames(10);
    settle();
    persist_flush_now();
    {
        uint32_t a = 0, g = song.g[G_CHAIN];
        power_cycle();
        for (i = 8; i < 16u; i++) a += step_on(&PSLOT(0)->t[0].step[i]);
        check(proj_ok(PSLOT(0)) && a >= 1u && song.g[G_CHAIN] == (int16_t)g,
              "CHAIN: ... power off and on: A still holds that note (written to flash with its sum)");
    }
    /* stopped, CHAIN on: picking B (SEQ > A-D, KNOB 1) brings its steps, the sounds stay, A keeps its steps */
    section_load(0); frames(2);
    trk[0].p[P_FCUT] = 44;
    one_note(&trk[0], 2, 67);
    go_home(); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(3);
    encs[panel.enc[EN_K1]] = 1; frames(30);
    ok = live_sec == 1 && trk[0].eng_req == ENGI_JUNO && trk[0].p[P_FCUT] == 44 && trk[0].p[P_SLEN] == 32 &&
         step_on(&trk[0].step[20]) && proj_ok(PSLOT(0)) && step_on(&PSLOT(0)->t[0].step[2]) && PSLOT(1)->t[0].engine == ENGI_ACID;
    check(ok, "CHAIN on, stopped: B picked: its steps, the sounds stay; A kept its new step; B's own stored sound untouched");
    /* CHAIN OFF: a pattern change loads its sounds again, as before */
    go_home(); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(2); tap(B_SEQ); frames(3);
    encs[panel.enc[EN_K4]] = -1; frames(3);
    ok = !song.g[G_CHAIN];
    section_load(1);
    frames(2);
    check(ok && trk[0].eng_req == ENGI_ACID && live_sec == 1, "CHAIN OFF: picking B loads its own sound (ACID), as before");
    /* the project keeps CHAIN: on, saved, power off and on */
    song.g[G_CHAIN] = 1;
    settle();
    persist_flush_now();
    power_cycle();
    check(song.g[G_CHAIN] == 1, "CHAIN: kept with the project (power off and on: still ON)");
    proj_capture(&x);
    check((x.c.rsv[1] & 1u) && x.c.g[G_BPM] == song.g[G_BPM], "CHAIN: in the project's core (rsv[1] bit 0)");
    project_new(); frames(2);
    check(!song.g[G_CHAIN], "CHAIN: NEW starts with it OFF");
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    go_home(); frames(3);
}

/* ---- 8. the STUTTER lane with the page tiles (one rule everywhere: black keys 1 to 4 pick the page, it stays put), 64 steps
 * by default; HOME's PERFORM strip with a 64-step lane; CHAIN bringing in the next pattern's lane under a held step; the REC
 * screen's words on the lane ---- */
static uint32_t lane_dot_px(uint32_t j) { return px_count(236 - 16 - 2 - 16 * (4u - j), 9, 16, 15, C_WHITE); }   /* (the screen's cues:
                                                         * the band's page dots: + then four dots, right to left) */
static void t_lane(void)
{
    uint32_t j, ok, sel, saw_other;
    uint8_t keepB[sizeof stl];
    fresh();
    check(stl.len == 64u, "lane: a new project's STUTTER lane is 64 steps (4 bars), as the patterns");
    go_home(); frames(2); nav_go(CT_STUT, 0); frames(3);
    ok = stl_shown() && kb_grid && page_keys() == (1u << 1 | 1u << 3 | 1u << 5 | 1u << 8) && !(keys_dead() & page_keys());
    ui.force = 1; frame();
    check(ok && cue_head_n == 4u && cue_head_k == 0u && lane_dot_px(0) > lane_dot_px(3) && led_lv[14u + PUNCH_BLACK[0]] >= LL_LIT &&
          led_lv[14u + PUNCH_BLACK[3]] == LL_GLOW && led_lv[14u + PUNCH_BLACK[4]] == LL_OFF,
          "lane, 64 steps: four page dots in the band (bar 1 filled), black keys 1 to 4 live and lit, the rest dark");
    ppm("w15-8-lane-tiles");
    bkey(3); frames(2);
    sel = stl_sel();
    key(key_of_white(0)); key(key_of_white(1)); frames(2);
    check(stl_pg == 3u && ste_has(sel, 48) && ste_has(sel, 49) && !ste_has(sel, 0) && led_lv[14u + PUNCH_BLACK[3]] >= LL_LIT,
          "lane: black key 4: bar 4 (steps 49-64); keys 1 and 2 there are steps 49 and 50 (one move)");
    tap(B_PLAY);
    for (j = 0, saw_other = 0; j < 8u * 60u; j++) {     /* two bars at 120: bar 4 stays in view */
        frame();
        saw_other |= stl_pg != 3u;
        if (j == 70u) { ui.force = 1; frame(); ppm("w15-8-lane-playing"); }
    }
    while (stl_pos / 16u != 1u) frame();
    frames(2); ui.force = 1; frame();
    j = stl_pos / 16u;
    check(stl_pg == 3u && !saw_other && j != 3u && cue_head_k == 3u && px_count(0, 25, 240, 3, C_WHITE) == 39u,
          "lane, playing: bar 4 picked stays in view; the bar that plays underlined under its dot");
    while (stl_pos / 16u != 3u) frame();
    go_home(); frames(3); ui.force = 1; frame();
    {
        ppm("w15-8-home-lane-bar4");
        check(str_eq(cue_head_name, "HOME") && stl_pos / 16u == 3u,
              "HOME, a 64-step lane playing its bar 4: (the screen's cues) HOME has no PERFORM strip; the lane plays on");
    }
    tap(B_PLAY); frames(10);
    nav_go(CT_STUT, 0); frames(3);
    bkey(3); frames(2);
    tap(B_OCTUP); frames(20);
    ok = stl_pg == 0u;
    bkey(3); frames(2);
    for (j = 0; j < 64u && stl.len > 40u; j++) { encs[panel.enc[EN_K4]] = -1; frame(); }
    frames(2);
    bkey(3); frames(2);
    check(ok && stl.len > 32u && stl.len <= 40u && stl_pg == 2u && page_keys() == (1u << 1 | 1u << 3 | 1u << 5) &&
          led_lv[14u + PUNCH_BLACK[3]] == LL_OFF, "lane: OCT+ on bar 4 goes round to 1; KNOB 4 down to 40 steps or so on bar 4: bar 3 "
          "shown, three tiles, black key 4 dark and nothing");
    {   /* the REC screen on the lane, stopped: its words, within the width */
        tap(B_REC); frames(3);
        ok = rec_wait && rec_lane && rec_shown && 60 + text_w(&FONT_S, "hold FX, play the pads") <= 236;
        ui.force = 1; frame(); ppm("w15-8-lane-rec");
        tap(B_REC); frames(3);
        check(ok, "lane: REC stopped: press play / hold FX, play the pads (within the width)");
    }
    /* CHAIN: A's lane 64 steps (bar 4 shown), B's 16; a step held on A's bar 4 when B comes in */
    fresh();
    for (j = 0; j < NTRK; j++) trk[j].p[P_SLEN] = 16;   /* (each pattern one bar long) */
    memset(stl.ev, 0, sizeof stl.ev); memset(stl.on, 0, sizeof stl.on);
    stl.len = 64, stl.act = 1;
    section_store(0);
    stl.len = 16;
    ste_on(PF_S8, 2);
    section_store(1);
    memcpy(keepB, &stl, sizeof stl);
    section_load(0); frames(2);
    song.g[G_CHAIN] = 1;
    go_home(); frames(2); nav_go(CT_STUT, 0); frames(3);
    while (stl_sel() != PF_S4) { encs[panel.enc[EN_SELECT]] = 1; frame(); }
    bkey(3); frames(2);
    {
        int32_t amt0 = perf.par[PF_S4][0];
        uint32_t ka = (uint32_t)ste_knob(PF_S4, 0);
        tap(B_PLAY);
        while (live_sec != 0 || (clk_beat & 3u) != 3u) cframe();   /* (A's last beat) */
        fm1_in.notes |= 1u << key_of_white(5); cframe(); cframe();   /* step 54 held: lit on A */
        ok = stl_held && ste_has(PF_S4, 53);
        while (live_sec == 0) cframe();
        cframe(); cframe();
        ok &= live_sec == 1;
        check(ok && !stl_held && stl_pg == 0u && stl_sel() == PF_S4,
              "lane, CHAIN into B (16 steps) with a step held on A's bar 4: the hold ends, the page comes to bar 1, the pad picked stays");
        encs[panel.enc[EN_K1]] = 3; cframe(); cframe();   /* (still held: KNOB 1 is the amount for new steps again, not B's) */
        fm1_in.notes &= ~(1u << key_of_white(5)); cframe(); cframe();
        {
            uint32_t q, a = 0;
            const pev_t *ea = (const pev_t *)PSLOT(0)->perf.fx;
            for (q = 0; q < PEV_N; q++)
                a |= (ea[q].fx & 31u) == PF_S4 + 1u && ea[q].st <= 53u && ea[q].st + ea[q].len > 53u;
            check(!memcmp(stl.ev, keepB + ((const uint8_t *)stl.ev - (const uint8_t *)&stl), sizeof stl.ev) && stl.len == 16u && a &&
                  perf.par[PF_S4][ka] != amt0,
                  "lane, CHAIN: the step pressed on A is kept in A; B's lane untouched by the let-go and the knob; KNOB 1 the amount");
        }
        tap(B_PLAY); frames(10);
    }
    song.g[G_CHAIN] = 0;
    fresh();
}

/* ---- 9. holds across a pattern change: a step held on the GRID or the drum screen, or notes held in STEP REC, when CHAIN
 * (or a pattern picked while playing) brings other steps in: the hold ends there, nothing is written to the new pattern
 * (no step cleared, no value changed, no lock); what the press did stays in the pattern it was made in ---- */
static uint32_t lock_count(const track_t *t) { uint32_t q, n = 0; for (q = 0; q < NLOCK; q++) n += t->lock[q].step < NSTEP && t->lock[q].param; return n; }
static void two_patterns(int drum)                      /* A and B, one bar each, a step 5 on both (B's: another note / velocity) */
{
    uint32_t j;
    fresh();
    for (j = 0; j < NTRK; j++) trk[j].p[P_SLEN] = 16;
    if (drum) dt_set(4, drum_lane, 90); else one_note(&trk[0], 4, 60);
    section_store(0);
    if (drum) dt_set(4, drum_lane, 50); else trk[0].step[4].note[0] = 67;
    section_store(1);
    section_load(0); frames(2);
}
static void hold_to_change(uint32_t chain)              /* play A; on its last beat hold step 5; run until B is in */
{
    if (!chain) {                                       /* (CHAIN off: B picked while A plays, SEQ > A-D KNOB 1) */
        live_req = 1;
    }
    while (live_sec != 0 || (clk_beat & 3u) != 3u) cframe();
    fm1_in.notes |= 1u << key_of_white(4); cframe(); cframe();
    while (live_sec == 0) cframe();
    cframe(); cframe();
}
static void t_holds(void)
{
    uint32_t drum, chain, ok;
    char b[160];
    for (drum = 0; drum < 2u; drum++)
        for (chain = 0; chain < 2u; chain++) {
            const char *nm = drum ? "drum screen" : "GRID";
            uint32_t locks0, v0;
            two_patterns((int)drum);
            song.g[G_CHAIN] = (int16_t)chain;
            song.sel = drum ? TRK_DRUM : 0;
            go_home(); frames(2); tap(B_SEQ); frames(3);
            tap(B_PLAY);
            if (!chain) { while (live_sec != 0 || (clk_beat & 3u) != 1u) cframe(); }
            hold_to_change(chain);
            locks0 = lock_count(drum ? TDRUM : &trk[0]);
            v0 = drum ? dt_vel(4, drum_lane) : trk[0].step[4].note[0];
            ok = live_sec == 1 && !sg_held;
            encs[panel.enc[EN_K1]] = 5; cframe(); cframe();   /* (still held: a knob turned) */
            encs[panel.enc[EN_K2]] = 3; cframe(); cframe();
            fm1_in.notes &= ~(1u << key_of_white(4)); cframe(); cframe();   /* (let go: a set step untouched would clear) */
            snprintf(b, sizeof b, "%s, %s with step 5 held: the hold ends; let go and knobs turned, B's step 5 stays as it was, no lock",
                     nm, chain ? "CHAIN into B" : "B picked while A plays");
            check(ok && (drum ? dt_vel(4, drum_lane) == 50u && v0 == 50u : step_on(&trk[0].step[4]) && v0 == 67u &&
                         trk[0].step[4].note[0] == 67u) && lock_count(drum ? TDRUM : &trk[0]) == locks0 && !locks0, b);
            ui.force = 1; frame(); ppm(drum ? "w15-9-drum-after" : "w15-9-grid-after");
            tap(B_PLAY); frames(10);
            song.g[G_CHAIN] = 0;
        }
    /* STEP REC: a chord held over the change writes nothing into B */
    two_patterns(0);
    song.g[G_CHAIN] = 1;
    song.sel = 0;
    go_home(); frames(2); tap(B_SEQ); frames(3);
    sr_set(1); frames(2);
    ui.cursor = 8; frames(1);
    tap(B_PLAY);
    while (live_sec != 0 || (clk_beat & 3u) != 3u) cframe();
    fm1_in.notes |= 1u << key_of_white(0) | 1u << key_of_white(2); cframe(); cframe();
    while (live_sec == 0) cframe();
    cframe(); cframe();
    fm1_in.notes = 0; cframe(); cframe();
    check(live_sec == 1 && sr_on && !step_on(&trk[0].step[8]) && !step_on(&PSLOT(0)->t[0].step[8]),
          "STEP REC: notes held over CHAIN's change: let go, nothing written (in B, nor in A)");
    key(key_of_white(0)); cframe(); cframe();
    check(step_on(&trk[0].step[8]), "STEP REC: ... a note played after the change goes on B's step as ever");
    tap(B_PLAY); frames(10);
    sr_set(0);
    song.g[G_CHAIN] = 0;
    fresh();
}
#endif /* W15_REF */

#ifndef W15_REF
/* ---- (28 Nov 2026) hold SEQ's KNOB 4 shortens in bars; the steps past the length stay stored: through a pattern store and
 * load (CHAIN off and on), and the power going off and on (the project in flash) ---- */
static int hidden_kept(void)
{
    track_t *t = &trk[0];
    return step_on(&t->step[40]) && t->step[40].note[0] == 67 && lock_find(t, 40, P_FCUT, 0) >= 0 && t->micro[40] == 3 &&
           step_fill(t, 40) == FC_NOFILL && dt_has(40, 2);
}
static void t_hidden(void)
{
    track_t *t = &trk[0];
    int ok;
    fresh();
    t->p[P_SLEN] = 64, TDRUM->p[P_SLEN] = 64;
    trk[1].p[P_SLEN] = trk[2].p[P_SLEN] = 16;           /* (voices 2 and 3: 1 bar, so the chain's length is these two's) */
    one_note(t, 40, 67);
    lock_set(t, 40, P_FCUT, 50);
    t->micro[40] = 3;
    step_fill_set(t, 40, FC_NOFILL);
    dt_set(40, 2, 100);
    press(B_SEQ); frames(2);
    encs[panel.enc[EN_K4]] = -1; frames(1); encs[panel.enc[EN_K4]] = -1; frames(1); encs[panel.enc[EN_K4]] = -1; frames(1);
    release(B_SEQ); frames(2);
    track_select(TRK_DRUM); frames(2);
    press(B_SEQ); frames(2);
    encs[panel.enc[EN_K4]] = -1; frames(1); encs[panel.enc[EN_K4]] = -1; frames(1); encs[panel.enc[EN_K4]] = -1; frames(1);
    release(B_SEQ); frames(2);
    track_select(0); frames(2);
    ok = t->p[P_SLEN] == 16 && TDRUM->p[P_SLEN] == 16 && hidden_kept();
    check(ok, "hidden: hold SEQ + KNOB 4 down to 1 bar (voice 1, the drums): step 41's note, lock, nudge, condition and snare kept");
    section_store(0);
    steps_clear(t); steps_clear(TDRUM); t->p[P_SLEN] = 64;
    section_load(0); frames(2);
    check(t->p[P_SLEN] == 16 && hidden_kept(), "hidden: pattern A stored at 1 bar, loaded again: step 41 back with it");
    section_store(1);
    song.g[G_CHAIN] = 1;
    steps_clear(t); steps_clear(TDRUM);
    section_load(0); frames(2);
    check(t->p[P_SLEN] == 16 && hidden_kept() && chain_bars() == 1u, "hidden: CHAIN on, from B to A: A: step 41 back; the chain counts 1 bar (the length, not the hidden steps)");
    song.g[G_CHAIN] = 0;
    settle();
    persist_flush_now();
    power_cycle();
    check(trk[0].p[P_SLEN] == 16 && hidden_kept(), "hidden: power off and on: the project comes back at 1 bar with step 41 still stored");
    fresh();
}
/* (28 Nov 2026) a drum sound's LEVEL on KNOB 4 of EDIT's first page (SRC 1/3) on both machines; the knob it took (HEX WAVE,
 * CLASSIC TONE) on FLTR 2/2; ENV's AMP holds no LEVEL. A page layout change only: the ids (locks, LFO, MIDI learn, kits) stay */
static uint32_t dh_where(uint32_t m, uint32_t id, uint32_t *pg, uint32_t *h, uint32_t *k)   /* how often id shows */
{
    uint32_t p, hh, kk, n, f, c = 0;
    for (p = DPG_SRC; p < DPG_N; p++)
        for (hh = 0, n = dh_count(m, p, &f); hh < n; hh++)
            for (kk = 0; kk < 4u; kk++)
                if (dh_id(m, p, hh, kk) == id && !c++)
                    *pg = p, *h = hh, *k = kk;
    return c;
}
static void t_level(void)
{
    static const uint32_t ID[2][2] = {{DSP_LEVEL, DSP_WAVE}, {DSP_S0 + DS_LEVEL, DSP_S0 + DS_TONE}};
    uint32_t m, pg = 0, h = 0, k = 0, ok = 1, ln, i, p, n, f, kk, seen[2] = {0, 0};
    int32_t v0;
    for (m = 0; m < 2u; m++) {
        ok &= dh_where(m, ID[m][0], &pg, &h, &k) == 1u && pg == DPG_SRC && h == 0u && k == 3u;
        ok &= dh_where(m, ID[m][1], &pg, &h, &k) == 1u && pg == DPG_FLTR && h == 1u && k == (m == DM_HEX ? 1u : 2u);
        for (p = DPG_SRC; p < DPG_N; p++)             /* no knob shown twice on a machine's pages */
            for (h = 0, n = dh_count(m, p, &f); h < n; h++)
                for (kk = 0; kk < 4u; kk++) {
                    uint32_t id = dh_id(m, p, h, kk);
                    ok &= id == 0xFFu || dh_where(m, id, &pg, &h, &k) == 1u;
                    seen[m] += id != 0xFFu;
                }
    }
    ok &= dh_id(DM_HEX, DPG_SRC, 0, 0) == DSP_COARSE && dh_id(DM_HEX, DPG_SRC, 0, 1) == DSP_PAMT &&
          dh_id(DM_HEX, DPG_SRC, 0, 2) == DSP_PDEC && dh_id(DM_SYN, DPG_SRC, 0, 0) == DSP_S0 + DS_TUNE &&
          dh_id(DM_SYN, DPG_SRC, 0, 1) == DSP_S0 + DS_FINE && dh_id(DM_SYN, DPG_SRC, 0, 2) == DSP_S0 + DS_WAVE &&
          dh_id(DM_HEX, DPG_FLTR, 1, 0) == DSP_DRIVE && dh_id(DM_SYN, DPG_FLTR, 1, 0) == DSP_S0 + DS_DRIVE &&
          dh_id(DM_SYN, DPG_FLTR, 1, 1) == DSP_S0 + DS_HPF && dh_id(DM_HEX, DPG_FLTR, 0, 2) == 0xFFu &&
          dh_id(DM_HEX, DPG_FLTR, 1, 2) == DSP_CRUSH && dh_count(DM_HEX, DPG_AMP, &f) == 1u && dh_count(DM_SYN, DPG_AMP, &f) == 1u;
    check(ok && seen[DM_HEX] == 30u && seen[DM_SYN] == 31u,
          "drum LEVEL: SRC 1/3 KNOB 4 on both machines (HEX TUNE P AMT P DEC LEVEL, CLASSIC TUNE FINE WAVE LEVEL); HEX WAVE "
          "FLTR 2/2 KNOB 2, CLASSIC TONE FLTR 2/2 KNOB 3, HEX CRUSH FLTR 2/2 KNOB 3, AMP one page; every knob once, none lost (HEX 30, CLASSIC 31, as before)");
    {   /* (28 Nov 2026) the LEVEL readout: 0 to 100 on both machines, never going back, the CLASSIC's 64 values all apart */
        char vb[12];
        const char *u;
        int32_t v, prev = -1, x;
        const param_desc_t *dh = dsp_desc(DM_HEX, 0, DSP_LEVEL), *ds = dsp_desc(DM_SYN, 0, DSP_S0 + DS_LEVEL);
        ok = dh && ds && dh->min == 0 && dh->max == 127 && ds->min == -32 && ds->max == 31;
        for (v = dh->min; ok && v <= dh->max; v++) {
            dsp_format(DSP_LEVEL, dh, v, vb, &u);
            x = atoi(vb);
            ok &= x >= prev && x >= 0 && x <= 100 && !*u, prev = x;
            ok &= v != dh->min || x == 0, ok &= v != dh->max || x == 100;
        }
        for (v = ds->min, prev = -1; ok && v <= ds->max; v++) {
            dsp_format(DSP_S0 + DS_LEVEL, ds, v, vb, &u);
            x = atoi(vb);
            ok &= x > prev && x <= 100 && !*u, prev = x;
            ok &= v != ds->min || x == 0, ok &= v != ds->max || x == 100;
        }
        check(ok, "drum LEVEL readout: 0 to 100 on a HEX sound (0..127 stored) and a CLASSIC one (-32..31 dB stored), no unit");
    }
    for (m = 0; m < 2u; m++) {                       /* the real drum screen: KNOB 4 on SRC 1/3, nothing held and a step held */
        fresh();
        track_select(TRK_DRUM);
        kit_set(m == DM_HEX ? 0u : DRUM_DEFAULT_KIT);
        studio_open(SC_DRUM); drum_lane = 0; drum_cursor = 0; dpg_go(1, 0); frames(16);
        ln = drum_lane;
        ok = drum_model() == m;
        v0 = snd_val(ln, ID[m][0]);
        encs[panel.enc[EN_K4]] = -2; frame();
        ok &= snd_val(ln, ID[m][0]) == v0 - 2;
        ui.force = 1; frame(); ppm(m == DM_HEX ? "w15-level-hex-src" : "w15-level-classic-src");
        dt_set(3, ln, 100);
        dpg_go(0, 0); frames(2);
        fm1_in.notes |= 1u << key_of_white(3); frame();
        dpg_go(1, 0); frame();
        encs[panel.enc[EN_K4]] = -4; frame();
        i = (uint32_t)dt_lk(3, ln, ID[m][0]);
        ok &= dt_lk(3, ln, ID[m][0]) >= 0 && (int8_t)dpat.lk[i].val == (int8_t)(v0 - 6) && snd_val(ln, ID[m][0]) == v0 - 2;
        fm1_in.notes &= ~(1u << key_of_white(3)); frames(2);
        dpg_go(2, 1); frames(2);                    /* FLTR 2/2: the displaced knob */
        v0 = snd_val(ln, ID[m][1]);
        encs[panel.enc[m == DM_HEX ? EN_K2 : EN_K3]] = 1; frame();
        ok &= snd_val(ln, ID[m][1]) != v0;
        ui.force = 1; frame(); ppm(m == DM_HEX ? "w15-level-hex-fltr2" : "w15-level-classic-fltr2");
        dpg_go(3, 0); frames(2); ui.force = 1; frame(); ppm(m == DM_HEX ? "w15-level-hex-amp" : "w15-level-classic-amp");
        check(ok, m == DM_HEX ? "drum LEVEL, a HEX sound: KNOB 4 on SRC 1/3 sets the slot's LEVEL; a step held: a LEVEL lock "
                                "(DSP_LEVEL, as before); WAVE turns on FLTR 2/2 KNOB 2"
                              : "drum LEVEL, a CLASSIC sound: KNOB 4 on SRC 1/3 sets the slot's LEVEL; a step held: a LEVEL "
                                "lock (the same id as before); TONE turns on FLTR 2/2 KNOB 3");
    }
    kit_set(DRUM_DEFAULT_KIT);
    fresh();
}
#endif

/* (29 Nov 2026, Ben's pick "Drop them"; SPEECH by his pick "Add VOWEL slot, drop SPEECH") PLAITS' 6-OP A, B, C, SPEECH and
 * PARTICLE are no longer built: a project or a pattern holding
 * one loads as VA on that voice (its sound named INIT PLAITS; a user preset too, upreset.c up_load_to, the same call), plays,
 * and no list or CC offers them */
static void t_gone(void)
{
    static project_t p;
    static const uint32_t GONE[5] = {PLX_6OP_A, PLX_6OP_B, PLX_6OP_C, PLX_SPEECH, PLX_PARTICLE};
    uint32_t g, i, ok = 1, ty, found = 0;
    int32_t o[CTL * 2];
    for (g = 0; g < 5u; g++) {
        track_t *t = &trk[2];
        song.sel = 2; go_home(); settle();
        vtype_set(t, 2u); settle();                    /* (PLAITS) */
        t->p[P_E0] = (int16_t)(PRM_PLX + GONE[g]);     /* (as an older project left it) */
        t->preset = 32;
        proj_capture(&p);
        t->p[P_E0] = 0;
        proj_apply(&p.c, 1);
        ok &= t->eng_req == ENGI_PRISM && t->p[P_E0] == (int16_t)(PRM_PLX + PLX_VA) && t->preset == PRISM_INIT &&
              vtype_of(t) < NVTYPE;
        t->p[P_E0] = (int16_t)(PRM_PLX + GONE[g]);     /* and if one reaches the engine anyway (a lock): VA, no crash */
        t->engine = t->eng_req;
        ok &= prism_model(t) == PRM_PLX + PLX_VA && prism_poly(t) >= 1u && !prism_fits(t, PRM_PLX + GONE[g]);
        trk_note_on(t, 60, 100);
        for (i = 0; i < 40u; i++)
            mix_block(o, CTL);
        trk_note_off(t, 60);
        for (i = 0; i < 40u; i++)
            mix_block(o, CTL);
        t->p[P_E0] = 0;                                /* a CC asking for it: passed over */
        midi_cc_set(t, P_E0, (uint32_t)((PRM_PLX + GONE[g]) * 127u / (PRM_COUNT - 1u)));
        ok &= t->p[P_E0] == 0;
    }
    for (ty = 0; ty < NVTYPE; ty++)
        found += VTYPES[ty].eng == ENGI_PRISM && prism_gone(VTYPES[ty].model);
    for (i = 0; i < NBANK; i++)
        found += bank_pi[i] != 0xFF && BANK[i].e == ENGI_PRISM && bank_ok(&trk[2], i) &&
                 prism_gone((uint32_t)ENGINES[ENGI_PRISM]->presets[bank_pi[i]].e[0]);
    check(ok && !found && plx_size(PLX_SPEECH) == 0u, "29 Nov: 6-OP A B C, SPEECH, PARTICLE gone: a project on one loads as VA (INIT PLAITS), plays; "
                        "no Type, preset or CC offers them");
    vtype_set(&trk[2], 2u);
    song.sel = 0; go_home(); settle();
}

#ifdef W15_REF
/* (tests/w15_ref.sh, built against the 1.0.2 tree) a project as 1.0.2 saves it: its power-on project, a few steps on each
 * voice and the drums, the lane 16 steps */
int main(int argc, char **argv)
{
    static project_t blob;
    const char *dir = argc > 1 ? argv[1] : "tests/w15_ref";
    char path[512];
    FILE *f;
    outdir = "/tmp";
    memset(nor, 0xFF, sizeof nor);
    bank_resolve();
    panel = PANEL_DEFAULT;
    layers_init();
    power_cycle();
    project_new();
    song.g[G_BPM] = 97;
    trk[0].step[0].n = 1, trk[0].step[0].time = ST_NOTE, trk[0].step[0].note[0] = 36;
    trk[1].step[4].n = 3, trk[1].step[4].time = ST_NOTE, trk[1].step[4].note[0] = 60, trk[1].step[4].note[1] = 64,
    trk[1].step[4].note[2] = 67;
    trk[2].step[8].n = 1, trk[2].step[8].time = ST_NOTE, trk[2].step[8].note[0] = 72;
    dt_set(0, 0, 110);
    dt_set(12, 2, 100);
    trk[1].p[P_REV] = 33;
    settle();
    proj_capture(&blob);
    snprintf(path, sizeof path, "%s/v102.fun8", dir);
    if (!(f = fopen(path, "wb")) || fwrite(&blob, 1, sizeof blob, f) != sizeof blob)
        return 1;
    fclose(f);
    printf("wrote %s (%u bytes)\n", path, (unsigned)sizeof blob);
    return 0;
}
#else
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
    t_arp();
    t_start();
    t_init_dry();
    t_reset();
    t_atonce();
    fz = malloc(sizeof *fz);
    t_new();
    t_pages();
    t_chain();
    t_lane();
    t_holds();
    t_hidden();
    t_level();
    t_gone();
    printf("w15: %s (%d failed)\n", fails ? "FAILED" : "all ok", fails);
    return fails;
}
#endif
