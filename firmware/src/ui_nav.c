/* SPDX-License-Identifier: GPL-3.0-only */
/* HOW TO MOVE AROUND (PHEBUS wave 9). Ben, 23 Nov 2026, 08:25 and 08:42: "Press a labelled button and obviously associated
 * features pop up on screen with knobs 1-4 controlling parameters"; "Hit the edit key, which brings Osc and Filter categories.
 * And if the Osc category has 4 pages, you cycle through those using the Sel ... if you press edit again it moves to the
 * next category of Filter"; picker "PAGE button: SEL". Included by ui_input.c. Two actions, any button can be bound to either:
 *
 *   nav_button(b)  the labelled button b: its group's first CATEGORY; on that group already, its next category (round). It
 *                  never walks pages. The same on every screen and with a step held (the Rytm's page keys)
 *   nav_page()     SEL (PAGE): the next page inside the category shown (round); a category of one page: nothing
 *
 * A category lives where its voice's pages live: a synth voice's on its sound pages (the keys play notes) or, on its GRID,
 * as the GRID's view (the keys stay steps); the drum voice's on the drum screen; the shared ones (GLO, SAVE, ARP's KEY) on
 * their pages. The tab row (nav_tabs) names the group's categories, the one shown filled, and "2/4" the page in it */
static const uint8_t NAV_SYN[NB][6] = {
    [B_EDIT] = {CT_OSC, CT_FILT},
    [B_ENV] = {CT_AMP, CT_FENV},
    [B_LFO] = {CT_LFO1, CT_LFO2, CT_MATRIX},
    [B_FX] = {CT_INS, CT_SENDS, CT_SLICER, CT_MIX, CT_STUT},   /* (Ben: "Voice FX, then mix FX"; wave 14, 15:55: the
                                                         * stutter sequence "on FX", after MIX; PERFORM stays hold FX) */
    [B_SEQ] = {CT_TRIG, CT_PATT, CT_PATTS},             /* (wave 10, Ben: "in charge of patterns") */
    [B_ARP] = {CT_ARP, CT_KEY},                         /* (Ben: key, scale and chord "Under ARP") */
    [B_GLO] = {CT_GLOBAL, CT_SYSTEM, CT_MIDI, CT_DEVICE},
    [B_SAVE] = {CT_PROJ, CT_PRESETS, CT_USER, CT_KITS, CT_SPATT, CT_TOOLS},   /* (wave 12: KITS, the drums' user kits; the
                                                         * bank: PROJECT first, "save my sketch" is what Ben reached for) */
    [B_HOME] = {CT_HOME, CT_SAVER},
};
static const uint8_t NAV_DRUM[NB][6] = {               /* the drum voice, parallel (the Rytm's SRC FLTR AMP LFO, its FX track) */
    [B_EDIT] = {CT_SRC, CT_FLTR, CT_DFILT},             /* (Ben 21:40: "FILTER should live under Edit": the kit's, after the
                                                         * sound's own, past a divider) */
    [B_ENV] = {CT_DAMP},
    [B_LFO] = {CT_DLFO},
    [B_FX] = {CT_DINS, CT_DSENDS, CT_DSLICER, CT_MIX, CT_STUT},   /* (Ben 21:41: "mirror the synths": a synth voice's INS,
                                                         * SENDS, SLICER order; SENDS the selected sound's, INS and SLICER the
                                                         * kit's; no FILTER: EDIT's) */
    [B_SEQ] = {CT_TRIG, CT_PATT, CT_PATTS},             /* (wave 10, Ben: "in charge of patterns") */
    [B_ARP] = {CT_CHROM},
    [B_GLO] = {CT_GLOBAL, CT_SYSTEM, CT_MIDI, CT_DEVICE},
    [B_SAVE] = {CT_PROJ, CT_KITS, CT_SPATT, CT_TOOLS},  /* (wave 12: KITS; the bank: PROJECT first. Review 26 Nov, Ben's
                                                         * pickers "Skip USER on drums": user presets are the synth voices', the
                                                         * drums' walk leaves USER out; "One home each": on the drums SAVE >
                                                         * PRESETS points to KITS, whole kits load from one place under SAVE,
                                                         * besides HOME's PRESETS knob) */
    [B_HOME] = {CT_HOME, CT_SAVER},
};
/* (review V1, Ben 26 Nov 2026: "One fixed label each") the tab row's label of each category: one short word, the same on
 * every screen, never cut (the page's own title in the header says it in full) */
