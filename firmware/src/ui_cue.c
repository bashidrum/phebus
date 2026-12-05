/* SPDX-License-Identifier: GPL-3.0-only */
/* THE SCREEN'S CUES (Ben, 5 Dec 2026, review-shots/cues-mockups, direction A): "the screen should mostly be just cues for what
 * the buttons actually do and vaguely keeping track of things, and art work". One grid on every screen, top to bottom:
 *
 *   header band   y 0..31    the page's name in the 2x face, black on the colour of what the page acts on (a voice's; the
 *                            whole mix's grey; HOME's: white on black), page dots at the right, a big - and + only where OCT- / OCT+ do something
 *   play strip    y 32..35   a 60 px segment across with the bar's position, red while recording; gone when stopped
 *   stage         y 36..135  art at rest (his screensaver scene, a slow-moving backdrop), or the page's picture where one says
 *                            something; while a knob turns: that knob big, ~1.2 s after the last touch, then a 0.3 s 2 x 2
 *                            checker dissolve back
 *   knob cues     y 136..209 four 60 px columns, one under each knob: its name in the tall face, its value in the 2x face (the
 *                            tall one past three letters), a 3 px bar
 *   track strip   y 212..239 the mascots, as ever (ui_op.c op_trackbar)
 *
 * Nothing he must read at rest is under 32 px tall (the small face stays for LOAD, ABOUT and SYSTEM, read up close). Each zone
 * redraws only when its signature changes; the art (the power-on's background scene, low resolution) ~15 times a second,
 * coarser and slower under load, held only just after the guard cut hard (ui_vis.c vis_bg_pace). Included by ui_studio.c. */
#define CUE_HEAD_H 32
#define CUE_STRIP_Y 32
#define CUE_STAGE_Y 36
#define CUE_STAGE_H 100
#define CUE_KNOB_Y 136
#define CUE_KNOB_H 76                                   /* (to the track strip's rule: rows 210, 211 black) */
#define CUE_HOLD_MS 1200u                               /* the detail stays this long after the last touch */
#define CUE_FADE_MS 300u                                /* then dissolves, two checker steps */

static uint32_t nav_cat(uint32_t *k, uint32_t *n);      /* (ui_nav.c) */
static void pm_words(const char **m, const char **p);   /* (ui_input.c) */
static int32_t batt_level(void);                        /* (ui_draw.c) */
static uint8_t proj_unsaved;                            /* (ui_op.c) */
static uint32_t vis_bg_pace(void);                      /* (ui_vis.c: the background's pace, 0: held) */
static void vis_stage_paint(void);                      /* (ui_vis.c: the background scene into the stage's canvas) */
static int msg_rec(void);                               /* (ui_drum.c) */

/* the header's word for each category: the page's family, whole where it fits beside its dots (Ben's Rytm words kept: SRC,
 * FLTR, AMP on the drums) */
static const char *const CUE_NAME[CT_N] = {
    [CT_OSC] = "OSC", [CT_FILT] = "FILTER", [CT_AMP] = "AMP ENV", [CT_FENV] = "FILT ENV", [CT_LFO1] = "LFO 1",
    [CT_LFO2] = "LFO 2", [CT_MATRIX] = "MATRIX", [CT_INS] = "INSERT", [CT_SENDS] = "SENDS", [CT_SLICER] = "SLICER",
    [CT_MIX] = "MIX", [CT_DFILT] = "KIT FILT", [CT_DINS] = "INSERT", [CT_DSENDS] = "SENDS", [CT_DSLICER] = "SLICER",
    [CT_ARP] = "ARP", [CT_KEY] = "KEY", [CT_GLOBAL] = "GLOBAL", [CT_SYSTEM] = "SYSTEM", [CT_MIDI] = "MIDI",
    [CT_PRESETS] = "PRESETS", [CT_USER] = "USER", [CT_TOOLS] = "TOOLS", [CT_HOME] = "HOME", [CT_TRIG] = "TRIG",
    [CT_PATT] = "PATTERN", [CT_PATTS] = "PATTERNS", [CT_SRC] = "SRC", [CT_FLTR] = "FLTR", [CT_DAMP] = "AMP",
    [CT_DLFO] = "LFO", [CT_CHROM] = "CHROMATIC", [CT_DEVICE] = "DEVICE", [CT_SAVER] = "SAVER", [CT_SPATT] = "PATTERNS",
    [CT_KITS] = "KITS", [CT_STUT] = "STUTTER", [CT_PROJ] = "PROJECT",
};

