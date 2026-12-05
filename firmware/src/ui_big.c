/* SPDX-License-Identifier: GPL-3.0-only */
/* THE SCREEN'S BIG WORDS (Ben, 28 Nov 2026, 23:03: "would be great if when you did clear a pattern or a voice that it came up in
 * large text that filled the whole screen, rather than small text within the display, it can be a pop up overlay"). Included by
 * ui_draw.c. Full screen, black, drawn in two bands of 120 rows (the canvas holds half the screen), only when what it shows
 * changes: audio and input never wait on it.
 *
 *   the overlay  what changed or erased your work (ui.c work_say): its words at one size (FONT_S at 3x, or 2x on up to three
 *                lines; the same pixel font every screen uses), 20 px clear of the sides, in the colour code's colour, the way
 *                back under them at 2x in light grey. 1.2 s,
 *                then gone; any button, key, knob or pad takes it away at once and still does its job (nothing is eaten)
 *   the list     (Ben, 23:03: "the list for choosing sounds ... doesn't stay on screen for longer than a fraction of a second";
 *                picker "Big list that stays") every chooser that steps through named things with a knob: the chosen name
 *                large in the middle between two thin rules, in the colour of what it belongs to, two names above and two below
 *                in grey, the count at the bottom. The first click shows it; it stays while turning and 1.5 s after the last
 *                click, then the page comes back. Any other knob, a button, a key or a pad takes it away at once and does its
 *                job. The size: as large as the list's longest name fits (3x at most, 2x at least: a name too long for that
 *                one size smaller, never cut). PRESETS (a synth voice's sound, its PRESETS page's KNOB 1 and 2; the drum
 *                screen's sound; HOME's kits), SELECT (a Type, an FX slot's type, the filter's, the LFO's wave, the kit's
 *                INSERT and SLICER, the drum screen's sound, the lane's pad), SAVE > USER's KNOB 1, GLO's named settings */
#define BIG_W 224                                       /* (8 px clear of each edge) */
static int32_t big_w(uint32_t n, uint32_t sc) { return n ? (int32_t)(8u * n - 1u) * (int32_t)sc : 0; }   /* (FONT_S: 8 px a letter,
                                                         * the last column blank) */
static uint32_t big_fit(uint32_t n, uint32_t top)       /* the biggest scale up to top that n letters fit at (1 at least) */
{
    uint32_t s = n ? (uint32_t)BIG_W / (8u * n - 1u) : top;
    return s > top ? top : s ? s : 1u;
}
/* s, n letters at most (FONT_S's bitmaps), sc times their size, centred on x = 120 */
static void big_text(int32_t y, uint32_t sc, const char *s, uint32_t n, uint16_t c)
{
    int32_t x;
    n = n < str_len(s) ? n : str_len(s);
    x = 120 - big_w(n, sc) / 2;
    for (; n; n--, s++) {
        uint32_t gi = glyph(&FONT_S, (uint8_t)*s), w = FONT_S.bw[gi], gx, gy;
        const uint8_t *gd = FONT_S.data + FONT_S.off[gi];
        for (gy = 0; gy < FONT_S.h; gy++)
            for (gx = 0; gx < w; gx++) {
                uint32_t i = gy * w + gx;
                if ((gd[i >> 3] >> (7u - (i & 7u))) & 1u)
                    cv_rect(x + ((int32_t)gx - FONT_S.pad) * (int32_t)sc, y + (int32_t)(gy * sc), (int32_t)sc, (int32_t)sc, c);
            }
        x += FONT_S.adv[gi] * (int32_t)sc;
    }
}
/* the whole screen from paint(), in two bands */
static void big_paint(void (*paint)(void))
{
    int32_t oy = cv_oy;
    uint32_t b;
    for (b = 0; b < 2u; b++) {
        cv_begin(240, 120, C_BLACK);
        cv_oy = -(int32_t)(b * 120u);
        paint();
        cv_blit(0, b * 120u);
    }
    cv_oy = oy;
}