static const char *const CT_NAME[CT_N] = {
    [CT_OSC] = "OSC", [CT_FILT] = "FILT", [CT_AMP] = "AMP", [CT_FENV] = "FILT", [CT_LFO1] = "LFO 1", [CT_LFO2] = "LFO 2",
    [CT_MATRIX] = "MTRX", [CT_INS] = "INS", [CT_SENDS] = "SEND", [CT_SLICER] = "SLIC", [CT_MIX] = "MIX",
    [CT_DFILT] = "KFLT", [CT_DINS] = "INS", [CT_DSENDS] = "SEND", [CT_DSLICER] = "SLIC", [CT_ARP] = "ARP",
    [CT_KEY] = "KEY", [CT_GLOBAL] = "GLOB", [CT_SYSTEM] = "SYS", [CT_MIDI] = "MIDI", [CT_PRESETS] = "PRST",
    [CT_USER] = "USER", [CT_TOOLS] = "TOOL", [CT_HOME] = "HOME", [CT_TRIG] = "TRIG", [CT_PATT] = "PATT", [CT_PATTS] = "A-D", [CT_SRC] = "SRC",
    [CT_FLTR] = "FLTR", [CT_DAMP] = "AMP", [CT_DLFO] = "LFO", [CT_CHROM] = "CHRM", [CT_DEVICE] = "DEV",
    [CT_SAVER] = "SAVR", [CT_SPATT] = "PATT", [CT_KITS] = "KITS", [CT_STUT] = "STUT", [CT_PROJ] = "PROJ",
};
/* (review of 1.0.15, Ben 4 Dec 2026: "Spell out where it fits", keeping the Rytm's SRC, FLTR, AMP) each tab's whole word, used
 * where the row has the room beside the page count and the -/+ legend with its words; where not, the tab with the most to
 * lose goes back to its short word first (nav_tabs). 0: the short word is the word */
static const char *const CT_LONG[CT_N] = {
    [CT_FILT] = "FILTER", [CT_FENV] = "FILTER", [CT_MATRIX] = "MATRIX", [CT_INS] = "INSERT", [CT_SENDS] = "SENDS",
    [CT_SLICER] = "SLICER", [CT_DFILT] = "KIT FLT", [CT_DINS] = "INSERT", [CT_DSENDS] = "SENDS", [CT_DSLICER] = "SLICER",
    [CT_GLOBAL] = "GLOBAL", [CT_SYSTEM] = "SYSTEM", [CT_PRESETS] = "PRESETS", [CT_TOOLS] = "TOOLS", [CT_PATT] = "PATTERN",
    [CT_CHROM] = "CHROMATIC", [CT_DEVICE] = "DEVICE", [CT_SAVER] = "SAVER", [CT_SPATT] = "PATTERN", [CT_STUT] = "STUTTER",
    [CT_PROJ] = "PROJECT",
};
/* the drum screen's FX tab: where each category starts among its halves (ui_drum.c dbus_page: INSERT, SENDS,
 * SLICER, then the kit's FILTER, EDIT's). (Review 26 Nov, Ben's picker "One white MIX screen": the whole mix's MIX is the
 * one MIX screen every voice shows, the PAGES' DELAY, REV/CHO, MASTER, no longer halves of the drum screen) */