/* the band's colour: a voice's own; anything else (the whole mix's, white, a grey) the whole mix's grey; red stays red (REC),
 * black too (HOME's: Ben, 5 Dec 2026, "I also don't love that the bar for 'home' is white and not black": its word white) */
static uint16_t cue_fill(uint16_t c)
{
    uint32_t v;
    for (v = 0; v < 4u; v++)
        if (TE_COL[v] == c)
            return c;
    return c == TE_RED ? c : C_BLACK;   /* (Ben, 5 Dec: "All black": every whole-mix band black, its words white) */
}
static int32_t sp_t = 40, sp_b = 114, sp_l = 8, sp_r = 232;   /* (ui_op.c's plots: their rows and columns, set by who draws) */
static uint32_t cue_hash(uint32_t h, const char *s) { return studio_hash(h * 31u + 7u, s ? s : "\1"); }

/* ---------------------------------------------------------------- header band --- */
static uint32_t cue_head_n, cue_head_k;                 /* (the host tests: the dots last drawn, -/+ bits, the name) */
static uint8_t cue_head_pm;
static char cue_head_name[12];
static const char *cue_chip;                            /* set for one band: a short state word, in a black chip (FILL, PF 2) */
static int8_t cue_dot_play = -1;                        /* set for one band: the dot of the page that plays now (underlined) */
static int cue_batt_low(void) { return song.batt_raw && batt_level() <= 1 && !(usb.config && !usb.suspended); }
/* name in the 2x face at x 8; at the right: the battery (only when low), the unsaved dot, then right (a word: the pattern
 * letter, a number) or the page dots between a big - and + (pm: bit 0 OCT- does something, bit 1 OCT+) */
static void cue_band(const char *name, uint16_t col, uint32_t n, uint32_t k, uint32_t pm, const char *right, uint32_t *cache)
{
    uint16_t bg = cue_fill(col), fg = bg == C_BLACK ? C_WHITE : C_BLACK;
    char nm[12];
    int32_t x = 236, room;
    uint32_t sig = cue_hash(cue_hash(n * 977u + k * 31u + pm * 7u + bg * 3u + (uint32_t)cue_batt_low() * 99991u + (uint32_t)(cue_dot_play + 1) * 7919u +
                                     proj_unsaved * 31337u, name), right);
    sig = cue_hash(sig, cue_chip);
    cue_head_n = n, cue_head_k = k, cue_head_pm = (uint8_t)pm;
    str_cpy(cue_head_name, name ? name : "", sizeof cue_head_name);
    if (!ui.force && sig == *cache)
        return;
    *cache = sig;
    cv_begin(240, CUE_HEAD_H, bg);
    if (cue_batt_low()) {                               /* the battery, only when it wants charging: a red cell, black outline */
        op_box(x - 20, 10, 18, 12, fg);
        cv_rect(x - 2, 13, 2, 6, fg);
        cv_rect(x - 18, 12, 5, 8, TE_RED);
        x -= 26;
    }
    if (proj_unsaved) {                                 /* work not yet in flash (project.c autosave_tick): a black dot */
        te_disc(x - 5, 16, 4, fg);
        x -= 14;
    }
    if (right && right[0]) {
        x -= text_w(&FONT_L, right);
        cv_text(x, 0, &FONT_L, right, fg);
        x -= 8;
    } else {
        if (pm & 2u) {
            x -= 16;
            cv_text(x, 0, &FONT_L, "+", fg);
            x -= 2;
        }
        if (n > 1u) {
            uint32_t i;
            if (n > 6u)
                n = 6u;
            for (i = n; i-- > 0u;) {
                int32_t cx = x - 8;
                if (i == k % n) {
                    te_disc(cx, 16, 6, fg);
                } else {
                    te_disc(cx, 16, 5, fg);
                    te_disc(cx, 16, 3, bg);
                }
                if ((int32_t)i == cue_dot_play)         /* (the bar that plays: a line under its dot) */
                    cv_rect(cx - 6, 25, 13, 3, fg);
                x -= 16;
            }
            x -= 2;
        }
        if (pm & 1u) {
            x -= 16;
            cv_text(x, 0, &FONT_L, "-", fg);
        }
        x -= 6;
    }
    if (cue_chip) {                                     /* a state the bar is in (FILL, PERFORM pads latched): a black chip */
        int32_t w = (int32_t)str_len(cue_chip) * 8 + 8;
        x -= w;
        cv_rect(x, 2, w, 28, fg);
        cv_text_tall(x + 4, -2, cue_chip, bg);
        x -= 6;
    }
    room = x - 8;
    str_cpy(nm, name ? name : "", sizeof nm);
    while (nm[0] && text_w(&FONT_L, nm) > room)
        nm[str_len(nm) - 1u] = 0;
    cv_text(8, 0, &FONT_L, nm, fg);
    cv_blit(0, 0);
}
/* FILL and PERFORM's latched pads, the bar's own state: the chip (else none) */
static void cue_chip_state(void)
{
    static char f[8];
    cue_chip = 0;
    if (fill_now && perf.lat) {
        str_cpy(f, "F+P", 8);
        fmt_int(f + 3, (int32_t)pf_count(perf.lat));
        cue_chip = f;
    } else if (fill_now) {
        cue_chip = "FILL";
    } else if (perf.lat) {
        str_cpy(f, "PF ", 8);
        fmt_int(f + 3, (int32_t)pf_count(perf.lat));
        cue_chip = f;
    }
}
/* what OCT- and OCT+ do on this screen (ui_input.c pm_words), as the band's - and + bits (1, 2) */
static const char *pm_shown_m, *pm_shown_p;             /* (ui_nav.c: the host tests read the words) */
static uint32_t cue_pm(void)
{
    const char *m, *p;
    pm_words(&m, &p);
    pm_shown_m = m, pm_shown_p = p;
    return (m ? 1u : 0u) | (p ? 2u : 0u);
}
/* a page screen's band: its category's word, its dots, -/+ where OCT does something here (ui_input.c pm_words) */
static void cue_page_band(uint16_t col, const char *name, uint32_t *cache)
{
    uint32_t k, n, c = nav_cat(&k, &n), pm = cue_pm();
    if (!name)
        name = c < CT_N && CUE_NAME[c] ? CUE_NAME[c] : "";
    cue_chip_state();
    cue_band(name, col, n, k, pm, 0, cache);
    cue_chip = 0;
}

