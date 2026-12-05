/* SPDX-License-Identifier: GPL-3.0-only */
/* PERFORM on the screen and the knobs (PHEBUS wave 6; wave 13: the PERFORM set). Included by ui_layers.c: it is the FX layer
 * (hold FX; held 0.4 s untouched and let go, it stays, as GLO's mixer does; FX again or any page button leaves). The engine
 * and the pads: punch.c perf_*.
 *   header    (wave 7: every screen's) FX, PERFORM (PERF and how many while pads are latched), the tempo, the transport
 *   caption   under it: the last pad pressed, in words, and its state; LOCK while it stays open; a message
 *   black row (PERFORM in columns) the 11 black keys in key order on one line, over the pads as the black keys sit over
 *             the white: 1 2 3 (the voices' mutes, in their colours), KIK TOP S+C H+S (the drum mutes, teal: each acts on
 *             that voice only), REV STP DN UP (the extras, white and grey: the whole mix); a wider gap between the three
 *             groups. Unpressed they are black (black keys), a line under each; pressed, filled as the pads
 *   pads      the 16 white keys in four columns of four, one type each, keys running top to bottom in a column as on the
 *             drum grid: REPEAT 1/1 1/2 1/4 1/8 (keys 1..4) / TIME 1/16 HALF ECHO VERB (5..8) / FILTER ISO LO ISO MID ISO
 *             HI MOTION (9..12) / COLOUR CRUSH PHASER JET VOWEL (13..16), a quiet heading over each column. Held: white.
 *             Latched: grey with a white dot. Played by the lane (recorded): grey with a white bar under it. The knobs'
 *             pad: outlined
 *   dials     its four knobs, the drum and synth pages' dials (ui_drum.c op_dials; KNOB 4 is AMOUNT wherever a pad has
 *             one), white-grey
 * The effects act on the whole mix: white and grey (the colour rule); a mute acts on one voice: its colour. */
/* (the screen's cues) the geometry, on the screen: the black keys' cells rows 1 .. 32 (pf_cell), the pads 56 x 31 from y 38, 34
 * apart (pf_padbox); PF_Y the pads' band */