static uint32_t dfx_first(uint32_t c) { return c == CT_DINS ? 0u : c == CT_DSENDS ? 1u : c == CT_DSLICER ? 2u : 3u; }
static uint32_t dfx_cat(uint32_t h) { return h < 1u ? CT_DINS : h < 2u ? CT_DSENDS : h < 3u ? CT_DSLICER : CT_DFILT; }
static int nav_div(uint32_t c) { return c == CT_MIX || c == CT_DFILT; }   /* a divider before it: the voice | the mix; the
                                                         * sound | the kit (the drums' EDIT) */
static int nav_grid(void) { return on_drum_page() && !stl_shown(); }   /* the GRID or the drum screen shown */
static int nav_voice_cat(uint32_t c) { return c >= CT_OSC && c <= CT_MIX; }   /* a synth voice's (and the mix's) PAGES */
static int nav_mix_cat(uint32_t c) { return c == CT_MIX || c == CT_STUT; }    /* (wave 14) the whole mix's group: white */

static const uint8_t *nav_group(uint32_t b, uint32_t *n)
{
    const uint8_t *g = is_drum(TSEL) ? NAV_DRUM[b % NB] : NAV_SYN[b % NB];
    uint32_t m = 6u;
    for (*n = 0; *n < m && g[*n]; (*n)++)
        ;
    return g;
}
/* the PAGES of category c the selected voice has, in order; idx may be 0 (count only) */
static uint32_t nav_list(uint32_t c, uint8_t *idx)
{
    uint32_t i, n = 0;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].cat == c && page_shown(&PAGES[i])) {
            if (idx)
                idx[n] = (uint8_t)i;
            n++;
        }
    return n;
}
/* the category shown, *k its page shown, *n how many pages it has */
static uint32_t nav_cat(uint32_t *k, uint32_t *n)
{
    uint32_t c = CT_NONE, i;
    uint8_t idx[8];
    *k = 0;
    *n = 1;
    if (vis_shown()) {
        *k = vis_style % VIS_N;
        *n = VIS_N;
        return CT_SAVER;
    }
    if (cur_page()->scope == SC_TRK)
        return CT_HOME;
    if (on_drum_page()) {
        if (stl_shown())
            return CT_STUT;                             /* (wave 14: one page; its steps' pages are -/+'s) */
        if (!is_drum(TSEL)) {                           /* the synth GRID */
            if (!syn_tab) {
                if (syn_half[0] >= TH_AD)
                    return CT_PATTS;
                if (syn_half[0] >= TH_PATT) {
                    *k = syn_half[0] - TH_PATT;
                    *n = 2;
                    return CT_PATT;
                }
                *k = syn_half[0];
                *n = 2;
                return CT_TRIG;
            }
            c = PAGES[syn_pg % NPAGES].cat;
        } else {                                        /* the drum screen */
            if (drum_keys == DK_CHROM)
                return CT_CHROM;
            if (!drum_pg) {
                if (dpg_half() >= TH_AD)
                    return CT_PATTS;
                if (dpg_half() >= TH_PATT) {
                    *k = dpg_half() - TH_PATT;
                    *n = 2;
                    return CT_PATT;
                }
                *k = dpg_half();
                *n = 2;
                return CT_TRIG;
            }
            if (drum_pg < DPG_FX) {
                uint32_t f;
                *k = dpg_half();
                *n = dh_count(drum_model(), drum_pg - 1u, &f);
                return CT_SRC + drum_pg - 1u;
            }
            c = dfx_cat(dpg_half());
            *k = dpg_half() - dfx_first(c);
            *n = 1u;                                    /* (one page each: the kit INSERT's MIX is its KNOB 4) */
            return c;
        }
    } else {
        c = cur_page()->cat;
    }
    *n = nav_list(c, idx);
    for (i = 0; i < *n; i++)
        if (idx[i] == (on_drum_page() ? syn_pg : ui.page))
            *k = i;
    if (!*n)
        *n = 1;
    return c;
}