/* ---------------------------------------------------------------- play strip --- */
/* the bar's position: a 60 px segment across, the colour of the page's (white on the whole mix's), red while recording;
 * gone when stopped. Its own little canvas (4 rows), redrawn when the segment moves */
static void cue_strip(uint16_t col, uint32_t *cache)
{
    const track_t *t = song.sel == TRK_DRUM ? TDRUM : TSEL;
    uint32_t len = trk_len(t), pos = song.playing && len ? t->seq_idx % len % 16u : 0u;
    uint16_t c = song.rec || sr_on ? TE_RED : cue_fill(col) == C_BLACK ? G_5 : col;
    uint32_t sig = song.playing ? 1u + pos * 7u + c * 131u : 0u;
    if (!ui.force && sig == *cache)
        return;
    *cache = sig;
    cv_begin(240, 4, C_BLACK);
    if (song.playing) {
        cv_rect(0, 0, 240, 2, G_1);
        cv_rect((int32_t)pos * 12, 0, 60, 2, c);
    }
    cv_blit(0, CUE_STRIP_Y);
}

/* ---------------------------------------------------------------- the stage --- */
/* What the stage shows, worked out once a frame by stage_open: the page's art or picture, a knob's detail while it is being
 * turned (from the knob cues: op_dials passes the hot column), a message (ui.msg) over either. The detail: the knob's name in
 * the 2x face, its value in the 4x face, a bar across; on a picture page the picture stays live and the name and value sit in
 * its corners */
enum { STG_ART = 1, STG_PIC = 2, STG_OWN = 4, STG_STILL = 8 };   /* (OWN: art paced as the art, painted by the screen (HOME's
                                                         * FLOW band); STILL: no new frame of it) */