/* ---- the overlay */
static uint16_t ov_col(uint32_t k)
{
    k &= ~(OV_UNDO | OV_REDO);
    return k < 4u ? TE_COL[k] : k == OV_RED ? TE_RED : C_WHITE;
}
/* the overlay's lines: n letters of m cut at the spaces a and b (0: no cut; a < b), each line within the margins at sc */
#define OV_W 200                                        /* (the overlay's lines: 20 px clear of each edge) */
static int ov_fits(const char *m, uint32_t n, uint32_t a, uint32_t b, uint32_t sc)
{
    (void)m;
    return big_w(a ? a : n, sc) <= OV_W && (!a || big_w((b ? b : n) - a - 1u, sc) <= OV_W) &&
           (!b || big_w(n - b - 1u, sc) <= OV_W);
}
/* ONE LAYOUT: the outcome in the same band on every overlay (centred on y 79, between the top
 * margin and the way back), all its lines one size: 3x where it fits on one or two lines, else 2x on up to three, 1x only for
 * what fits nowhere else; the way back at 2x on two lines in light grey, always at the same place (y 164 and 200) */
static void ov_paint(void)
{
    static const char *const WAY[3] = {"HOLD SAVE +", "OCT- TO UNDO", "OCT+ TO REDO"};
    const char *m = ui.msg;
    uint32_t n = 0, i, j, a = 0, b = 0, sc, nl = 0, k = ui.ov_k, cut = ui.ov_on & 0x3Fu;
    int32_t y;
    uint16_t c = ov_col(k);
    while (m[n] && m[n] != '.')                         /* (the bar's ". UNDO: SAVE -": the grey lines say it) */
        n++;
    if (cut && cut < n && m[cut] != ' ' && m[cut - 1u] == ' ')
        cut--;                                          /* (a ended in its space: LOCK OFF: ) */
    for (sc = 3u; sc; sc--) {                           /* one line; two (where work_say split it first); three at 2x; of
                                                         * the splits that fit, the most even */
        uint32_t best = 99u;
        if (ov_fits(m, n, 0, 0, sc)) {
            nl = 1;
            break;
        }
        if (cut && cut < n && m[cut] == ' ' && ov_fits(m, n, cut, 0, sc)) {
            nl = 2, a = cut;
            break;
        }
        for (i = 1; i < n; i++)
            if (m[i] == ' ' && ov_fits(m, n, i, 0, sc) && (i > n - i ? i : n - i) < best)
                best = i > n - i ? i : n - i, nl = 2, a = i;
        for (i = 1; i < n && nl != 2u && sc == 2u; i++)
            for (j = i + 2u; j < n; j++)
                if (m[i] == ' ' && m[j] == ' ' && ov_fits(m, n, i, j, sc)) {
                    uint32_t w = i > j - i ? i : j - i;
                    w = w > n - j ? w : n - j;
                    if (w < best)
                        best = w, nl = 3, a = i, b = j;
                }
        if (nl)
            break;
    }
    if (!nl)                                            /* (nothing fits: 1x, cut where the width ends) */
        sc = 1u, nl = n > 28u ? 2u : 1u, a = n > 28u ? 28u : 0u;
    y = 79 - (18 * (int32_t)sc * (int32_t)nl - 2 * (int32_t)sc) / 2;
    for (i = 0, j = 0; i < nl; i++, y += 18 * (int32_t)sc) {
        uint32_t e = i == 0u ? (a ? a : n) : i == 1u ? (b ? b : n) : n;
        big_text(y, sc, m + j, e - j, c);
        j = e + (m[e] == ' ');
    }
    if (k & (OV_UNDO | OV_REDO)) {
        big_text(164, 2u, WAY[0], 12u, TE_G4);
        big_text(200, 2u, WAY[(k & OV_REDO) ? 2u : 1u], 12u, TE_G4);
    }
}
/* ---- the choosers' list */
#define LST_MS 1500u
static uint16_t lst_t;                                  /* the last click (ms | 1, low 16 bits); 0: no list */
static uint8_t lst_k;                                   /* bits 0-2 the list (LK_*), 3-5 the knob last turned (EN_*), 6 to be
                                                         * drawn, 7 on the screen */