#define PF_Y 36
#define PF_BK_Y (-35)                                   /* (the black keys' row: above the pads' band, rows 1 .. 32) */
#define PF_BK_H 32
#define PF_PAD_W 56
#define PF_PAD_H 31
#define PF_COL_X(c) (2 + (int32_t)(c) * 60)
#define PF_PAD_X(i) PF_COL_X((i) / 4u)                  /* white key i+1: column i / 4, row i % 4 (top to bottom) */
#define PF_PAD_Y(i) (2 + (int32_t)((i) % 4u) * 34)
static const char *const PF_HEAD[4] = {"REPEAT", "TIME", "FILTER", "COLOUR"};
static const char *const PF_BK_LAB[11] = {"1", "2", "3", "KIK", "TOP", "S+C", "H+S", "REV", "STP", "DN", "UP"};
static const char *const VOW_NAME[5] = {"U", "O", "A", "E", "I"};
static uint16_t pf_col(uint32_t p)                      /* a pad's family colour: a mute its voice's, an effect white */
{
    if (p >= PF_MV1 && p <= PF_MV3)
        return TE_COL[p - PF_MV1];
    if (p >= PF_MKICK && p <= PF_MHTSN)
        return TE_COL[TRK_DRUM];
    return C_WHITE;
}
static uint32_t pf_knob_pad(uint32_t p) { return p == PF_ISOM || p == PF_ISOH ? PF_ISOL : p; }   /* (the isolator: one set) */
static void pf_knob_fmt(uint32_t p, uint32_t k, int32_t x, char *v, int32_t *ratio)   /* a knob at x, as shown, and where it
                                                         * sits (the STUTTER lane's moves show theirs: ui_stut.c) */
{
    const pk_t *d = &PFD[p % PF_NPAD].k[k & 3u];
    v[0] = 0;
    *ratio = -1;
    switch (d->kind) {
    case KK_NONE:
        return;
    case KK_LIST:
        str_cpy(v, d->names[clamp(x, d->lo, d->hi)], 8);
        break;
    case KK_SEMI:
        if (x > 0)
            v[0] = '+', fmt_int(v + 1, x);
        else
            fmt_int(v, x);
        break;
    case KK_VOW: {                                      /* (wave 13) the vowel, between two: both ("A-E") */
        int32_t a = clamp(x, 0, 40) / 10, f = clamp(x, 0, 40) % 10;
        str_cpy(v, VOW_NAME[f >= 7 && a < 4 ? a + 1 : a], 4);
        if (f >= 3 && f < 7 && a < 4) {
            str_cpy(v + 1, "-", 2);
            str_cpy(v + 2, VOW_NAME[a + 1], 2);
        }
        break;
    }
    case KK_CUT:                                        /* the filters' cutoff, in Hz (params.c fmt_hz: 850 HZ, 1.2K) */
        fmt_hz(v, CUTOFF_HZ[clamp(x, 0, 127)]);
        break;
    case KK_X:                                          /* crush's RATE: 1 = every sample (OFF) */
        if (x <= 1)
            str_cpy(v, "OFF", 4);
        else
            fmt_int(v, x);
        break;
    default:
        fmt_int(v, x);
        break;
    }
    *ratio = d->hi > d->lo ? (x - d->lo) * 1000 / (d->hi - d->lo) : 0;
}
static void pf_knob_str(uint32_t p, uint32_t k, char *v, int32_t *ratio)   /* a knob's value now, as shown */
{
    pf_knob_fmt(p, k, perf.par[pf_knob_pad(p % PF_NPAD)][k & 3u], v, ratio);
}
/* KNOB k turned s on PERFORM: the last pad's knob. Turned while the pad plays: kept for a recording (perf.kn) */
static void perf_knob(uint32_t k, int32_t s)
{
    uint32_t p = perf.last % PF_NPAD, q = pf_knob_pad(p), i;
    const pk_t *d = &PFD[p].k[k & 3u];
    int32_t x;
    if (d->kind == KK_NONE)
        return;
    x = perf.par[q][k] + (d->hi - d->lo > 20 ? accel(EN_K1 + k, s, d->hi - d->lo) : (s > 0 ? 1 : -1));
    x = clamp(x, d->lo, d->hi);
    if (q == PF_ISOL)                                   /* (wave 13: the three isolator pads share their crossovers) */
        for (i = PF_ISOL; i <= PF_ISOH; i++)
            perf.par[i][k] = (int8_t)x;
    perf.par[q][k] = (int8_t)x;
    if (((perf.held | perf.lat) >> p) & 1u) {           /* (recorded with the pad's span, if a take is on) */
        perf.knv[p] = perf.par[q][k];
        perf.kn[p] = (uint8_t)(k + 1u);
    }
}
static uint32_t perf_shown_sig(void)
{
    return perf.held * 3u + perf.lat * 7u + perf.lane * 13u + perf.last * 104729u;
}
static void pf_text(int32_t x, int32_t w, int32_t y, const char *n, uint16_t c)   /* its letters centred in x..x+w */
{
    int32_t tw = text_w(&FONT_S, n);
    if (tw > w - 4) {                                   /* (review V5: a long name, ISO MID, set tight, clear of its edges) */
        cv_text_tight(x + (w - cv_text_tight(0, 0, n, 0, 0) + 1) / 2, y, n, c, 1);
        return;
    }
    cv_text(x + (w - tw + 1) / 2, y, &FONT_S, n, c);
}
/* a pad or a chip: its state's fill, its label, a dot when latched, a bar when the lane plays it. col: its family (white: an
 * effect on the whole mix; a voice's colour: a mute of that voice). A chip (a black key): black till pressed, a line under it;
 * its line as wide as its letters, its dot at the foot (its letters fill it), its frame round it */
static void pf_pad(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t p, int chip)
{
    uint32_t b = PFB(p), held = (perf.held & b) != 0u, lat = (perf.lat & b) != 0u, lane = (perf.lane & b) != 0u;
    uint32_t v = p >= PF_MKICK ? TRK_DRUM : p - PF_MV1;
    uint16_t col = pf_col(p), mid = col == C_WHITE ? TE_G4 : TE_MID[v];
    const char *n = chip ? PF_BK_LAB[(p - PF_MV1) % 11u] : PFD[p].pad;
    int32_t ty = chip ? y - 1 : y + 2;
    if (held) {
        cv_rect(x, y, w, h, col);
        pf_text(x, w, ty, n, C_BLACK);
        return;
    }
    if (lat || lane) {
        cv_rect(x, y, w, h, mid);
        cv_rect(x + 1, y + 1, w - 2, h - 2, col == C_WHITE ? TE_G2 : TE_DIM[v]);
        pf_text(x, w, ty, n, C_WHITE);
        if (lat)
            cv_rect(x + w - 4, chip ? y + h - 3 : y + 1, 3, chip ? 2 : 3, C_WHITE);
        if (lane && !lat)
            cv_rect(x + 3, y + h - 3, w - 6, 2, C_WHITE);
        return;
    }
    if (!chip)
        cv_rect(x, y, w, h, TE_G1);
    if (col != C_WHITE) {                               /* (a mute: its name in its voice's colour, a line of it under) */
        cv_rect(x + chip, y + h - 2, w - 2 * chip, 2, TE_MID[v]);
        pf_text(x, w, ty, n, col);
        return;
    }
    if (chip)
        cv_rect(x + 1, y + h - 2, w - 2, 2, TE_G3);
    if (p == perf.last)                                 /* the knobs' pad */
        op_box(chip ? x - 1 : x, chip ? y - 1 : y, chip ? w + 2 : w, chip ? h + 2 : h, TE_G3);
    pf_text(x, w, ty, n, TE_G4);                        /* (wave 13: every pad bright, the black keys' extras too) */
}
/* (PERFORM in columns) the black keys' chips: one row, key order (F#3 .. F#5), the letters' width and a pixel each side; 2 px
 * apart (their lines 4; the voices' 3, their figures narrow), 5 between the voices, the drums and the extras; x 0..238 (a frame
 * round one: to 239) */