static struct {
    uint32_t t;                                         /* (ms) the last touch: the detail shows until t + CUE_HOLD_MS + fade */
    uint32_t art_ms, sig;
    uint16_t art_n, col;                                /* the art's frame count (its pace); the touched knob's colour */
    int16_t ratio;
    char lab[8], val[10];
    uint8_t go, kind;                                   /* (stage_open .. stage_close) */
} stg;
static uint8_t stg_shown;                               /* (the host tests: 0 art/picture, 1 the detail, 2, 3 its dissolve) */
static uint8_t stg_art_now;                             /* (the host tests: the stage last asked for is art) */
static uint32_t stg_frame;                              /* the frame a screen last had a stage (ui_big.c: the overlay goes in it) */
static uint32_t ov_stage_sig(void);                     /* (ui_big.c: the overlay, in the stage) */
static void ov_stage(void);
/* something held shown big in the stage (a step: the drum screen's, the GRID's): fn draws it into the stage's canvas; sig what
 * it shows. It stays CUE_HOLD_MS after the last frame held, then dissolves as a knob's detail does; the knobs turned while it
 * is held leave it be (stg_holding: set each frame something is held) */
static void (*stg_fn)(void);
static uint32_t stg_hsig;
static uint8_t stg_holding;
static void stage_hold(void (*fn)(void), uint32_t sig)
{
    stg_fn = fn, stg_hsig = sig, stg_holding = 1;
    stg.t = fm1_ms | 1u;
} static void stage_touch(const char *lab, const char *val, int32_t ratio, uint16_t col, int fresh)
{
    if (stg_holding || (stg_fn && !fresh))
        return;
    stg_fn = 0;
    if (fresh)
        stg.t = fm1_ms | 1u;
    str_cpy(stg.lab, lab, sizeof stg.lab);
    str_cpy(stg.val, val, sizeof stg.val);
    stg.ratio = (int16_t)(ratio < 0 ? -1 : ratio > 1000 ? 1000 : ratio);
    stg.col = col;
}
static void stage_quiet(void) { stg.t = 0; }
          /* (a screen change: no detail carried over) */
/* the detail's phase now: 0 none, 1 whole, 2 half (the checker), 3 a quarter */
static uint32_t stage_phase(void)
{
    uint32_t e;
    if (!stg.t)
        return 0;
    e = fm1_ms - (stg.t & ~1u);
    if (e < CUE_HOLD_MS)
        return 1;
    if (e < CUE_HOLD_MS + CUE_FADE_MS / 2u)
        return 2;
    if (e < CUE_HOLD_MS + CUE_FADE_MS)
        return 3;
    stg.t = 0;
    return 0;
}
static int stage_recent(void) { return stage_phase() != 0u; }
static void stage_mask(uint32_t ph)
{
    cv_msk = (uint8_t)(ph >= 2u);
    cv_msk_m = (uint8_t)(ph == 3u ? 3u : 1u);
    cv_msk_v = 0;
}
static void stage_detail(void)                          /* the whole stage: name, value big, bar */
{
    uint16_t c = cue_fill(stg.col) == C_BLACK ? G_4 : stg.col;
    int32_t vw = text_w(&FONT_XL, stg.val);
    cv_rect(0, 0, 240, CUE_STAGE_H, C_BLACK);
    if (stg_fn) {
        stg_fn();
        return;
    }
    cv_text(8, 4, &FONT_L, stg.lab, c);
    if (vw <= 224)
        cv_text(234 - vw, 22, &FONT_XL, stg.val, C_WHITE);
    else
        cv_text(234 - text_w(&FONT_L, stg.val), 46, &FONT_L, stg.val, C_WHITE);
    if (stg.ratio >= 0) {
        int32_t e = stg.ratio * 224 / 1000;
        cv_rect(8, 88, 224, 8, G_2);
        cv_rect(8, 88, e, 8, c);
        cv_rect(8 + e - 1, 84, 3, 16, C_WHITE);
    }
}
static void stage_corner(void)                          /* over a picture: the name top left, the value top right */
{
    uint16_t c = cue_fill(stg.col) == C_BLACK ? G_4 : stg.col;
    int32_t lw = text_w(&FONT_L, stg.lab) + 12, vw = text_w(&FONT_XL, stg.val);
    if (stg_fn) {
        stage_detail();
        return;
    }
    if (vw > 128)
        vw = text_w(&FONT_L, stg.val);
    cv_rect(0, 0, lw, 34, C_BLACK);
    cv_text(6, 1, &FONT_L, stg.lab, c);
    cv_rect(240 - vw - 8, 0, vw + 8, vw > 128 ? 34 : 66, C_BLACK);
    if (text_w(&FONT_XL, stg.val) <= 128)
        cv_text(236 - vw, 1, &FONT_XL, stg.val, C_WHITE);
    else
        cv_text(236 - vw, 1, &FONT_L, stg.val, C_WHITE);
}
static void stage_message(void)                         /* a message: a bar across the stage's middle (red: recording) */
{
    uint16_t bg = msg_rec() ? TE_RED : C_WHITE;
    cv_rect(0, 30, 240, 40, bg);
    if (text_w(&FONT_L, ui.msg) <= 232)
        cv_text(120 - text_w(&FONT_L, ui.msg) / 2, 34, &FONT_L, ui.msg, C_BLACK);
    else
        cv_text_tall(120 - (int32_t)str_len(ui.msg) * 4, 34, ui.msg, C_BLACK);
}
static void stage_canvas(void)
{
    cv_begin(240, CUE_STAGE_H, C_BLACK);
    cv_oy = 0;
}
/* a screen's stage: kind STG_ART (the art, the screen may add to it: stage_open returns 1 with the art painted) or STG_PIC (the
 * screen's own picture: 1, draw it now into the cleared 240 x 100 canvas). sig: what the screen's part shows. 0: nothing to
 * draw (the stage as it is, or the whole detail already drawn). After a 1, stage_close */