static int lst_on(void) { return lst_t != 0; }
static void lst_show(uint32_t kind)                     /* a chooser clicked (its knob, just turned: big_touch) */
{
    lst_t = (uint16_t)(fm1_ms | 1u);
    lst_k = (uint8_t)((lst_k & 0xB8u) | 0x40u | kind);
}
/* (panel.c, ui_input.c) a touch: a knob (role) or a button, key or pad (role NE): the overlay goes, and the list unless it is
 * its own knob (the next frame draws the screen under them); the touch does its job */
static void big_touch(uint32_t role)
{
    ui.ov_t = 0;
    if (role >= NE || role != ((lst_k >> 3) & 7u))
        lst_t = 0;
    lst_k = (uint8_t)((lst_k & 0xC7u) | (role & 7u) << 3);
}
/* a list: its length, the chosen one, round or not, its colour; what the SELECT knob turns */
typedef struct {
    uint32_t kind, n, cur, ring, sk, id;
    const page_t *pg;
    const param_desc_t *d;
    uint16_t col;
} lst_s;
static void lst_open(lst_s *L, uint32_t kind)
{
    int16_t *vp;
    L->kind = kind, L->ring = 1, L->col = TE_COL[song.sel & 3u], L->d = 0, L->sk = SK_NONE, L->pg = 0;
    if (kind == LK_PRESET) {
        L->cur = preset_pos(&L->n);
    } else if (kind == LK_BRW) {                        /* (ui_kit.c: the drum screen's sound, HOME's kits) */
        L->n = brw.in ? brw.n : brw.n + 1u, L->cur = brw.pos, L->col = TE_DRUM;
    } else if (kind == LK_USER) {
        L->n = UP_SLOTS, L->cur = ui.uslot, L->ring = 0;
    } else if (kind == LK_GLO) {                        /* (the knob turned: its named setting) */
        L->d = page_desc(cur_page(), ((lst_k >> 3) & 7u) - EN_K1, &vp);
        L->n = L->d ? (uint32_t)(L->d->max - L->d->min + 1) : 0u, L->cur = L->d ? (uint32_t)(*vp - L->d->min) : 0u;
        L->ring = 0, L->col = cur_page()->scope == SC_GLOBAL ? C_WHITE : TE_COL[song.sel & 3u];   /* (KEY's PROG: the voice's) */
    } else if ((L->sk = sel_target(&L->pg, &L->id)) == SK_PAD) {
        L->n = STL_NE, L->cur = stl_sel(), L->col = ste_col(L->cur);
    } else if (L->sk == SK_SOUND) {                     /* (the 16 in SELECT's order, drums.c DG_SEL) */
        L->n = DRUM_LANES, L->cur = white_of_lane_o(drum_lane, DG_SEL), L->col = TE_DRUM;
    } else if (L->sk == SK_PAGE && L->id == V_TYPE) {
        L->n = NVTYPE, L->cur = vtype_of(TSEL), L->ring = 0;
    } else if (L->sk == SK_PAGE) {
        L->d = L->pg->scope == SC_GLOBAL ? &GP[L->id] : track_desc(TSEL, L->id);
        L->n = (uint32_t)(L->d->max - L->d->min + 1);
        L->cur = (uint32_t)((L->pg->scope == SC_GLOBAL ? song.g[L->id] : TSEL->p[L->id]) - L->d->min);
        L->ring = 0;
    } else {
        L->n = 0;
    }
    if (L->cur >= L->n)
        L->cur = 0;
}
/* item i's name into b (24); 0: SELECT passes it by (a Type this voice cannot play, a slot type taken or old) */
static int lst_name(const lst_s *L, uint32_t i, char *b)
{
    const char *u;
    uint32_t k, e;
    b[0] = 0;
    switch (L->kind) {
    case LK_PRESET:
        if ((e = preset_at(i, &k)) == NENGINES)
            up_name(k, b);
        else
            str_cpy(b, ENGINES[e]->presets[k].name, 24);
        return 1;
    case LK_BRW:
        if ((e = brw_entry(i)) == BRW_ORIGIN && !brw.in) {
            str_cpy(b, brw.kind == 1u ? "AS IT WAS" : "CUSTOM", 24);
            return 1;
        }
        e = e == BRW_ORIGIN ? brw.start : e;
        if (brw.kind == 1u)
            snd_name_at(brw.lane & 15u, e, b, 24);
        else
            kit_name_of(kit_src(e), b, 24);
        return 1;
    case LK_USER:
        up_slot_label(b, i);
        str_cpy(b + str_len(b), " ", 2);
        if (up_used(i))
            up_name(i, b + str_len(b));
        else
            str_cpy(b + str_len(b), "EMPTY", 6);
        return 1;
    default:
        break;
    }
    if (L->sk == SK_PAD) {
        str_cpy(b, ste_short(i), 24);
    } else if (L->sk == SK_SOUND) {
        str_cpy(b, KIND_NAME[lane_of_white_o(i, DG_SEL)], 24);
    } else if (!L->d) {                                 /* (a Type) */
        str_cpy(b, VTYPES[i].big, 24);                  /* (review of 1.0.15: the long names) */
        return vtype_fits(TSEL, i) || i == L->cur;
    } else if (L->d->names == N_PROG) {
        str_cpy(b, N_PROG[i % NHPROG], 24);             /* (29 Nov 2026: the progression's whole name) */
    } else {
        param_format(L->d, L->d->min + (int32_t)i, b, &u);
        if (L->pg && L->pg->graph == GR_XSLOT)          /* (sel_xtype: OFF and the last always, the rest where they may go) */
            return xs_type_ok(TSEL->p, pg_slot(L->pg), (int32_t)i) || !i || i + 1u == L->n || i == L->cur;
    }
    return 1;
}
/* (29 Nov 2026, Ben: "it would still be useful on the big text scroller lists if categories for the voices and presets came up,
 * like PLAITS ENGINE"; picker "Yes, heading at the top") item i's group into b (24), for the heading over the chosen one: a
 * sound's or Type's engine (MY SOUNDS: the user's), a drum sound's kind, FACTORY or MY KITS, an FX slot type's family, a
 * progression's group; 0: a list with no groups */
