/* SPDX-License-Identifier: GPL-3.0-only */
/* The STUTTER lane, FX's last category STUT, after MIX: tag MIX, white and grey, whichever voice is selected. It is not a
 * voice (ALGORITHM picks 1, 2, 3, DRUM only, and the lane stays on screen). Included by ui_studio.c after ui_grid.c; the
 * lane itself and its sound: punch.c stl_*, perf_block.
 * The PERFORM pads sequenced step by step (Ben, 28 Nov 2026: "would work if it had a selector similar to the drums that you
 * could then add in step by step?"; reading confirmed "Yes, exactly that"), the drum screen's way:
 *   SELECT           the pad, in the PERFORM grid's order (the 16 white keys column by column, then the black row), then
 *                    the lane's own repeats (1/4T 1/8T 1/16T 1/8D 1/16D 1/32); named in the header's chip and the caption
 *   the white keys   the pad's steps on the page shown (16 a page, a page a bar): lit = the pad plays over that step
 *   tap a step       unlit: it lights (joined to a lit neighbour of the same pad: one move); lit: it goes when its key
 *                    comes up (unless a knob turned meanwhile; a step out of the middle of a move splits it in two)
 *   hold a step      KNOB 1 LEN: its move's length in steps (from the move's first step), KNOB 2 its amount (the pad's
 *                    one knob, named as PERFORM names it: AMOUNT where the pad has one, TIME on STOP, RANGE on the sweeps;
 *                    none on the replays, mutes and the lane's repeats); + OCT- the pad's move over it goes
 *   KNOB 1           the amount new steps take: the pad's own PERFORM knob (Ben, 28 Nov 2026: "AMOUNT for new steps");
 *                    KNOB 2 the lane ON / OFF (its moves kept); KNOB 3 PADS: how many moves of 31 (turned, they are all
 *                    cleared at once: SAVE + OCT- brings them back); KNOB 4 its length, 1..64 steps, looping by itself under the tracks
 *   OCT- / OCT+      the page of steps before / after (stl_page_set)
 *   hold SEQ + OCT-  the pads cleared, as KNOB 3 (Ben, 28 Nov 2026: "Hold SEQ + OCT- clears the pads on STUT"; ui_input.c);
 *                    SEQ + OCT+ nothing here
 *   black keys 1..4  the page, bar 1 to 4, as on the GRID (Ben, 28 Nov 2026: "Black keys 1-4 pick the page; it stays put"),
 *                    drawn as the drum screen's 1 to 4 tiles; the other black keys have no job here (Ben, 28 Nov 2026:
 *                    "Remove it, SELECT does that job")
 * A move is a span of the lane's steps (punch.c pev_t, stl.ev: 31 of them, saved with each pattern): each costs one; a 32nd:
 * LANE FULL. The PERFORM pads played while the sequencer records land in the same spans, under their pad.
 * Lanes saved before this keep their lit steps (stl.on / lc / lx) and play them as they always did; each length shows as
 * its pad (1/4 1/8 1/16 as REPEAT's, 1/1 1/2 as the replays, 1/32 as the lane's), costs none of the 31, goes with a tap
 * or OCT-, and becomes a move (a span) when a neighbour joins it or a knob edits it. Saved with the project and each
 * section (project.c stl_put). */
static uint8_t stl_sel0;                                /* the pad SELECT picked, counted from 1/4 (zero at power-on: 1/4;
                                                         * kept in .bss, as the byte it replaces) */