static void home_ret_go(void);                         /* (below) */
/* category c, its k-th page (round), where the voice's pages are */
static void nav_go(uint32_t c, uint32_t k)
{
    uint8_t idx[8];
    uint32_t n, drum = is_drum(TSEL), grid;
    ui.menu = 0;                                        /* (review U5: ABOUT goes with any move) */
    if (c != CT_STUT)
        stl_leave();                                    /* (wave 14: another category: the lane's screen goes, as any page) */
    grid = nav_grid();
    if (drum && (c == CT_PRESETS || c == CT_USER))      /* (review 26 Nov) the drums' PRESETS is KITS; no USER */
        c = CT_KITS, k = 0;
    if (c != CT_SAVER)
        vis_on = 0;
    if (drum && c != CT_CHROM && drum_keys == DK_CHROM)
        drum_keys = DK_PLAY;                            /* (another category: the keys are steps again) */
    switch (c) {
    case CT_TRIG:
    case CT_PATT:
    case CT_PATTS:
        if (!on_drum_page())
            studio_open(SC_DRUM);
        if (drum)
            dpg_go(0u, c == CT_PATTS ? TH_AD : c == CT_PATT ? TH_PATT + k % 2u : k % 2u);
        else
            syn_go(0u, c == CT_PATTS ? TH_AD : c == CT_PATT ? TH_PATT + k % 2u : k % 2u);
        ui.msg_t = 0;
        return;
    case CT_SRC:
    case CT_FLTR:
    case CT_DAMP:
    case CT_DLFO: {
        uint32_t f, m = dh_count(drum_model(), c - CT_SRC, &f);
        drum_screen_open();
        dpg_go(c - CT_SRC + 1u, m ? k % m : 0u);
        return;
    }
    case CT_CHROM:
        drum_screen_open();
        drum_keys = DK_CHROM;
        if (!drum_pg)
            dpg_go(drum_pg_last, drum_half[drum_pg_last % DPG_TABS]);
        if (!dpg_snd())                                 /* (29 Nov 2026) the keys play the selected sound: the knobs are its
                                                         * own (its SRC page), never the kit's (SLICER, the kit FX) */
            dpg_go(1u, drum_half[1]);
        ui.force = 1;
        return;
    case CT_SAVER: {
        uint32_t over = vis_on & VIS_OVER;              /* (SEL's walk over a page: it stays over it) */
        if (!over && home_ret) {                        /* (Ben, 26 Nov 2026) HOME's run: the picture over the page, the keys'
                                                         * mode and the layer kept open the run began on; they stay live under
                                                         * it ("I'd prefer if pads stayed live under the screensaver") */
            home_ret_go();
            if (ly_lock == LY_EDIT || ly_lock == LY_SAVE)
                ly_lock = LY_PLAY;                      /* (their keys erase and store: not out of sight) */
            over = VIS_OVER;
        } else if (!over) {
            go_home();
        }
        vis_style = (uint8_t)(k % VIS_N);
        vis_open();
        vis_on |= (uint8_t)over;
        return;
    }
    case CT_HOME:
        go_home();
        return;
    case CT_STUT:                                       /* (wave 14) the STUTTER lane, whichever voice is selected */
        stl_open();
        return;
    default:
        break;
    }
    if (drum && c >= CT_DFILT && c <= CT_DSLICER) {     /* the drum voice's FX group: its drum screen's FX tab (MIX: the one
                                                         * white MIX screen, the PAGES', as on every voice; review 26 Nov) */
        (void)k;                                        /* (one page each) */
        drum_screen_open();
        dpg_go(DPG_FX, dfx_first(c));
        return;
    }
    n = nav_list(c, idx);
    if (!n) {
        ui_message("NOT ON THIS VOICE");
        return;
    }
    if (grid && !drum && nav_voice_cat(c) && sg_held)   /* (wave 10, Ben 10:33: "the sequence stays on screen even when you go
                                                         * to the edit page") on the GRID only with a step held: that page's
                                                         * knobs under the steps, a lock view; nothing held: its real page */
        syn_view(idx[k % n]);
    else
        page_go(idx[k % n]);
}

