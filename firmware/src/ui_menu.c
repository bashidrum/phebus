/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* GLO > DEVICE: the FM-1's own settings (SLOOP's menu, 2.4; KARMA kept the sections). (Review U5, Ben 26 Nov 2026: "Redraw in
 * the GLO frame") its sections are four normal GLO pages now (params.c PAGES: SCREEN, LIGHTS, AUDIO, TOOLS), with the header
 * GLO, the tab row and the dials every GLO page has; SEL the next page, GLO the next category, OCT- / OCT+ step the knob last
 * turned as on any page (never back to HOME). The knobs are virtual ids (V_DISCO ..): dev_desc says what each is, dev_edit
 * turns it. MIDI LEARN's CLEAR moved beside LEARN (GLO > MIDI 3). TOOLS: CALIB (the hardware calibration) and ABOUT, opened
 * by a turn right; ABOUT is a screen over the page (ui.menu = 2), OCT- back to TOOLS. The settings are kept with the
 * settings (settings_later: saved once quiet, as GLO > SYSTEM's) */
static uint8_t about_pg;                               /* ABOUT's page, 0 or 1 (draw_about) */
static const char *const DISCO_NAME[DISCO_N] = {"QUIET", "NORMAL", "SHOW"};   /* (wave 11) how much the lights move */
static const char *const LIGHTS_NAME[LIGHTS_N] = {"OFF", "LOW", "MID", "HIGH"};   /* every button lit, the labels readable */
static const char *const KEYS_NAME[KEYS_N] = {"OFF", "C", "WHITE", "ALL"};   /* keys lit too, at the LIGHTS level (C: the C
                                                         * keys; review V2: six characters at most) */
static const char *const USB_NAME[] = {"MIX", "FULL", "STEMS"};
static const char *const SAVER_NAME[] = {"OFF", "30S"};   /* (Ben, 26 Nov 2026) the screensaver by itself: after 30 s, or never */   /* (USB AUDIO: the whole mix (was MASTER), every voice, STEMS) */

/* knob id's description and its value now (in vtype_shown, params.c) */
static const param_desc_t *dev_desc(uint32_t id, int16_t **valp)
{
    static const param_desc_t D[] = {
        [V_DISCO - V_DEV0] = PE("DISCO", DISCO_NAME, 1), [V_LIGHTS - V_DEV0] = PE("LIGHTS", LIGHTS_NAME, 0),
        [V_KEYS - V_DEV0] = PE("KEYS", KEYS_NAME, 0), [V_NOTES - V_DEV0] = PE("NOTES", N_ONOFF, 0),
        [V_LOWCUT - V_DEV0] = PE("LOWCUT", N_ONOFF, 0), [V_USB - V_DEV0] = PE("USB", USB_NAME, 0),
        [V_CALIB - V_DEV0] = PE("CALIB", N_GO, 0),
        [V_ABOUT - V_DEV0] = PE("ABOUT", N_GO, 0), [V_LCLEAR - V_DEV0] = PE("CLEAR", N_GO, 0),
        [V_SAVER - V_DEV0] = PE("SAVER", SAVER_NAME, 1), [V_LOAD - V_DEV0] = PE("LOAD", N_GO, 0),
    };
    int32_t v = 0;
    switch (id) {
    case V_DISCO: v = disco % DISCO_N; break;
    case V_LIGHTS: v = lights_lvl % LIGHTS_N; break;
    case V_KEYS: v = lights_keys % KEYS_N; break;
    case V_NOTES: v = lights_notes != 0; break;
    case V_LOWCUT: v = settings.lowcut != 0; break;
    case V_USB: v = usb_stems_set ? 2 : usb_full ? 1 : 0; break;
    case V_SAVER: v = !ui.saver_off; break;
    default: break;                                    /* (CALIB, ABOUT, CLEAR, LOAD: actions, "--") */
    }
    vtype_shown = (int16_t)v;
    *valp = &vtype_shown;
    return &D[(id - V_DEV0) % (sizeof D / sizeof D[0])];
}
/* a value that does nothing now (dim): KEYS without LIGHTS, NOTES when QUIET, CLEAR with nothing learned */
static int dev_dim(uint32_t id)
{
    return (id == V_KEYS && !lights_lvl) || (id == V_NOTES && disco == DISCO_QUIET) || (id == V_LCLEAR && !ml_count());
}
/* the change waiting for the next start (USB AUDIO: usb.c) */
static int dev_restart(uint32_t id)
{
    return id == V_USB && usb_stems_set != USB_STEMS_NOW;
}

static void ask_set(uint32_t kind, uint32_t arg, uint32_t q);   /* (ui_input.c) */
static int32_t dev_step(int32_t v, int32_t s, int32_t n) { return clamp(v + s, 0, n - 1); }
/* knob id turned s (> 0 right, < 0 left): the setting, stopping at the ends; the actions on a turn right */
static void dev_edit(uint32_t id, int32_t s)
{
    if (!s)
        return;
    switch (id) {
    case V_LOWCUT:
        settings.lowcut = s > 0;
        fx_lowcut = (uint8_t)(settings.lowcut != 0);
        break;
    case V_DISCO:
        disco = (uint8_t)dev_step(disco, s, DISCO_N);
        break;
    case V_LIGHTS:
        lights_lvl = (uint8_t)dev_step(lights_lvl, s, LIGHTS_N);
        break;
    case V_KEYS:
        lights_keys = (uint8_t)dev_step(lights_keys, s, KEYS_N);
        if (lights_keys && !lights_lvl)
            lights_lvl = LIGHTS_LOW;                   /* keys lit need a level: the lowest */
        break;
    case V_NOTES:
        lights_notes = (uint8_t)(s > 0);
        break;
    case V_USB: {                                      /* MASTER, FULL, STEMS (KARMA 3.0: at the next start) */
        int32_t v = dev_step(usb_stems_set ? 2 : usb_full ? 1 : 0, s, 3);
        usb_full = (uint8_t)(v == 1);
        usb_stems_set = (uint8_t)(v == 2);
        if (dev_restart(V_USB))
            ui_message("USB AUDIO: AT THE NEXT START");
        break;
    }
    case V_SAVER:
        ui.saver_off = (uint8_t)(s < 0);
        ui.idle_t0 = fm1_ms;
        break;
    case V_CALIB:
        if (s > 0) {
            panel_setup();
            ui.force = 1;
        }
        return;
    case V_ABOUT:
        if (s > 0) {
            ui.menu = 2, about_pg = 0;
            ui.force = 1;
        }
        return;
    case V_LOAD:                                       /* (30 Nov 2026) the LOAD screen, as ABOUT: OCT- back to TOOLS */
        if (s > 0) {
            ui.menu = 3;
            ui.force = 1;
        }
        return;
    case V_LCLEAR:                                     /* (2.6) every learned CC: asks, as every action that loses
                                                         * something (hold SAVE) */
        if (s > 0) {
            if (ml_count())
                ask_set(ASK_GO, V_LCLEAR, Q_LEARN);
            else
                ui_message("NOTHING LEARNED");
        }
        return;
    default:
        return;
    }
    settings_later = 1;                                /* (kept with the settings, saved once quiet) */
}

/* ABOUT (GLO > DEVICE > TOOLS, a turn right): who made it, every upstream credit kept (a licence requirement), the build
 * date. In the GLO frame: the header GLO ABOUT. (Review of 1.0.15, Ben 4 Dec 2026: rows 18 px apart) two pages, KNOB 2 turned
 * right again for the second, left for the first (ui_input.c) */
static void flash_chip(char *b);                       /* (felucca.c: the flash chip's name, 12 bytes) */
static void draw_about(void)
{
    static const struct { uint8_t pg, y; uint8_t c; const char *s; } L[] = {
        {0, 0, 1, "KARMA: ARIEL MUCHNIK"}, {0, 18, 0, "FELUCCA: LEO KUROSHITA"}, {0, 36, 0, "H\xDCGELTON INSTRUMENTS"},
        {0, 54, 1, "@KUROGEDELIC"}, {0, 72, 0, "GPL-3.0, NO WARRANTY"}, {0, 90, 1, "GITHUB: PHEBUS"},
        {0, 112, 2, "BASED ON SLOOP (ISOD89)"}, {0, 130, 2, "303: X0X  JUNO: FM-106"},
        {1, 0, 2, "CODE: EMILIE GILLET"}, {1, 18, 2, "DRUMS: LXR-02, ERICA SYNTHS"}, {1, 36, 2, "FONT: TERMINUS (OFL)"},
    };
    uint32_t i, pass;
    if (!ui.force && ui.menu_sig == 2u + about_pg * 16u)
        return;
    ui.menu_sig = 2u + about_pg * 16u;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.head_sig = 0;
    cue_band("ABOUT", G_4, 2, about_pg, 0, 0, &ui.head_sig);   /* (the screen's cues: the band; the page itself small text, read
                                                         * up close) */
    for (pass = 0; pass < 2u; pass++) {                /* the canvas holds 124 rows: two bands, 34 .. 239 */
        cv_begin(240, pass ? 82u : 124u, C_BLACK);
        cv_oy = pass ? -124 : 0;
        cv_text(4, 2, &FONT_L, "PHEBUS", C_WHITE);     /* (Ben's build: PHEBUS, based on KARMA; review 21) */
        {                                               /* the four voices' colours after the name (the splash's bars) */
            int32_t x = 4 + (int32_t)text_w(&FONT_L, "PHEBUS") + 8, k;
            for (k = 0; k < 4; k++)
                cv_rect(x + k * 14, 12, 10, 10, TE_COL[k]);
        }
        {                                               /* "PHEBUS 1.0": the number after the name; the flash chip (the
                                                         * first install notes it) right-aligned, "FLASH " where it fits */
            char b[20] = "FLASH ";
            int32_t x = cv_text(cv_text(4, 32, &FONT_S, "VERSION ", C_HI), 32, &FONT_S,
                                FELUCCA_VERSION[0] == 'P' && FELUCCA_VERSION[6] == ' ' ? FELUCCA_VERSION + 7 : FELUCCA_VERSION, C_HI);
            const char *s = b;
            flash_chip(b + 6);
            if (236 - (int32_t)text_w(&FONT_S, b) < x + 8)
                s = b + 6;
            cv_text(236 - text_w(&FONT_S, s), 32, &FONT_S, s, C_GRAY);
        }
        for (i = 0; i < sizeof L / sizeof L[0]; i++)
            if (L[i].pg == about_pg)
                cv_text(4, 54 + L[i].y, &FONT_S, L[i].s, L[i].c == 1u ? C_AMB : L[i].c ? C_GRAY : C_HI);
        if (!about_pg) {
            cv_text(236 - text_w(&FONT_S, "HUGELTON.COM"), 54 + 54, &FONT_S, "HUGELTON.COM", C_AMB);   /* (KNOB 2: MORE: the band's
                                                         * dots say it) */
        } else {
            cv_text(4, 54 + 58, &FONT_S, "BUILT", C_GRAY);
            cv_text(236 - text_w(&FONT_S, __DATE__), 54 + 58, &FONT_S, __DATE__, C_GRAY);   /* build date */
        }
        cv_oy = 0;
        cv_blit(0, 34 + pass * 124u);
    }
}

/* (30 Nov 2026, so the FM-1's own numbers can be read off) TOOLS > LOAD, KNOB 3 turned right: each processor's load over the
 * last ~3 s, average and peak, as a share of the time a half buffer (5.8 ms) gives (CPU0's as the overload guard measures it,
 * its wait for CPU1 included; CPU1's its jobs), on a bar with the guard's 85 % marked; then, since power-on, how often the
 * guard was asked (HEAVY: 95 % or a late half) and what it did. Redrawn twice a second; OCT- back to TOOLS, as ABOUT */
#ifdef FM1_TICKS_PER_US
#define LD_TPU FM1_TICKS_PER_US
#else
#define LD_TPU 24u                                     /* (the host: no timer, every figure 0) */
#endif
static void str_cat(char *d, const char *s, unsigned max) { unsigned l = str_len(d); str_cpy(d + l, s, max - l); }
static uint32_t ld_pct(uint32_t ticks, uint32_t n)     /* ticks over n halves -> % of a half's time (32-bit: no 64-bit divide on the device) */
{
    uint32_t half = (uint32_t)(HALF_FRAMES * 1000000u / FS) * LD_TPU;
    if (!n) n = 1u;
    uint32_t avg = (ticks + n / 2u) / n;
    if (avg > 0xFFFFFFFFu / 100u) avg = 0xFFFFFFFFu / 100u;
    return (avg * 100u + half / 2u) / half;
}
static void ld_core(int32_t y, const char *name, int on, uint32_t sum, uint32_t peak, uint32_t n)
{
    char b[24], v[12];
    uint32_t a = ld_pct(sum, n), p = ld_pct(peak, 1u);
    cv_text(4, y, &FONT_S, name, C_HI);
    if (!on || !n) {
        cv_text(64, y, &FONT_S, !on ? "OFF" : "--", C_GRAY);
        cv_rect(4, y + 18, 232, 8, TE_G1);
        return;
    }
    str_cpy(b, "AVG ", sizeof b);
    fmt_int(v, (int32_t)a);
    str_cat(b, v, sizeof b);
    str_cat(b, " %", sizeof b);
    cv_text(64, y, &FONT_S, b, C_HI);
    str_cpy(b, "PEAK ", sizeof b);
    fmt_int(v, (int32_t)p);
    str_cat(b, v, sizeof b);
    str_cat(b, " %", sizeof b);
    cv_text(236 - text_w(&FONT_S, b), y, &FONT_S, b, p >= 85u ? TE_RED : C_HI);
    cv_rect(4, y + 18, 232, 8, TE_G2);                 /* the bar: 0 .. 100 %, the average filled, the peak a tick */
    cv_rect(4, y + 18, (int32_t)(a > 100u ? 100u : a) * 232 / 100, 8, TE_G4);
    cv_rect(4 + 232 * 85 / 100, y + 16, 1, 12, C_GRAY); /* (the guard's 85 %) */
    cv_rect(4 + (int32_t)(p > 100u ? 100u : p) * 230 / 100, y + 16, 2, 12, p >= 85u ? TE_RED : C_WHITE);
}
static void ld_count(int32_t y, const char *name, uint32_t n, uint32_t heavy, int with_heavy)
{
    char b[24], v[12];
    cv_text(4, y, &FONT_S, name, C_GRAY);
    fmt_int(b, (int32_t)n);
    if (with_heavy) {
        str_cat(b, " (", sizeof b);
        fmt_int(v, (int32_t)heavy);
        str_cat(b, v, sizeof b);
        str_cat(b, " HEAVY)", sizeof b);
    }
    cv_text(236 - text_w(&FONT_S, b), y, &FONT_S, b, n ? C_HI : C_GRAY);
}
/* (30 Nov 2026) under CPU0's bar: its peak half split into its own work, its wait for CPU1 (CPU1 the slower that half) and
 * I/O (TIMER5 nested in it: the keys, the lights, the USB audio) */
static void ld_split(int32_t y, uint32_t n)
{
    char b[32], v[12];
    uint32_t p = ld_pct(gld.wmax0, 1u), w = ld_pct(gld.wpw0, 1u), io = ld_pct(gld.wpt0, 1u);
    if (!n)
        return;
    w = w > p ? p : w;
    io = io > p - w ? p - w : io;
    str_cpy(b, "PEAK: WORK ", sizeof b);
    fmt_int(v, (int32_t)(p - w - io));
    str_cat(b, v, sizeof b);
    str_cat(b, " WAIT ", sizeof b);
    fmt_int(v, (int32_t)w);
    str_cat(b, v, sizeof b);
    str_cat(b, " I/O ", sizeof b);
    fmt_int(v, (int32_t)io);
    str_cat(b, v, sizeof b);
    str_cat(b, " %", sizeof b);
    cv_text(4, y, &FONT_S, b, C_GRAY);
}
/* (30 Nov 2026) under OVERLOADS: how many of them came while a screensaver showed, and CPU0's highest half then */
static void ld_saver(int32_t y)
{
    char b[32], v[12];
    cv_text(20, y, &FONT_S, "SAVER ON", C_GRAY);
    fmt_int(b, (int32_t)gld.sv_n);
    if (gld.sv_max0) {
        str_cat(b, " (PEAK ", sizeof b);
        fmt_int(v, (int32_t)ld_pct(gld.sv_max0, 1u));
        str_cat(b, v, sizeof b);
        str_cat(b, " %)", sizeof b);
    }
    cv_text(236 - text_w(&FONT_S, b), y, &FONT_S, b, gld.sv_n ? C_HI : C_GRAY);
}
static void draw_load(void)
{
    static uint16_t t_last;
    uint32_t pass, wn = gld.wn;
    int c1 = 0;
#if KARMA_DUAL_CORE
    c1 = audio_worker_online;
#endif
    if (!ui.force && ui.menu_sig == 3u && (uint16_t)(fm1_ms - t_last) < 500u)
        return;
    t_last = (uint16_t)fm1_ms;
    if (ui.menu_sig != 3u || ui.force)
        lcd_fill(0, 0, 240, 240, C_BLACK), ui.head_sig = 0;
    ui.menu_sig = 3u;
    cue_band("LOAD", G_4, 0, 0, 1u, 0, &ui.head_sig);   /* (OCT-: back to TOOLS) */
    for (pass = 0; pass < 2u; pass++) {                /* the canvas holds 124 rows: two bands, 34 .. 239 */
        cv_begin(240, pass ? 82u : 124u, C_BLACK);
        cv_oy = pass ? -124 : 0;
        cv_text(4, 0, &FONT_S, "LAST 3 SECONDS", C_GRAY);
        ld_core(18, "CPU0", 1, gld.wsum0, gld.wmax0, wn);
        ld_split(46, wn);
        ld_core(64, "CPU1", c1, gld.wsum1, gld.wmax1, wn);
        {   /* (review of 1.0.15, Ben 4 Dec 2026: rows 18 px apart, the counts that read 0 hidden, so it fits on one page) */
            static const char *const NM[7] = {"DROPOUTS", "EFFECTS THINNED", "DRUM SOUNDS CUT", "TAILS FADED", "NOTES FADED",
                                              "MODAL MODES CUT", 0};
            uint32_t cnt[6], i, rows = 0, ov = gld.light + gld.hard;
            int32_t y = 92;
            cnt[0] = gld.late, cnt[1] = px_thin_n, cnt[2] = gld.drum, cnt[3] = gld.tail, cnt[4] = gld.note, cnt[5] = gld.modal;
            rows = (ov != 0u) + (gld.sv_n != 0u);
            for (i = 0; i < 6u; i++)
                rows += cnt[i] != 0u;
            if (rows < 7u) {                            /* (seven rows fit under the bars; the heading gives way to the seventh) */
                cv_text(4, y, &FONT_S, rows ? "SINCE POWER-ON" : "SINCE POWER-ON: NONE", C_GRAY);
                y += 18;
            }
            if (ov)
                ld_count(y, "OVERLOADS", ov, gld.hard, 1), y += 18;
            if (gld.sv_n)
                ld_saver(y), y += 18;
            for (i = 0; i < 6u; i++)
                if (cnt[i] && y <= 188)
                    ld_count(y, NM[i], cnt[i], 0, 0), y += 18;
        }
        cv_oy = 0;
        cv_blit(0, 34 + pass * 124u);
    }
}

static void enc_drop(void)                             /* knob turns nobody takes */
{
    uint32_t k;
    for (k = 0; k < NE; k++)
        panel_enc(k);
}