static uint32_t stl_sel(void) { return (stl_sel0 + PF_S4) % STL_NE; }
static void stl_sel_put(uint32_t i) { stl_sel0 = (uint8_t)((i % STL_NE + STL_NE - PF_S4) % STL_NE); }
static uint16_t stl_held, stl_pend;                     /* white keys held; of those, lit steps that go when let go */
static uint16_t stl_fresh;                              /* of those, steps this press lit (OCT- to erase: unlit again) */
static uint8_t stl_pg;                                  /* the page of steps shown */
static uint32_t stl_sess;                               /* the undo session (one hold, or one knob's turns) */
_Static_assert(sizeof stl <= sizeof undo.st, "the lane fits the undo's room");
static uint16_t pf_col(uint32_t p);                     /* (ui_perf.c) */
static void pf_knob_fmt(uint32_t p, uint32_t k, int32_t x, char *v, int32_t *ratio);
static uint16_t te_dim_of(uint16_t c);                  /* (ui_op.c) */
static void kit_browse(int32_t s);                      /* (ui_kit.c) */
static const char *ste_short(uint32_t i) { return i < PF_NKEY ? PFD[i].pad : LST_NAME[(i - PF_NKEY) % LST_N]; }

static void ste_name(uint32_t i, char *t, uint32_t n)   /* its name in words, as PERFORM's caption */
{
    if (i < PF_NKEY) {
        str_cpy(t, PFD[i].name, n);
    } else {
        str_cpy(t, LST_NAME[(i - PF_NKEY) % LST_N], n);
        str_cpy(t + str_len(t), " REPEAT", n - str_len(t));
    }
}
static uint16_t ste_col(uint32_t i) { return pf_col(ste_pad(i)); }   /* a mute its voice's colour, an effect white */
static uint16_t ste_fill(uint32_t i)                    /* a move's fill: an effect light grey, a mute its voice's colour */
{
    uint16_t c = ste_col(i);
    return c == C_WHITE ? TE_G4 : c;
}
/* ---- the edits (each marks the undo first; the lane's own: punch.c ste_*) ---- */
static int stl_full_say(int ok)                         /* not room for another move: it says so */
{
    if (!ok)
        ui_message("LANE FULL");
    ui.force = 1;
    return ok;
}
static void ste_amt_turn(uint32_t i, uint32_t s, int32_t d)   /* KNOB 2 with step s held: its move's amount */
{
    const pev_t *e = ste_span_at(i, s);
    int32_t k = ste_knob(i, e), r;
    if (k < 0) {
        ui_message("NO AMOUNT ON THIS PAD");
        return;
    }
    {
        const pk_t *kd = &PFD[ste_pad(i)].k[k];
        r = ste_amt_step(i, s, kd->hi - kd->lo > 20 ? accel(EN_K2, d, kd->hi - kd->lo) : (d > 0 ? 1 : -1));
    }
    stl_full_say(r != 0);
}
static int stl_shown(void) { return stl_view && on_drum_page(); }   /* (whichever voice is selected) */
static uint32_t stl_pages(void) { return (stl.len + 15u) / 16u; }
static void stl_mark(void)                              /* undo (SAVE + OCT-): the lane before this edit (ui.c undo_swap) */
{
    if (undo.valid && !undo.undone && undo.trk == NTRK && undo.sess == stl_sess)
        return;
    fm1_irq_off();                                      /* (a take marks it from the audio ISR too) */
    memcpy(undo.st, &stl, sizeof stl);
    undo.trk = NTRK;
    undo.sess = stl_sess;
    undo.valid = 1;
    undo.undone = 0;
    fm1_irq_on();
}
/* the moves cleared, KNOB 3 turned (28 Nov 2026: at once, one undo); the old lit steps too */
static void stl_pads_clear(void)
{
    uint32_t i;
    stl_sess = (undo_sess += 4u) | 3u;
    stl_mark();
    for (i = 0; i < PEV_N; i++)
        stl.ev[i].fx = 0;
    for (i = 0; i < 8u; i++)
        stl.on[i] = 0;
    did_say("PADS", " CLEARED", OV_MIX);
}
/* KNOB 3 turned, or hold SEQ + OCT- (28 Nov 2026): the pads cleared, or said there are none */
static void stl_pads_clear_ask(void)
{
    if (!pev_count() && !ste_lit_any())
        ui_message("NO PADS IN THE LANE");
    else
        stl_pads_clear();
}
/* the page of steps shown (OCT- / OCT+ here; a page picked any other way: the same) */
static void stl_page_set(uint32_t pg)
{
    stl_pg = (uint8_t)(pg < stl_pages() ? pg : stl_pages() - 1u);
    ui.force = 1;
}
/* FX's last category opens the lane, from any screen and whichever voice is selected (the voice stays selected: ALGORITHM
 * still picks 1, 2, 3, DRUM; the lane stays) */