static int stage_open(uint32_t kind, uint32_t sig)
{
    uint32_t ph = stage_phase(), art = 0, ov = ui.ov_t && (ui.ov_on & 0x80u) ? ov_stage_sig() : 0u;
    stg_frame = ui.frame;
    stg_art_now = (uint8_t)((kind & STG_ART) != 0u);
    if (ov) {                                           /* what changed your work, big, header and knobs kept (ui_big.c) */
        stg.go = 0;
        if (!ui.force && ov == stg.sig)
            return 0;
        stg.sig = ov;
        stage_canvas();
        ov_stage();
        cv_blit(0, CUE_STAGE_Y);
        return 0;
    }
    if ((kind & STG_ART) && !(kind & STG_STILL) && (ph != 1u || ui.msg_t)) {   /* the art's pace (ui_vis.c vis_bg_pace: 0,
                                                         * held a moment after the guard cut hard) */
        uint32_t every = vis_bg_pace();
        if (!every)
            stg.art_ms = fm1_ms - 4096u;                /* (held: the next picture the moment it may move again) */
        else if (fm1_ms - stg.art_ms >= every || ui.force)
            stg.art_n++, stg.art_ms = fm1_ms;
        art = stg.art_n;
    }
    sig = sig * 31u + kind * 7u + ph * 131u + art * 65599u + (ui.msg_t ? studio_hash(9u, ui.msg) + msg_rec() : 0u);
    if (ph)
        sig = stg_fn ? sig + stg_hsig * 2654435761u : cue_hash(cue_hash(sig + (uint32_t)stg.ratio * 3u + stg.col, stg.lab), stg.val);
    stg_shown = (uint8_t)ph;
    stg.go = 0;
    if (!ui.force && sig == stg.sig)
        return 0;
    stg.sig = sig;
    stg.kind = (uint8_t)kind;
    stage_canvas();
    if (((kind & STG_ART) || stg_fn) && ph == 1u) {     /* the whole detail: nothing of the page's under it */
        stage_detail();
        if (ui.msg_t)
            stage_message();
        cv_blit(0, CUE_STAGE_Y);
        return 0;
    }
    if (kind == STG_ART)
        vis_stage_paint();
    stg.go = 1;
    return 1;
}
static void stage_close(void)
{
    uint32_t ph = stage_phase();
    if (!stg.go)
        return;
    stg.go = 0;
    cv_oy = 0;
    if (ph) {
        stage_mask(ph);
        if (stg.kind & STG_ART)
            stage_detail();
        else
            stage_corner();
        cv_msk = 0;
    }
    if (ui.msg_t)
        stage_message();
    cv_blit(0, CUE_STAGE_Y);
}
/* a stage of art alone */
static void stage_art(uint32_t sig)
{
    if (stage_open(STG_ART, sig))
        stage_close();
}
/* an empty stage (a page with nothing to show and no art: LOAD's, ABOUT's own) */

/* ---------------------------------------------------------------- knob cues --- */
/* one column: name (tall face, the colour of what it acts on; dim: grey), value (2x face up to three letters, else tall; near
 * white; turning: a chip in the colour, black; locked on a held step: a frame in the colour), a 3 px bar (52 px). Dim: the name
 * grey, the value grey, no bar ("--": no value) */