/* (Ben, 26 Nov 2026, first install: "When I double click the home button to bring up the screensaver, it put my synth back
 * to playing notes, even when I was previously on the fx play mode. I'd rather it stay with whichever page you were just on")
 * HOME's run: its first press (a tap that leaves a page for HOME, or the press that lets a kept-open layer go) takes the
 * page, the keys' mode and the layer kept open (panel.c home_ret); the screensaver opened by HOME in the same run, nothing
 * else touched in between, is drawn over exactly that (VIS_OVER: the keys and the pads stay live under it, Ben 19:40) and
 * HOME leaves it there */
static void home_ret_take(void)
{
    home_ret = 1u | (stl_view ? 4u : 0u) | (uint32_t)(drum_keys & 3u) << 3 | (uint32_t)ui.page << 8 |
               (uint32_t)(ly_lock & 15u) << 16;
}
static void home_ret_go(void)
{
    uint32_t r = home_ret;
    home_ret = 0;
    vis_on = 0;
    ui.menu = 0;
    ui.page = (uint8_t)(r >> 8);
    song.seq_mode = cur_page()->fam == FAM_SEQ;
    stl_view = (uint8_t)((r >> 2) & 1u);
    drum_keys = (uint8_t)((r >> 3) & 3u);
    ly_lock = (uint8_t)((r >> 16) & 15u);               /* (the layer kept open again: layers_input shows it) */
    ui.force = 1;
}

/* (Ben's way 1) a labelled button: its group's first category; on it already, the next one, round */
static void nav_button(uint32_t b)
{
    uint32_t k, n, ng, c = nav_cat(&k, &n), i;
    const uint8_t *g = nav_group(b, &ng);
    if (!ng)
        return;
    if (b == B_HOME) {                                  /* (HOME's run: the screensaver goes back where the run began) */
        if (c == CT_SAVER && (vis_on & VIS_OVER)) {     /* (it is over that page already: it goes, the page stays) */
            vis_on = 0;
            ui.force = 1;
            return;
        }
        if (c != CT_HOME && !home_ret)
            home_ret_take();
    }
    if (b == B_FX && c == CT_HOME && home_fx) {        /* (29 Nov 2026, Ben: "Tap FX there: opens it") HOME's FX position: the
                                                         * FX step sequencer */
        nav_go(CT_STUT, 0);
        return;
    }
    if (is_drum(TSEL) && b == B_ARP && c == CT_CHROM) { /* (the drum voice's ARP: CHROMATIC; again: the keys are steps again) */
        drum_keys = DK_PLAY;
        ui.force = 1;
        return;
    }
    for (i = 0; i < ng && g[i] != c; i++)
        ;
    nav_go(i < ng ? g[(i + 1u) % ng] : g[0], 0);
}
/* (wave 11) button b pressed now would show another page (the lights: a page button with nothing to move to stays dark) */
static int nav_moves(uint32_t b)
{
    uint32_t k, n, ng, c = nav_cat(&k, &n), i;
    const uint8_t *g = nav_group(b, &ng);
    if (!ng)
        return 0;
    for (i = 0; i < ng && g[i] != c; i++)
        ;
    return (i < ng ? g[(i + 1u) % ng] : g[0]) != c || k != 0u;
}
static int nav_page_moves(void)
{
    uint32_t k, n, c = nav_cat(&k, &n);
    return c != CT_NONE && n >= 2u;
}
/* (Ben, 08:42) SEL, the PAGE button: the next page of the category shown, round; one page: nothing */
static void nav_page(void)
{
    uint32_t k, n, c = nav_cat(&k, &n);
    if (c == CT_NONE || n < 2u)
        return;
    nav_go(c, (k + 1u) % n);
}