static void stl_open(void)
{
    if (!on_drum_page())
        studio_open(SC_DRUM);
    if (!stl_view)
        stl_pg = 0;
    stl_view = 1;
    ui.force = 1;
}
static void stl_leave(void)                             /* another category, HOME, a page: the lane's screen goes, its held
                                                         * steps let go */
{
    if (stl_view)
        stl_held = stl_pend = stl_fresh = 0, ui.force = 1;
    stl_view = 0;
}
/* (28 Nov 2026) other steps came in under a hold (CHAIN's next pattern, a pattern picked or loaded: perf.pchg): every hold on
 * steps ends there and writes nothing more: the steps held on the GRID, the drum screen and the STUTTER lane (let go, they
 * clear nothing; a knob turned edits no lock), and the notes held in STEP REC (let go, they write nothing). What a press
 * already did stays with the pattern it was made in (CHAIN keeps the pattern left as it is). Each frame and before a key */
static void pat_hold_end(void)
{
    if (!perf.pchg)
        return;
    perf.pchg = 0;
    if (sg_held) {
        sg_drop();
        if (syn_tab && !is_drum(TSEL))                  /* (the step's locks were on show: TRIG again, as when let go) */
            syn_go(0u, syn_half[0] < TH_PATT ? syn_half[0] : 0u);
    }
    stl_held = stl_pend = stl_fresh = 0;
    if (sr_down)
        sr_done = 1;
    ui.force = 1;
}
static void stl_fix(void)                               /* once a frame (ui_input.c): left by any way off its screen; a page
                                                         * the lane does not have (a shorter lane loaded or chained in) */
{
    if (stl_view && !on_drum_page())
        stl_leave();
    pat_hold_end();
    if (stl_pg >= stl_pages())
        stl_page_set(stl_pages() - 1u);
}
/* SELECT on the lane (ui_sel.c): the next / previous pad, round from the last to the first; a step held: it stays */
static void stl_sel_turn(int32_t s)
{
    if (stl_held) {
        ui_message("LET GO OF THE STEP");
        return;
    }
    stl_sel_put(stl_sel() + (s > 0 ? 1u : STL_NE - 1u));
    ui.force = 1;
}
/* a key on the lane (ui_grid.c grid_key) */
static void stl_key(uint32_t k, uint32_t down)
{
    int32_t w = punch_key(k);
    uint32_t s, b, i = stl_sel();
    if (w < 0) {                                        /* (black keys only where drawn) 1 to 4: the page tiles, no step held */
        int32_t bi = punch_fx_of_key(k) - 16;
        if (down && bi >= 0 && bi < 4 && (uint32_t)bi < stl_pages() && !stl_held)
            stl_page_set((uint32_t)bi);
        return;
    }
    b = 1u << w;
    s = stl_pg * 16u + (uint32_t)w;
    if (!down) {
        if (!(stl_held & b))
            return;
        step_keep_tick();                               /* (held HOLD_MS: kept, Ben 28 Nov 2026) */
        stl_held &= (uint16_t)~b;
        stl_fresh &= (uint16_t)~b;
        if ((stl_pend & b) && s < stl.len)
            stl_full_say(ste_off(i, s));                /* a tap on a lit step: it goes */
        stl_pend &= (uint16_t)~b;
        ui.force = 1;
        return;
    }
    if (s >= stl.len)
        return;
    if (!stl_held)
        stl_sess = (undo_sess += 4u) | 3u;
    stl_mark();
    stl_held |= (uint16_t)b;
    ui.step_kt[w] = (uint8_t)(fm1_ms >> 2);
    if (ste_has(i, s))
        stl_pend |= (uint16_t)b;
    else if (stl_full_say(ste_on(i, s)))
        stl_fresh |= (uint16_t)b;
    ui.force = 1;
}
/* the lane's knobs and buttons (ui_studio.c drum_screen_input, while it is shown) */
static void stl_input(uint32_t pressed)
{
    uint32_t k, w, i = stl_sel();
    int32_t s;
    pat_hold_end();
    if ((pressed & 1u << panel.btn[B_OCTDN]) | (pressed & 1u << panel.btn[B_OCTUP]) && !stl_held) {
        stl_page_set((stl_pg + ((pressed >> panel.btn[B_OCTUP]) & 1u ? 1u : stl_pages() - 1u)) % stl_pages());
    } else if ((pressed & 1u << panel.btn[B_OCTDN]) && stl_held) {   /* a step held + OCT-: the pad's move over it goes */
        uint32_t n = 0;
        stl_mark();
        for (w = 0; w < 16u; w++)                       /* (a step lit by this very press: unlit, the press was for this) */
            if ((stl_fresh >> w) & 1u && stl_pg * 16u + w < stl.len)
                stl_full_say(ste_off(i, stl_pg * 16u + w));
        for (w = 0; w < 16u; w++) {
            uint32_t st = stl_pg * 16u + w;
            uint64_t lr, sr;
            if (!((stl_held >> w) & 1u) || st >= stl.len || ((stl_fresh >> w) & 1u))
                continue;
            lr = ste_run_at(ste_lit(i), st), sr = ste_run_at(ste_mask(i), st);
            if (lr)
                stl_unlit(lr);
            if (sr)
                ste_put(i, ste_mask(i) & ~sr), ui.force = 1;   /* (fewer spans: always room) */
            n += lr || sr;
        }
        stl_fresh = 0;
        stl_pend &= (uint16_t)~stl_held;                /* (a lit step stays when let go) */
        if (n)
            work_say(ste_short(i), " ERASED", OV_MIX);
        else
            ui_say(ste_short(i), " NOT ON THIS STEP");
        ui.force = 1;
    }
    if ((s = panel_enc(EN_PRESET)) != 0) {              /* (review of 1.0.15: PRESETS the selected voice's sound here too) */
        if (is_drum(TSEL))
            kit_browse(s);
        else
            preset_turn(s);
    }
    if ((s = panel_enc(EN_SELECT)) != 0)                /* SELECT: the pad (ui_sel.c, its chip) */
        sel_turn(s);
    for (k = 0; k < 4u; k++) {
        uint32_t again;
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        again = ui.hot_t && ui.hot_col == k;             /* (turning on: the same undo) */
        ui.hot_col = (uint8_t)k;
        ui.hot_t = 40;
        if (stl_held) {                                 /* a step held: KNOB 1 its move's length, KNOB 2 its amount */
            int32_t f = -1;
            uint32_t done = 0;
            if (k > 1u)
                continue;
            stl_mark();
            for (w = 0; w < 16u && f < 0; w++)
                if ((stl_held >> w) & 1u && stl_pg * 16u + w < stl.len)
                    f = (int32_t)w;
            if (f >= 0 && k == 0u) {                    /* (the first step held's move) */
                stl_full_say(ste_len_turn(i, stl_pg * 16u + (uint32_t)f, s));
            } else if (f >= 0) {                        /* (each move held, once) */
                for (w = 0; w < 16u; w++) {
                    uint32_t st = stl_pg * 16u + w;
                    pev_t *e;
                    if (!((stl_held >> w) & 1u) || st >= stl.len || !ste_has(i, st))
                        continue;
                    if (!stl_full_say(ste_adopt(i, st)))
                        continue;
                    e = ste_span_at(i, st);
                    if (!e || (done >> (e - stl.ev)) & 1u)
                        continue;
                    done |= 1u << (e - stl.ev);
                    ste_amt_turn(i, st, s);
                }
            }
            stl_pend &= (uint16_t)~stl_held;            /* (edited: kept when let go) */
            stl_fresh = 0;
            ui.force = 1;
            continue;
        }
        if (k == 0u) {                                  /* the amount new steps take: the pad's PERFORM knob itself (what a
                                                         * pad plays with live; no byte of its own) */
            uint32_t p = ste_pad(stl_sel()), q;
            int32_t ka = ste_knob(stl_sel(), 0), x;
            const pk_t *kd;
            if (ka < 0) {
                ui_message("NO AMOUNT ON THIS PAD");
                continue;
            }
            kd = &PFD[p].k[ka];
            x = clamp(perf.par[p][ka] + (kd->hi - kd->lo > 20 ? accel(EN_K1, s, kd->hi - kd->lo) : (s > 0 ? 1 : -1)),
                      kd->lo, kd->hi);
            if (p >= PF_ISOL && p <= PF_ISOH)           /* (the three isolators share their knobs, as on PERFORM) */
                for (q = PF_ISOL; q <= PF_ISOH; q++)
                    perf.par[q][ka] = (int8_t)x;
            perf.par[p][ka] = (int8_t)x;
        } else if (k == 1u) {
            stl.act = (uint8_t)(s > 0);
        } else if (k == 2u) {                           /* PADS: turned, every move cleared at once (SAVE + OCT-: back) */
            stl_pads_clear_ask();
        } else if (k == 3u) {
            if (!again)
                stl_sess = (undo_sess += 4u) | 3u;
            stl_mark();
            stl.len = (uint8_t)clamp((int32_t)stl.len + accel(EN_K4, s, 63), 1, NSTEP);
            if (stl_pg >= stl_pages())
                stl_page_set(stl_pages() - 1u);
        }
        ui.force = 1;
    }
}
/* the keys' lights: the selected pad's steps on the page shown, the playhead blinking, the keys held (the drum screen's
 * way: only the sound picked; the other pads' moves are in the picture) */