static int lst_cat(const lst_s *L, uint32_t i, char *b)
{
    static const uint8_t XF[XT_N] = {0, 1, 1, 1, 2, 2, 3, 3, 3, 3, 3, 3, 4, 4};   /* (core.h XT_*) */
    static const char *const XN[5] = {"", "MOD", "SPACE", "DRIVE", "TONE"};
    uint32_t e, k, x, y;
    b[0] = 0;
    if (L->kind == LK_PRESET) {
        e = preset_at(i, &k);
        str_cpy(b, e == NENGINES ? "MY SOUNDS" : N_ENGNAME[e % NENGINES], 24);
    } else if (L->kind == LK_BRW) {
        if ((e = brw_entry(i)) == BRW_ORIGIN)
            return 0;
        if (brw.kind == 1u)
            snd_group(brw.lane & 15u, e, b, 24, &x, &y);
        else
            str_cpy(b, e < KIT_BUILTIN ? "FACTORY" : "MY KITS", 24);
    } else if (L->sk == SK_PAGE && !L->d) {             /* (a Type) */
        str_cpy(b, N_ENGNAME[VTYPES[i % NVTYPE].eng % NENGINES], 24);
    } else if (L->d && L->d->names == N_PROG) {
        str_cpy(b, HG_NAME[HPROG[i % NHPROG].grp % HG_N], 24);
    } else if (L->pg && L->pg->graph == GR_XSLOT && i < XT_N) {
        str_cpy(b, XN[XF[i]], 24);
    }
    return b[0] != 0;
}
/* the list's foot: the place, 12 / 41 (the drum sounds and kits: in their group, SNARE 9 / 41) */
static void lst_foot(const lst_s *L, uint32_t at, uint32_t nv, char *b)
{
    if (L->kind == LK_BRW && brw_place(b))
        return;
    fmt_int(b, (int32_t)at + 1);
    str_cpy(b + str_len(b), " / ", 4);
    fmt_int(b + str_len(b), (int32_t)nv);
}
/* the list kind's names around the chosen one: it at scale up to top, centred on cy, between two rules; rows names above and
 * below in grey; with the count at the bottom of the screen (rows 2: the full screen) */