/* the group the category shown belongs to (the button whose presses step through it); NB: none */
static uint32_t nav_btn_of(uint32_t c)
{
    uint32_t b, i, n;
    for (b = 0; b < NB; b++) {
        const uint8_t *g = nav_group(b, &n);
        for (i = 0; i < n; i++)
            if (g[i] == c)
                return b;
    }
    return NB;
}
static uint32_t nav_tabs_shown;                         /* (the host tests: the categories last drawn, CT_* a byte) */
static uint8_t nav_tabs_fit = 1;
static uint8_t nav_tabs_bare;                           /* (the host tests: the legend drew its boxes without its word) */
static const char *pm_shown_m, *pm_shown_p;             /* (the host tests: the -/+ legend last drawn on a page screen) */
static void pm_words(const char **m, const char **p);   /* (ui_input.c) */
/* the tab row (y 131, 23 px): the group's categories, the one shown filled in col (the whole mix's: white, after a divider:
 * Ben, "Voice FX, then mix FX"), "2/4": the page in the category (SEL's), and (wave 10) at the right end the -/+ legend: what
 * a tap of OCT- and OCT+ does here. banner: STEP REC's line instead of the categories. When the names do not fit beside the
 * legend, the gap narrows, then the names not shown are cut to their first letters (four, then three): the one shown stays
 * whole */