static uint32_t stl_keys_lit(uint32_t blink)
{
    uint32_t i, m = 0, sel = stl_sel();
    uint64_t on = ste_mask(sel) | ste_lit(sel);
    for (i = 0; i < 16u; i++) {
        uint32_t s = stl_pg * 16u + i, o;
        if (s >= stl.len)
            continue;
        o = (uint32_t)bit64(on, s);
        if (song.playing && s == stl_pos)
            o = !o || blink;
        if (o || ((stl_held >> i) & 1u))
            m |= 1u << key_of_white(i);
    }
    return m;
}
static uint32_t pop64(uint64_t m)
{
    uint32_t n = 0;
    for (; m; m &= m - 1u)
        n++;
    return n;
}
/* the moves as the picture draws them: the spans (q < PEV_N), then the old lit steps a length at a time; *id its pad, *m the
 * steps of the page shown it covers, *now: playing at the playhead. 0: none there */
static int stl_move(uint32_t q, uint32_t *id, uint32_t *m, uint32_t *now)
{
    uint32_t w, s, c;
    *m = 0, *now = 0;
    if (q < PEV_N) {
        const pev_t *e = &stl.ev[q];
        if ((*id = ste_of(e)) >= STL_NE)
            return 0;
        for (w = 0; w < 16u; w++)
            if (pev_covers(e, stl_pg * 16u + w))
                *m |= 1u << w;
        *now = song.playing && stl.act && pev_covers(e, stl_pos);
        return 1;
    }
    c = q - PEV_N;
    *id = ste_of_code(c);
    for (w = 0; w < 16u; w++)
        if ((s = stl_pg * 16u + w) < stl.len && stl_lit(s) && stl_code(s) == c)
            *m |= 1u << w;
    *now = song.playing && stl.act && stl_pos < stl.len && stl_lit(stl_pos) && stl_code(stl_pos) == c;
    return 1;
}
static int32_t cv_text_tall_n(int32_t x, int32_t y, const char *s, uint16_t c, int32_t adv);   /* (ui_drum.c) */
/* the lane, the drum screen's way (Ben, 28 Nov 2026: "Tiles = picked pad; rows = only the others"): first the pad picked, its
 * short name tall in its colour (an effect white, a mute its voice's), beside it its name in words (a step held: STEP n) and
 * PADS n/31; then its steps, the 16 of the page as tiles in two rows of eight, a move one bar with its amount at its start,
 * the step held white, the playhead a white line; then every other pad's moves, quieter, named, under the steps they cover
 * (the same two rows of 8); the knobs; the tracks. The page tiles 1 to 4 (black keys 1 to 4, as many as the lane has
 * bars) at the PADS line's right end, as on the drum screen; the other black keys have no job here: not drawn */