static void lst_draw(uint32_t kind, int32_t cy, uint32_t rows, uint32_t top)
{
    lst_s L;
    char b[24];
    uint32_t i, j, r, m = 0, at = 0, nv = 0, sc;
    int32_t h, d;
    lst_open(&L, kind);
    if (!L.n)
        return;
    for (i = 0; i < L.n; i++)                           /* the longest name; the chosen one's place among those it stops at */
        if (lst_name(&L, i, b)) {
            m = str_len(b) > m ? str_len(b) : m;
            at += i < L.cur, nv++;
        }
    sc = big_fit(m, top);
    sc = sc < 2u && top > 1u ? 2u : sc;
    h = 8 * (int32_t)sc;
    lst_name(&L, L.cur, b);
    i = big_fit(str_len(b), sc);                        /* (a name too long for the list's size: one size smaller) */
    big_text(cy - 8 * (int32_t)i, i, b, 24u, L.col);
    cv_rect(16, cy - h - 7, 208, 1, te_dim_of(L.col));
    cv_rect(16, cy + h + 5, 208, 1, te_dim_of(L.col));
    for (d = -1; d <= 1; d += 2)                        /* above, then below: the next ones SELECT or PRESETS would reach */
        for (r = 1, j = L.cur; r <= rows; r++) {
            uint32_t k = 0;
            do {
                if (!L.ring && (d < 0 ? j == 0u : j + 1u >= L.n)) {
                    k = L.n;
                    break;
                }
                j = (j + L.n + (uint32_t)d) % L.n;
            } while (!lst_name(&L, j, b) && ++k < L.n);
            if (k >= L.n || j == L.cur)
                break;
            big_text(d < 0 ? cy - h - 12 - 24 * (int32_t)r : cy + h + 12 + 24 * ((int32_t)r - 1), 1u, b, 24u,
                     r == 1u ? TE_G4 : TE_G3);
        }
    if (rows < 2u)
        return;
    if (lst_cat(&L, L.cur, b)) {                        /* the chosen one's group, at the top: it changes as the list crosses;
                                                         * (review of 1.0.15) a 1 px rule and 4 px under it, so the heading
                                                         * never reads as one of the names below */
        big_text(0, 1u, b, 24u, L.col);
        cv_rect(4, 16, 232, 1, L.col);
    }
    lst_foot(&L, at, nv, b);
    big_text(214, 1u, b, 28u, TE_G3);
}
/* (the screen's cues, 5 Dec 2026, mock 07) the list in the screen's grid: the header band names the list and the chosen one's place
 * (12: the "9 / 41" foot gone), the stage its three lines (the one before, the chosen one large on a bar of its colour, the one
 * after), the knob zone the chosen one's group large; the track strip stays */