static void pf_cell(uint32_t i, int32_t *x, int32_t *w);
static void pf_chip_box(uint32_t i, int32_t *x, int32_t *y, int32_t *w)   /* (a black key's cell: x, y from PF_Y, its width) */
{
    pf_cell(i, x, w);
    *y = PF_BK_Y;
}
/* (the screen's cues, Ben 5 Dec 2026, mock 05 "PERFORM simplifications") PERFORM full screen while FX is held: the 11 black keys as
 * one row of pictures (the voices' mutes their mascots' heads, the drums' K T SC HS, arrows for reverse, tape stop and the
 * sweeps; muted yellow, held white), the 16 pads in four columns of four in the tall face (LOW MID HIGH for the isolator; held
 * white, latched light grey, played by the lane grey with a white bar, the knobs' pad outlined), the four knobs under them in the
 * whole mix's grey. No column headings, no caption, no track strip; a message replaces the black keys' row */
static const char *const PF_PIC_LAB[4] = {"K", "T", "SC", "HS"};
static void pf_cell(uint32_t i, int32_t *x, int32_t *w)   /* black key i's cell on the screen: x .. x + w - 1, rows 1 .. 32 */
{
    *x = 2 + (int32_t)i * 21 + (i >= 3u ? 3 : 0) + (i >= 7u ? 3 : 0), *w = 19;
}
static void pf_padbox(uint32_t i, int32_t *x, int32_t *y)   /* pad i's 56 x 31 on the screen */
{
    *x = (int32_t)(i / 4u) * 60 + 2, *y = 38 + (int32_t)(i % 4u) * 34;
}
static void pf_arrow(int32_t cx, int32_t cy, uint32_t kind, uint16_t c)   /* 0 reverse, 1 tape stop, 2 sweep down, 3 sweep up */
{
    int32_t i;
    for (i = 0; i < 8; i++) {
        if (kind == 0u) {                               /* two triangles pointing left */
            cv_rect(cx - 2 + i, cy - i, 1, 2 * i + 1, c);
            cv_rect(cx - 9 + i, cy - i, 1, 2 * i + 1, c);
        } else if (kind == 1u) {                        /* a ramp falling to a bar */
            cv_rect(cx - 8 + i, cy - 6 + i * 3 / 2, 1, 13 - i * 3 / 2, c);
        } else if (kind == 2u) {                        /* an arrow down */
            cv_rect(cx - 8 + i, cy - 1, 1, i + 1 > 9 ? 9 : i + 1, c);
            cv_rect(cx + 8 - i, cy - 1, 1, i + 1 > 9 ? 9 : i + 1, c);
        } else {                                        /* an arrow up */
            cv_rect(cx - 8 + i, cy + 1 - i, 1, i + 1, c);
            cv_rect(cx + 8 - i, cy + 1 - i, 1, i + 1, c);
        }
    }
    if (kind == 1u)
        cv_rect(cx + 2, cy - 7, 3, 14, c);
    else if (kind == 2u)
        cv_rect(cx - 2, cy - 9, 5, 9, c);
    else if (kind == 3u)
        cv_rect(cx - 2, cy + 1, 5, 9, c);
}
static void pf_word(uint32_t p, char *b)                /* a pad's word for the tall face: the isolator's bands LOW MID HIGH */
{
    const char *n = PFD[p % PF_NPAD].pad;
    if (n[0] == 'I' && n[1] == 'S' && n[2] == 'O' && n[3] == ' ')
        str_cpy(b, n[4] == 'L' ? "LOW" : n[4] == 'M' ? "MID" : "HIGH", 8);
    else
        str_cpy(b, n, 8);
}
static void pf_black_row(void)
{
    uint32_t i;
    for (i = 0; i < 11u; i++) {
        uint32_t p = PF_MV1 + i, b = PFB(p), held = (perf.held & b) != 0u, lat = (perf.lat & b) != 0u;
        int32_t x = 1 + (int32_t)i * 21 + (i >= 3u ? 3 : 0) + (i >= 7u ? 3 : 0), cx = x + 10, mute = i < 7u && lat;
        uint16_t bg = held ? C_WHITE : mute ? TE_MUTE : lat ? TE_G4 : TE_G1;
        cv_rect(x + 1, 1, 19, 32, bg);
        if (p == perf.last && !held && !lat)            /* the knobs' key: outlined */
            op_box(x + 1, 1, 19, 32, G_4);
        if (i < 3u) {
            op_dim = 0;
            op_sprite_wh(OP_SPR_HM[i], OP_HM_W, OP_HM_H, cx - 9, 9, TE_COL[i]);
        } else if (i < 7u) {
            const char *l = PF_PIC_LAB[i - 3u];
            cv_text_tall(cx - (int32_t)str_len(l) * 4, 1, l, held || mute ? C_BLACK : TE_DRUM);
        } else {
            pf_arrow(cx, 17, i - 7u, held || lat ? C_BLACK : G_5);
        }
    }
}
static void perf_screen_draw(void)
{
    static uint32_t head, body, foot;
    static char v[4][10];
    const char *lab[4], *val[4] = {v[0], v[1], v[2], v[3]};
    int32_t ratio[4];
    uint32_t i, p = perf.last % PF_NPAD, sig;
    hdr_mchip = 0;
    bk_drawn = 0x7FFu, bk_drawn_f = ui.frame;           /* (wave 11: the strip's live keys, for the lights; wave 13: all 11) */
    sig = studio_hash(perf_shown_sig() * 3u + (uint32_t)perf.cap * 7u, ui.msg_t ? ui.msg : "");
    if (ui.force || sig != head) {                      /* the black keys (or a message in their place) */
        head = sig;
        cv_begin(240, 36, C_BLACK);
        if (ui.msg_t) {
            cv_rect(0, 1, 240, 32, msg_rec() ? TE_RED : C_WHITE);
            if (text_w(&FONT_L, ui.msg) <= 236)
                cv_text(120 - text_w(&FONT_L, ui.msg) / 2, 1, &FONT_L, ui.msg, C_BLACK);
            else
                cv_text_tall(120 - (int32_t)str_len(ui.msg) * 4, 1, ui.msg, C_BLACK);
        } else {
            pf_black_row();
        }
        cv_blit(0, 0);
    }
    sig = perf_shown_sig();
    if (ui.force || sig != body) {                      /* the pads: two bands of two rows (the canvas holds 124 rows) */
        uint32_t half;
        body = sig;
        for (half = 0; half < 2u; half++) {
        cv_begin(240, 68, C_BLACK);
        cv_oy = -(int32_t)half * 68;
        for (i = 0; i < 16u; i++) {
            uint32_t b = PFB(i), held = (perf.held & b) != 0u, lat = (perf.lat & b) != 0u, lane = (perf.lane & b) != 0u;
            int32_t x = (int32_t)(i / 4u) * 60 + 2, y = 2 + (int32_t)(i % 4u) * 34;
            char w[8];
            uint16_t fg = G_5;
            pf_word(i, w);
            if (held)
                cv_rect(x, y, 56, 31, C_WHITE), fg = C_BLACK;
            else if (lat)
                cv_rect(x, y, 56, 31, G_4), fg = C_BLACK;
            else
                cv_rect(x, y, 56, 31, lane ? G_2 : G_1);
            if (lane && !held && !lat)
                cv_rect(x + 4, y + 27, 48, 2, C_WHITE);
            if (i == p && !held && !lat)
                op_box(x, y, 56, 31, G_4);
            cv_text_tall(x + 28 - (int32_t)str_len(w) * 4, y - 1, w, fg);
        }
        cv_oy = 0;
        cv_blit(0, 36 + half * 68u);
        }
    }
    for (i = 0; i < 4u; i++) {
        lab[i] = PFD[p].k[i].lab;
        pf_knob_str(p, i, v[i], &ratio[i]);
    }
    {   /* the knobs: names and values, the whole mix's grey (no bars: the track strip's rows are the pads' here) */
        uint8_t m = ui.msg_t;
        uint32_t dy = dials_y;
        ui.msg_t = 0;
        dials_y = 172;
        op_dials(lab, val, ratio, 0, 0, TE_G4, 0x50E7u + p * 977u, &foot);
        dials_y = dy;
        ui.msg_t = m;
    }
}