static uint16_t cue_lab_bg[4];                          /* (the mixer) a colour behind a knob's name: muted yellow, soloed ice blue */
static uint32_t cue_tall_count;                         /* (the host tests: text drawn smaller than 32 px tall at rest) */
static void cue_knob_col(int32_t x0, const char *lab, const char *val, int32_t ratio, uint16_t col, uint32_t hot, uint32_t lk,
                         uint32_t dim, uint32_t mark)
{
    int32_t cx = x0 + 30, vw;
    char l[8], v[10];
    uint32_t big;
    str_cpy(l, lab, sizeof l);
    while (str_len(l) > 7u)
        l[str_len(l) - 1u] = 0;
    if (cue_lab_bg[(x0 / 60) & 3]) {
        cv_rect(cx - (int32_t)str_len(l) * 4 - 3, 4, (int32_t)str_len(l) * 8 + 6, 28, cue_lab_bg[(x0 / 60) & 3]);
        cv_text_tall(cx - (int32_t)str_len(l) * 4, 2, l, C_BLACK);
    } else {
        cv_text_tall(cx - (int32_t)str_len(l) * 4, 2, l, dim ? G_3 : col);
    }
    str_cpy(v, val, sizeof v);
    while (str_len(v) > 7u)
        v[str_len(v) - 1u] = 0;
    if (dim && v[0] == '-' && v[1] == '-')
        v[0] = 0;
    big = str_len(v) <= 3u;
    vw = big ? text_w(&FONT_L, v) : (int32_t)str_len(v) * 8;
    if (v[0]) {
        uint16_t vc = dim ? G_3 : G_5;
        if (hot) {
            cv_rect(x0 + 2, 35, 56, 34, col);
            vc = C_BLACK;
        } else if (lk) {
            op_box(x0 + 2, 35, 56, 34, col);
            op_box(x0 + 3, 36, 54, 32, col);
        }
        if (big)
            cv_text(cx - vw / 2, 36, &FONT_L, v, vc);
        else
            cv_text_tall(cx - vw / 2, 36, v, vc);
    }
    if (ratio >= 0 && !dim) {
        int32_t e = clamp(ratio, 0, 1000) * 52 / 1000;
        cv_rect(x0 + 4, 70, 52, 3, G_2);
        cv_rect(x0 + 4, 70, e, 3, hot ? C_WHITE : col);
    }
    if (mark) {                                         /* something mapped onto it (ui_map.c): a small wave, top right */
        int32_t mx = x0 + 49, my = 4;
        if ((int32_t)str_len(l) * 8 > 36)
            my = 28;
        cv_rect(mx, my + 2, 2, 2, col), cv_rect(mx + 2, my, 2, 2, col), cv_rect(mx + 4, my + 2, 2, 2, col);
        cv_rect(mx + 6, my + 4, 2, 2, col), cv_rect(mx + 8, my + 2, 1, 2, col);
    }
}