static void lst_next(const lst_s *L, int32_t d, char *b)   /* the next name SELECT or PRESETS would reach in direction d */
{
    uint32_t j = L->cur, k = 0;
    b[0] = 0;
    do {
        if (!L->ring && (d < 0 ? j == 0u : j + 1u >= L->n))
            return;
        j = (j + L->n + (uint32_t)d) % L->n;
    } while (!lst_name(L, j, b) && ++k < L->n);
    if (k >= L->n || j == L->cur)
        b[0] = 0;
}
static void lst_stage3(lst_s *L)
{
    char a[24], b[24], c[24];
    lst_next(L, -1, a);
    lst_name(L, L->cur, b);
    lst_next(L, 1, c);
    cue_list3(a, b, c, L->col, C_WHITE);
}
static void lst_stage(uint32_t kind)                    /* (SAVE > PRESETS: the page's stage) */
{
    lst_s L;
    lst_open(&L, kind);
    if (L.n)
        lst_stage3(&L);
}
static const char *lst_word(const lst_s *L)
{
    if (L->kind == LK_PRESET)
        return "PRESET";
    if (L->kind == LK_BRW)
        return brw.kind == 1u ? "SOUND" : "KIT";
    if (L->kind == LK_USER)
        return "USER";
    if (L->kind == LK_GLO)
        return L->d ? L->d->label : "";
    if (L->sk == SK_PAD)
        return "PAD";
    if (L->sk == SK_SOUND)
        return "SOUND";
    if (!L->d)
        return "TYPE";
    return L->d->label;
}
static void lst_paint(void)
{
    static uint32_t head, strip, bar;
    lst_s L;
    char b[24];
    uint32_t i, at = 0;
    lst_open(&L, lst_k & 7u);
    for (i = 0; i < L.n && i < L.cur; i++)
        at += (uint32_t)lst_name(&L, i, b);
    fmt_int(b, (int32_t)at + 1);
    head = 0;                                           /* (the band: always, the list is drawn only when it changed) */
    cue_band(lst_word(&L), L.col, 0, 0, 0, b, &head);
    ui.force = 1;
    cue_strip(L.col, &strip);
    cv_begin(240, CUE_STAGE_H, C_BLACK);
    if (L.n)
        lst_stage3(&L);
    cv_blit(0, CUE_STAGE_Y);
    cv_begin(240, CUE_KNOB_H, C_BLACK);
    if (L.n && lst_cat(&L, L.cur, b))
        cue_text_c(4, b, cue_fill(L.col) == G_4 ? G_4 : L.col, 1);
    cv_blit(0, CUE_KNOB_Y);
    op_trackbar(&bar);
    ui.force = 0;
}
/* the overlay in the stage (the screen's cues: header and knobs stay): its words in the 4x face where they fit on one line,
 * else the 2x on up to two lines, else the tall face; the way back under them in the tall face, light grey */
static uint32_t ov_stage_sig(void)
{
    return ui.ov_t ? studio_hash(ui.ov_k * 7u + (ui.ov_on & 0x3Fu) + 1u, ui.msg) : 0u;
}
static void ov_stage(void)
{
    const char *m = ui.msg;
    uint32_t n = 0, k = ui.ov_k, i, cut = 0, sc;
    uint16_t c = ov_col(k);
    char a[30], b[30];
    while (m[n] && m[n] != '.' && n < 29u)
        n++;
    str_cpy(a, m, n + 1u);
    b[0] = 0;
    cv_rect(0, 0, 240, CUE_STAGE_H, C_BLACK);
    if (n * 32u <= 236u) {
        cv_text(120 - (int32_t)n * 16, 0, &FONT_XL, a, c);
    } else {
        sc = n * 16u <= 236u ? 1u : 0u;
        if (!sc) {                                      /* two lines at 2x: the most even cut at a space */
            uint32_t best = 99u;
            for (i = 1; i < n; i++)
                if (m[i] == ' ' && i * 16u <= 236u && (n - i - 1u) * 16u <= 236u && (i > n - i ? i : n - i) < best)
                    best = i > n - i ? i : n - i, cut = i;
        }
        if (sc) {
            cv_text(120 - (int32_t)n * 8, 16, &FONT_L, a, c);
        } else if (cut) {
            str_cpy(b, m + cut + 1u, n - cut);
            a[cut] = 0;
            cv_text(120 - (int32_t)cut * 8, 0, &FONT_L, a, c);
            cv_text(120 - (int32_t)str_len(b) * 8, 32, &FONT_L, b, c);
        } else {
            cv_text_tall(120 - (int32_t)n * 4, 16, a, c);
        }
    }
    if (k & (OV_UNDO | OV_REDO))
        cue_text_c(66, k & OV_REDO ? "SAVE + OCT+ REDO" : "SAVE + OCT- UNDO", TE_G4, 0);
}