static void nav_tabs(uint16_t col, const char *banner, uint32_t *cache)
{
    uint32_t k, n, c = nav_cat(&k, &n), b = nav_btn_of(c), ng = 0, i, v = song.sel & 3u;
    uint32_t sig = c * 7u + k * 131u + n * 977u + col * 31u + v * 7919u;
    const uint8_t *g = b < NB ? nav_group(b, &ng) : 0;
    const char *pm, *pp;
    char nm[6][10];
    int32_t x = 4, gap = 6, xr = 236;
    pm_words(&pm, &pp);
    pm_shown_m = pm, pm_shown_p = pp;
    sig = studio_hash(studio_hash(studio_hash(sig, banner ? banner : ""), pm ? pm : "-"), pp ? pp : "+");
    sig = studio_hash(sig * 3u + (ly_lock != LY_PLAY), nav_map_hint ? nav_map_hint : "");
    if (!ui.force && sig == *cache)
        return;
    *cache = sig;
    nav_tabs_shown = 0;
    cv_begin(240, 23, C_BLACK);
    cv_rect(0, 0, 240, 1, TE_G1);
    if (banner && nav_map_hint) {                       /* (wave 11) MAP: outlined in the voice's colour (a LOCK banner is
                                                         * filled), then what SEL flips to, grey; LOCK while kept open */
        int32_t x = 2 + text_w(&FONT_S, banner) + 6;
        xr = pm_draw(236, 5, pm, pp) - 6;
        op_box(2, 4, x - 2, 17, col);
        cv_text(5, 5, &FONT_S, banner, col);
        if (nav_map_hint[0]) {                          /* (the drums: one LFO, nothing for SEL to flip to) */
            x = cv_text(x + 6, 5, &FONT_S, "SEL", TE_G4);
            x = cv_text(x + 4, 5, &FONT_S, nav_map_hint, TE_G3);
        }
        if (ly_lock != LY_PLAY && x + 8 + text_w(&FONT_S, "LOCK") <= xr) {
            cv_rect(xr - text_w(&FONT_S, "LOCK") - 4, 4, text_w(&FONT_S, "LOCK") + 4, 17, C_WHITE);
            cv_text(xr - text_w(&FONT_S, "LOCK") - 2, 5, &FONT_S, "LOCK", C_BLACK);
        }
        cv_blit(0, 131);
        return;
    }
    if (banner) {
        pm_draw(236, 5, pm, pp);
        cv_rect(2, 4, text_w(&FONT_S, banner) + 4, 17, col);
        cv_text(4, 5, &FONT_S, banner, C_BLACK);
        cv_blit(0, 131);
        return;
    }
    if (ng > 6u)
        ng = 6u;
    {   /* (review V1) the labels fixed, a fixed 6 px gap (a divider: 6 px, 2 px of line, 6 px); when the row does not fit
         * beside the page count and the -/+ legend, the legend drops its word first (its boxed minus and plus stay), then
         * the page count goes */
        int32_t tw = 0, pw = 0;
        uint32_t bare, nopg = 0;
        char p[6];
        if (n > 1u) {
            fmt_int(p, (int32_t)k + 1);
            str_cpy(p + str_len(p), "/", 2);
            fmt_int(p + str_len(p), (int32_t)n);
            pw = (int32_t)text_w(&FONT_S, p) + 6;
        }
        {   /* the whole words where they fit with everything else shown; else the short ones, the longest first */
            int32_t room = ((pm || pp) ? 236 - pm_width(pm, pp) - 6 : 236) - pw - 4, gain;
            uint32_t lng = 0, worst;
            for (i = 0; i < ng; i++)
                lng |= (uint32_t)(CT_LONG[g[i]] != 0) << i;
            for (;;) {
                tw = 0;
                for (i = 0; i < ng; i++) {
                    str_cpy(nm[i], (lng >> i) & 1u ? CT_LONG[g[i]] : CT_NAME[g[i]] ? CT_NAME[g[i]] : "", sizeof nm[i]);
                    tw += cv_text_tight(0, 0, nm[i], 0, 0) + (i ? gap : 0) + (nav_div(g[i]) && i ? 8 : 0);
                }
                if (tw <= room || !lng)
                    break;
                for (i = 0, worst = 0, gain = -1; i < ng; i++)
                    if ((lng >> i) & 1u) {
                        int32_t d = text_w(&FONT_S, CT_LONG[g[i]]) - text_w(&FONT_S, CT_NAME[g[i]]);
                        if (d > gain)
                            gain = d, worst = i;
                    }
                lng &= ~(1u << worst);
            }
        }
        for (bare = 0; bare < 4u; bare++) {             /* 0 all; 1 the legend's word gone; 2 the page count too; 3 (SAVE's
                                                         * six) the legend too */
            nopg = bare >= 2u && pw;
            xr = (pm || pp) && bare < 3u ? 236 - pm_width(pm && bare ? "" : pm, pp && bare ? "" : pp) - 6 : 236;
            xr -= nopg ? 0 : pw;
            if (4 + tw <= xr)
                break;
        }
        if (bare > 3u)
            bare = 3u;
        if ((pm || pp) && bare < 3u)
            pm_draw(236, 5, pm && bare ? "" : pm, pp && bare ? "" : pp);
        nav_tabs_bare = (uint8_t)(bare != 0u);
        if (n > 1u && !nopg)
            cv_text(xr + 6, 5, &FONT_S, p, nav_mix_cat(c) ? C_WHITE : col == TE_G4 ? TE_G4 : col);
    }
    for (i = 0; i < ng; i++) {
        int32_t w = cv_text_tight(0, 0, nm[i], 0, 0);   /* (V1: LFO 1 set tight, its space 3 px, the gap 6) */
        int mix = nav_mix_cat(g[i]);
        uint16_t cc = mix ? C_WHITE : col;
        if (i < 4u)
            nav_tabs_shown |= (uint32_t)g[i] << (8u * i);
        if (nav_div(g[i]) && i) {                       /* the boundary: this voice | the whole mix (the sound | the kit) */
            cv_rect(x, 3, 2, 19, TE_G4);
            x += 8;
        }
        if (g[i] == c) {
            cv_rect(x - 2, 4, w + 4, 17, cc);
            cv_text_tight(x, 5, nm[i], C_BLACK, 1);
        } else {
            cv_text_tight(x, 5, nm[i], mix ? TE_G4 : col == TE_G4 ? TE_G3 : TE_TXT[v], 1);
        }
        x += w + gap;
    }
    nav_tabs_fit = (uint8_t)(x - gap <= xr + 2);
    cv_blit(0, 131);
}