static void stl_draw(void)
{
    static uint32_t head, sig_was, footer, bar;
    static char v[4][8];
    const char *lab[4] = {"", "on", "pads", "steps"}, *val[4] = {v[0], v[1], v[2], v[3]};
    int32_t ratio[4] = {0, 0, 0, 0};
    uint32_t j, sig, hs = 0xFFu, sel = stl_sel(), L = stl_L(), np = pev_count(), dim = 0;
    uint64_t sm = ste_mask(sel), on = sm | ste_lit(sel);
    uint16_t pc = ste_col(sel), pf = ste_fill(sel), poff = pc == C_WHITE ? TE_G2 : te_dim_of(pc);
    int32_t ka = ste_knob(sel, 0);
    char t[32];
    for (j = 16u; j--;)                                 /* (the first step held) */
        if ((stl_held >> j) & 1u && stl_pg * 16u + j < stl.len)
            hs = stl_pg * 16u + j;
    /* tag MIX as DELAY, REV/CHO and MASTER: FX's whole-mix group; the pad picked in SELECT's chip (ui_sel.c) */
    op_header("MIX", TE_G4, "STUTTER", &head);
    sig = studio_hash(stl.len * 7u + stl.act * 131u + stl_pg * 977u + stl_held * 3u + sel * 7919u +
                      (song.playing ? stl_pos + 1u : 0u) * 71u, "");
    for (j = 0; j < sizeof stl; j++)
        sig = sig * 31u + ((const uint8_t *)&stl)[j];
    if (ui.force || sig != sig_was) {
        uint32_t more = 0;                              /* (other pads' moves the rows cannot show) */
        sig_was = sig;
        cv_begin(240, 124, C_BLACK);
        for (j = 0; j < 16u; j++) {                     /* the pad's steps */
            uint32_t s = stl_pg * 16u + j, h = (stl_held >> j) & 1u;
            int32_t x = 4 + (int32_t)(j % 8u) * 29, y = 34 + (int32_t)(j / 8u) * 22;   /* (review of 1.0.15: the lines
                                                         * above 18 px apart; the tiles 20 tall) */
            if (s >= stl.len)
                continue;
            if (bit64(on, s)) {                         /* (a move: one bar across its steps, its amount at its start) */
                uint32_t sp = (uint32_t)bit64(sm, s), q, n = 1;
                int join = j % 8u != 7u && s + 1u < stl.len && bit64(on, s + 1u) && (uint32_t)bit64(sm, s + 1u) == sp;
                int first = !(j % 8u) || !bit64(on, s - 1u) || (uint32_t)bit64(sm, s - 1u) != sp;
                uint16_t bg = stl.act ? pf : poff;
                cv_rect(x, y, join ? 29 : 27, 20, h ? C_WHITE : bg);
                if (h && join)
                    cv_rect(x + 27, y, 2, 20, bg);
                if (first && sp && ka >= 0) {
                    const pev_t *e = ste_span_at(sel, s);
                    int32_t r;
                    char a[10];
                    for (q = j + 1u; q % 8u && stl_pg * 16u + q < stl.len && bit64(on, stl_pg * 16u + q) &&
                         (uint32_t)bit64(sm, stl_pg * 16u + q) == sp; q++)
                        n++;
                    pf_knob_fmt(ste_pad(sel), (uint32_t)ka, ste_amt_of(sel, e), a, &r);
                    if (text_w(&FONT_S, a) + 4 <= (int32_t)n * 29 - 2)
                        cv_text(x + 3, y + 2, &FONT_S, a, stl.act || h ? C_BLACK : TE_G4);
                }
            } else {
                op_box(x, y, 27, 20, h ? C_WHITE : j % 4u ? TE_G2 : TE_G3);
            }
            if (song.playing && s == stl_pos)
                cv_rect(x, y + 18, 27, 2, C_WHITE);
        }
        for (j = 0; j < stl_pages() && j < 4u; j++) {   /* the page tiles on black keys 1 to 4 (the drum screen's, at the PADS
                                                         * line's right end, under the name): the one shown light, the others
                                                         * grey; the playhead a white line under its bar */
            int32_t x = 158 + (int32_t)j * 20;
            char lb[2] = {(char)('1' + j), 0};
            cv_rect(x, 19, 18, 12, j == stl_pg ? TE_G4 : TE_G1);
            te_text_c(x + 9, 17, lb, j == stl_pg ? C_BLACK : TE_G4);
            if (song.playing && stl_pos / 16u == j)
                cv_rect(x, 31, 18, 2, C_WHITE);
        }
        {   /* (review, Ben: "Same columns as the steps") the other pads' moves, in the same two rows of 8 as the steps, under
             * the same columns, a bar a run, named, dark (a mute's in its voice's dark shade); one over one already drawn
             * in its row counts in "+n"; one playing now: a white line under it */
            uint32_t rows[2] = {0, 0}, q, any = 0;
            for (q = 0; q < PEV_N + 6u; q++) {
                uint32_t id, m, now, r, w, clash = 0;
                uint16_t c, bg, fg;
                if (!stl_move(q, &id, &m, &now) || id == sel || !m)
                    continue;
                any = 1;
                for (r = 0; r < 2u; r++)
                    clash |= (rows[r] >> (r * 8u)) & (m >> (r * 8u)) & 0xFFu;
                if (clash) {
                    more++;
                    continue;
                }
                rows[0] |= m & 0xFFu, rows[1] |= m & 0xFF00u;
                c = ste_col(id);
                bg = c == C_WHITE ? TE_G1 : te_dim_of(c), fg = c == C_WHITE ? TE_G3 : c;
                for (w = 0; w < 16u; w++) {             /* each run of steps it covers, broken at the row's end */
                    uint32_t e0 = w;
                    int32_t x, wd, y;
                    const char *nm = ste_short(id);
                    if (!((m >> w) & 1u))
                        continue;
                    while (w + 1u < 16u && (w + 1u) % 8u && (m >> (w + 1u)) & 1u)
                        w++;
                    x = 4 + (int32_t)(e0 % 8u) * 29, wd = (int32_t)(w - e0 + 1u) * 29 - 2, y = 80 + (int32_t)(e0 / 8u) * 18;
                    cv_rect(x, y, wd, 11, bg);
                    if (now)
                        cv_rect(x, y + 10, wd, 1, C_WHITE);
                    if ((int32_t)text_w(&FONT_S, nm) + 3 <= wd)
                        cv_text(x + 2, y - 3, &FONT_S, nm, fg);
                }
            }
            if (!any && !np && !ste_lit_any())
                cv_text(4, 86, &FONT_S, "TAP A KEY TO ADD A STEP", TE_G3);
        }
        {   /* the pad picked: its short name tall; its name in words (a step held: STEP n), PADS n/31 */
            char r[24];
            int32_t x;
            str_cpy(t, ste_short(sel), sizeof t);
            x = cv_text_tall_n(4, 2, t, stl.act ? pc : TE_G3, 9) + 6;
            if (hs < NSTEP) {
                str_cpy(t, "STEP ", sizeof t);
                fmt_int(t + 5, (int32_t)hs + 1);
            } else {
                ste_name(sel, t, sizeof t);
            }
            while (t[0] && x + text_w(&FONT_S, t) > 236)
                t[str_len(t) - 1u] = 0;
            cv_text(x, 0, &FONT_S, t, hs < NSTEP ? C_WHITE : stl.act ? TE_G4 : TE_G3);
            if (!stl.act) {
                str_cpy(r, "LANE OFF", sizeof r);
            } else {
                str_cpy(r, "PADS ", sizeof r);
                fmt_int(r + 5, (int32_t)np);
                str_cpy(r + str_len(r), "/31", 4);
                if (more) {                             /* (only where it fits left of the page tiles) */
                    uint32_t e = str_len(r);
                    str_cpy(r + e, " +", 3);
                    fmt_int(r + str_len(r), (int32_t)more);
                    if (x + text_w(&FONT_S, r) > 154)
                        r[e] = 0;
                }
            }
            cv_text(x, 18, &FONT_S, r, np >= PEV_N && stl.act ? C_WHITE : TE_G3);
        }
        cv_h = 131 - SG_BODY_Y;                        /* (down to the tab row) */
        cv_blit(0, SG_BODY_Y);
    }
    {
        static uint32_t tabs;
        nav_tabs(TE_G4, 0, &tabs);                     /* (no categories; the -/+ legend) */
    }
    for (j = 0; j < 4u; j++)
        v[j][0] = 0;
    if (hs < NSTEP) {                                   /* a step held: its move's length, its amount */
        uint32_t n = pop64(ste_run_at(on, hs));
        const pev_t *e = ste_span_at(sel, hs);
        lab[0] = "len", lab[1] = lab[2] = lab[3] = "";
        if (n) {
            fmt_int(v[0], (int32_t)n);
            ratio[0] = (int32_t)n * 1000 / (int32_t)L;
        } else {
            str_cpy(v[0], "-", 8);
        }
        if (ka >= 0 && n) {
            lab[1] = PFD[ste_pad(sel)].k[ka].lab;
            pf_knob_fmt(ste_pad(sel), (uint32_t)ka, ste_amt_of(sel, e), v[1], &ratio[1]);
        }
    } else {                                            /* KNOB 1: the amount new steps take (the pad's PERFORM knob) */
        if (ka >= 0) {
            lab[0] = PFD[ste_pad(sel)].k[ka].lab;
            pf_knob_fmt(ste_pad(sel), (uint32_t)ka, perf.par[ste_pad(sel)][ka], v[0], &ratio[0]);
        } else {
            lab[0] = "amount", str_cpy(v[0], "-", 8), dim = 1u;
        }
        str_cpy(v[1], stl.act ? "ON" : "OFF", 8);
        ratio[1] = stl.act ? 1000 : 0;
        fmt_int(v[3], (int32_t)stl.len);
        fmt_int(v[2], (int32_t)np);
        ratio[2] = (int32_t)np * 1000 / (int32_t)PEV_N;
        ratio[3] = ((int32_t)stl.len - 1) * 1000 / 63;
    }
    {   /* the dials, white-grey (the lane is everyone's) */
        static char lu[4][8];
        for (j = 0; j < 4u; j++) {
            te_upper(lu[j], lab[j], sizeof lu[j]);
            lab[j] = lu[j];
        }
        op_dials(lab, val, ratio, 0, dim, TE_G4, 101u + (hs < NSTEP), &footer);
    }
    op_trackbar(&bar);
}