/* ---------------------------------------------------------------- stage pieces --- */
static uint16_t cue_tint(uint16_t c)                    /* a quarter of a colour on black (the chosen line's bar) */
{
    uint32_t r = (uint32_t)(c >> 11) / 4u, g = (uint32_t)((c >> 5) & 63u) / 4u, b = (uint32_t)(c & 31u) / 4u;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static void cue_text_c(int32_t y, const char *s, uint16_t c, int big)   /* centred: the 2x face (big, where it fits), else tall */
{
    if (big && text_w(&FONT_L, s) <= 236)
        cv_text(120 - text_w(&FONT_L, s) / 2, y, &FONT_L, s, c);
    else
        cv_text_tall(120 - (int32_t)str_len(s) * 4, y, s, c);
}
/* a chooser's three lines (mock 07): the one before in the tall face, grey; the chosen one large on a bar of its colour; the one
 * after, grey */
static void cue_list3(const char *up, const char *cur, const char *dn, uint16_t col, uint16_t cc)
{
    if (up && up[0])
        cue_text_c(2, up, G_3, 0);
    cv_rect(0, 36, 240, 40, cue_tint(col));
    cue_text_c(40, cur, cc, 1);
    if (dn && dn[0])
        cue_text_c(78, dn, G_3, 0);
}
/* four tiles A-D with their letters in the 4x face (mock 04): playing solid, stored outlined in col, queued outlined white,
 * empty a grey outline; pick: the one a knob points at, white-framed; bars: a white bar on the tiles a key would store into
 * (SAVE held: "HOLD SAVE + KEY" as a picture) */
static void cue_tiles4(uint32_t stored, int32_t playing, int32_t next, int32_t pick, uint32_t bars, uint16_t col)
{
    int32_t c;
    for (c = 0; c < 4; c++) {
        int32_t x = c * 60 + 3, y = 4, w = 54, h = 92;
        char L[2] = {(char)('A' + c), 0};
        uint16_t fc;
        if (c == playing) {
            cv_rect(x, y, w, h, col);
            fc = C_BLACK;
        } else if (c == next || c == pick) {
            op_box(x, y, w, h, C_WHITE), op_box(x + 1, y + 1, w - 2, h - 2, C_WHITE), op_box(x + 2, y + 2, w - 4, h - 4, C_WHITE);
            fc = C_WHITE;
        } else if ((stored >> c) & 1u) {
            op_box(x, y, w, h, col), op_box(x + 1, y + 1, w - 2, h - 2, col), op_box(x + 2, y + 2, w - 4, h - 4, col);
            fc = col;
        } else {
            op_box(x, y, w, h, G_2), op_box(x + 1, y + 1, w - 2, h - 2, G_2);
            fc = bars ? G_3 : G_2;
        }
        cv_text(x + w / 2 - 16, y + 10, &FONT_XL, L, fc);
        if ((bars >> c) & 1u)
            cv_rect(x + 6, y + h - 14, w - 12, 6, c == playing ? C_BLACK : C_WHITE);
    }
}
/* a row of 16 steps at y: hits in col, the rest dark, step `held` white and taller */
static void cue_step_row(int32_t y, uint32_t on, int32_t held, uint16_t col)
{
    int32_t i;
    for (i = 0; i < 16; i++) {
        int32_t x = 6 + i * 14 + (i / 4) * 2;
        if (i == held)
            cv_rect(x - 1, y - 3, 14, 22, C_WHITE);
        else
            cv_rect(x, y, 12, 16, (on >> i) & 1u ? col : TE_G2);
    }
}

/* ---------------------------------------------------------------- cutoffs in Hz --- */
/* (5 Dec 2026, Ben: "The filter value 0-100 is meaningless. Would be much preferred if it showed an actual hz value") the
 * selected voice's CUTOFF at v as its engine makes it, before the envelope, the LFO and KEY move it (the knob's own):
 *   ACID, LP 24   the 303's own: 314 Hz x 2^(v / 127 x 2.93) (acid303.c bass303_set BASS303_CUTOFF)
 *   JUNO, LP 24   the Juno's ladder: the voice card's profile at v x 32 (juno_dsp.c jn_vcf_coef, the table's TPT gain G =
 *                 g / (1 + g), g = tan(pi fc / fs)), pulled by RESO as it pulls it
 *   any other     the voice filter (vfilt.c vf_gain): 20 Hz x 2^(v / 12.7), at most 1.28 fs / pi (~18 kHz) */
static float cue_atanf(float g)                         /* atan for g >= 0 (0.3 % or better) */
{
    float a = g > 1.0f ? 1.0f / g : g, r = a * (0.9998660f + a * a * (-0.3302995f + a * a * (0.1801410f + a * a * (-0.0851330f + a * a * 0.0208351f))));
    return g > 1.0f ? 1.57079633f - r : r;
}
static uint32_t vcut_hz(int32_t v)
{
    const track_t *t = TSEL;
    uint32_t e = t->eng_req % NENGINES;
    v = clamp(v, 0, 127);
    if (t->p[P_FTYPE] == VF_LP24 && e == ENGI_ACID)
        return (uint32_t)(314.0f * fm_exp2f((float)v * (2.930586688f / 127.0f)) + 0.5f);
    if (t->p[P_FTYPE] == VF_LP24 && e == ENGI_JUNO) {
        int32_t g1 = ((int32_t)JN_VCF_G1[(uint32_t)v * 32u] * (int32_t)JN_PEAK_PULL[clamp(t->p[P_FRES], 0, 127)]) >> 12;
        float G = (float)(g1 > 32767 ? 32767 : g1) * (1.0f / 32768.0f);
        return (uint32_t)(cue_atanf(G / (1.0f - G)) * ((float)FS / 3.14159265f) + 0.5f);
    }
    {
        float x = 20.0f * fm_exp2f((float)v * (1.0f / 12.7f));
        return (uint32_t)((x > 1.28f * (float)FS / 3.14159265f ? 1.28f * (float)FS / 3.14159265f : x) + 0.5f);
    }
}