static void preset_turn(int32_t s)                      /* a synth voice's sound s on in the PRESETS list, round; the list */
{
    uint32_t total, cur = preset_pos(&total);
    if (!total || is_drum(TSEL))
        return;
    preset_go((uint32_t)(((int32_t)cur + s % (int32_t)total + (int32_t)total) % (int32_t)total));
    lst_show(LK_PRESET);
}
/* GLO's knob k a named setting of three or more (not the MIDI channels' numbers): turned, its list */
static int lst_glo(uint32_t k)
{
    int16_t *vp;
    const param_desc_t *d = page_desc(cur_page(), k, &vp);
    return d && d->fmt == F_ENUM && d->max - d->min >= 2 &&
           ((cur_page()->fam == FAM_GLO && d->names != N_MCH) || d->names == N_PROG || d->names == N_BSIDE);   /* (KEY's PROG) */
}

/* each frame (ui_draw), first: 1 the big screen is up (drawn now if it changed). Never over the screensaver or a hold's ring.
 * ov_on: bit 7 the overlay is on the screen, bit 6 a new one to draw (work_say) */
static uint8_t ov_full;                                 /* (the overlay drawn full screen: a screen with no stage under it) */
static int big_draw(void)
{
    if (lst_t && ((uint16_t)(fm1_ms - (lst_t & ~1u)) >= LST_MS || vis_shown() || ui.hold_kind || ui.menu))
        lst_t = 0;
    if (lst_t) {                                        /* (the list wins: what it loads, it shows) */
        ui.ov_t = 0;
        if (ui.force || (lst_k & 0xC0u) != 0x80u)
            lst_paint();
        lst_k = (uint8_t)((lst_k & 0x3Fu) | 0x80u);
        return 1;
    }
    if (lst_k & 0x80u) {                                /* gone: the screen under it, whole */
        lst_k &= 0x3Fu;
        ui.ov_on |= 0x80u;
    }
    if (ui.ov_t && ((uint16_t)(fm1_ms - (ui.ov_t & ~1u)) >= OV_MS || vis_shown() || ui.hold_kind || ui.menu || lst_on()))
        ui.ov_t = 0;
    if (!ui.ov_t) {
        if (ui.ov_on & 0x80u) {                      /* gone: the screen under it, whole */
            if (ov_full)
                lcd_fill(0, 0, 240, 240, C_BLACK);
            ov_full = 0;
            ui.ov_on = 0;
            ui.force = 1;
        }
        return 0;
    }
    if (stg_frame + 2u >= ui.frame) {                   /* (the screen's cues) a screen with a stage: the overlay is in it,
                                                         * header and knobs stay (ui_cue.c stage_open) */
        ui.ov_on = (uint8_t)((ui.ov_on & 0x3Fu) | 0x80u);
        if (ov_full)
            ov_full = 0, lcd_fill(0, 0, 240, 240, C_BLACK), ui.force = 1;
        return 0;
    }
    ov_full = 1;
    if (ui.force || (ui.ov_on & 0xC0u) != 0x80u)
        big_paint(ov_paint);
    ui.ov_on = (uint8_t)((ui.ov_on & 0x3Fu) | 0x80u);
    return 1;
}
