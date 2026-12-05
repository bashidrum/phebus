/* SPDX-License-Identifier: GPL-3.0-only */
/* The drum screen, the Analog Rytm MKII's way (PHEBUS wave 3; Ben, 21 Nov 2026: "Drums: the Analog Rytm MKII's easy drum
 * programming. Pick a sound, 16 trig keys, hold a trig and turn to lock, sound pages in the Rytm's order (SRC, FLTR, AMP,
 * LFO), mute, fill, retrig, chromatic"; pickers "Drum pages: B: four dials over the knobs", "Locks: Rytm way", "Make every
 * kit editable"). Included by ui_studio.c after ui_grid.c (the step keys, the steps held, the pages of steps are the GRID's).
 *
 *   the screen     the selected sound's name, large; the 4 x 4 sound map (a tile a sound: dim with trigs, lit as it
 *                  plays, framed white when selected, a yellow M muted, an ice-blue S soloed); its 16 trigs of the page
 *                  (a lock: a square in it; a retrig: lines; a condition: a notch; held: framed white; the playhead
 *                  under); what the held trig holds; the tabs TRIG SRC FLTR AMP LFO FX and the half (1/2); four dials,
 *                  each over its knob: its name and its value, one size in fixed columns, a locked value inverted
 *   the keys       the 16 steps of the page of the selected sound (as every GRID); (28 Nov 2026) black keys 1 .. 4 the page
 *                  of steps, drawn as tiles 1 .. 4 at the right of the line under the name (sg_pages_live; a page picked
 *                  stays in view, ui_grid.c sg_pin)
 *   the pages      EDIT: SRC, again the next page (FLTR AMP LFO FX); ENV: AMP, LFO: LFO (again: the page's next half); SEQ:
 *                  TRIG (again: its next half); SELECT walks every half of every page; they change the page with a trig
 *                  held too. FX (wave 8, Ben 22 Nov 2026: "FX = whole mix only"; the drum voice's bus insert "stays its
 *                  own"): the drum voice's own FILTER, INSERT, SENDS, SLICER, the Rytm's FX track; a trig held,
 *                  its knobs lock them on the step as any tab's (it was the FX button with a trig held)
 *   the knobs      nothing held: the sound's value (the first turn on a built-in kit makes the project's own copy,
 *                  drum_snd.c); a trig held: the value LOCKED on that trig (TRIG: the trig's own VEL RETRIG NUDGE COND,
 *                  CHANCE LENGTH CURVE NOTE). OCT- with a trig held: the lock of the knob last turned goes, again (or
 *                  nothing turned): every lock of the trig; on TRIG: its condition, chance, nudge, retrig and every lock
 *   SEL held       the 16 keys pick the sound (the Rytm's TRACK + pad); in MUTE mode they solo it
 *   SEL tapped     MUTE mode: the 16 keys mute / unmute the 16 sounds (again: back)
 *   ARP tapped     CHROMATIC mode: the 27 keys play the selected sound at their pitches, OCT- / OCT+ the octave; recorded
 *                  live, each trig keeps its pitch (a NOTE lock). Again: back
 *   ARP held       RETRIG: a key retrigs its sound at the rate KNOB 1 or a black key picks (1/4 .. 1/80) */
#define DPG_TABS 6u                                     /* TRIG SRC FLTR AMP LFO FX */
#define DPG_FX 5u
static uint8_t drum_pg = 1;                             /* 0 TRIG, 1 SRC, 2 FLTR, 3 AMP, 4 LFO (drum_snd.c DPG_* + 1), 5 FX */
static uint8_t drum_half[DPG_TABS];                     /* each page's half shown */
static uint8_t drum_pg_last = 1;                        /* the sound page last shown (EDIT, ENV, LFO come back to it) */
static uint8_t map_lyr, map_vis;                        /* (ui_map.c: LFO held to map) */
static const char *nav_map_hint;
static const char *hdr_mchip;                          /* (ui_op.c) */
static void map_chip(uint32_t l);
static void dmap_dials(uint32_t *cache);                /* (ui_kit.c) */
static void dpic_filter(uint32_t l);                    /* (review 26 Nov, U3: ui_synth.c, the synth pages' drawings in teal) */
static void dpic_lfo(uint32_t l);
static void dpic_sends(uint32_t l);
static void dpic_kit(uint32_t h);
static uint32_t dpic_sig(uint32_t l);
static uint32_t dmap_marks(void);
/* (drum_newvel, the velocity a new trig and a drum key take: seq.c; TRIG, nothing held: KNOB 1) */
static uint8_t dk_touch = 0xFF;                         /* a trig held: the id of the knob last turned in this hold */
static const char *const DPG_NAME[DPG_TABS] = {"TRIG", "SRC", "FLTR", "AMP", "LFO", "FX"};
/* (wave 8) the FX tab's halves: the drum voice's own pages (params.c PAGES: INSERT, FILTER of FAM_DRM, the SLICER
 * every voice has), by name once. (The drum effects under FX, Ben 23 Nov 2026, 21:30 to 21:45, "Just mirror the synths as
 * closely as possible") in a synth voice's FX order: INS (the kit's INSERT, its MIX on KNOB 4), SENDS (the SELECTED SOUND's own:
 * DELAY, REVERB, KIT FX; a sound page, not a PAGES one), SLICER (the kit's). (Review 26 Nov, Ben's picker "One white MIX
 * screen": the whole mix's MIX is the PAGES' DELAY, REV/CHO, MASTER, the same screen whichever voice is selected, as STUT
 * is; no longer halves here.) The kit's FILTER is the last half: EDIT's third category (Ben 21:40, "FILTER should live
 * under Edit"), not FX's. The kit's pages say KIT in the header; SELECT turns the kit INSERT's type and the SLICER's mode
 * there, as on a synth voice's FX pages (review 26 Nov, "Type on SELECT, as synths") */
#define NDBUS 4u                                        /* (Ben, 26 Nov 2026, "move MIX to K4": the kit INSERT one page, its MIX
                                                         * on KNOB 4; no INSERT 2) */
#define DBH_SENDS 1u                                    /* the selected sound's SENDS */
#define DBH_SLICER 2u                                   /* the kit's SLICER */
#define DBH_FILTER 3u                                   /* the kit's FILTER (EDIT's KIT FLT) */
static uint8_t dbus_pg[NDBUS];
static uint32_t dbus_page(uint32_t h)                   /* the FX tab's half h: its PAGES index (SENDS: none, 0) */
{
    static const char *const T[NDBUS] = {"INSERT", "", "SLICER", "FILTER"};
    if (!dbus_pg[0]) {
        uint32_t i, k;
        for (k = 0; k < NDBUS; k++)
            for (i = 0; i < NPAGES; i++)
                if (PAGES[i].fam == FAM_DRM && str_eq(PAGES[i].title, T[k]))
                    dbus_pg[k] = (uint8_t)i;
    }
    return dbus_pg[h % NDBUS];
}

static uint32_t dpg_halves(uint32_t pg)
{
    uint32_t f;
    return pg == 0u ? TH_N : pg == DPG_FX ? NDBUS : dh_count(drum_model(), pg - 1u, &f);
}
static uint32_t dpg_half(void)
{
    uint32_t n = dpg_halves(drum_pg);
    return drum_half[drum_pg % DPG_TABS] < n ? drum_half[drum_pg % DPG_TABS] : 0u;
}
static int dpg_sends(void) { return drum_pg == DPG_FX && dpg_half() == DBH_SENDS; }   /* the sound's SENDS (FX) */
static int dpg_snd(void) { return (drum_pg && drum_pg < DPG_FX) || dpg_sends(); }    /* a page of the selected sound */
static int dpg_bus(void) { return drum_pg == DPG_FX && dpg_half() != DBH_SENDS; }     /* a PAGES page: the kit's, the mix's */
static int dpg_kit(void) { return dpg_bus(); }          /* the KIT's (every PAGES half: INSERT, SLICER, FILTER) */
/* (U2, Ben 26 Nov) the empty kit INSERT: its knobs show nothing, do nothing, lock nothing, as a synth voice's empty slot (its
 * values' labels say "-"; its MIX on KNOB 4 too) */
static int dkit_dead(const page_t *pg, uint32_t k, const param_desc_t *d)
{
    return !d || !d->label || d->label[0] == '-' || (pg->id[k & 3u] == P_IMIX && !TDRUM->p[P_ITYPE]);
}
static uint32_t dpg_id(uint32_t k)
{
    static const uint8_t SENDS[4] = {DSP_DEL, DSP_REV, DSP_KFX, 0xFF};   /* (a synth voice's SENDS: DELAY REVERB CHORUS) */
    if (dpg_sends())
        return SENDS[k & 3u];
    return drum_pg && drum_pg < DPG_FX ? dh_id(drum_model(), drum_pg - 1u, dpg_half(), k) : 0xFFu;
}
static uint32_t kfx_count(void)                         /* the sounds through the kit's effects (KIT FX ON) */
{
    uint32_t l, n = 0;
    for (l = 0; l < DRUM_LANES; l++)
        n += !sl_kfx_off(l);
    return n;
}
static void dpg_go(uint32_t pg, uint32_t half)
{
    if (pg)
        drum_pg_last = (uint8_t)pg;
    drum_pg = (uint8_t)(pg % DPG_TABS);
    drum_half[drum_pg] = (uint8_t)half;
    ui.force = 1;
}
static void drum_screen_open(void)                      /* the drum screen (from anywhere), the GRID's keys */
{
    if (!on_drum_page() || song.sel != TRK_DRUM)
        studio_open(SC_DRUM);
    if (stl_view)                                       /* (wave 9: left by a page button: its held steps let go too) */
        stl_held = stl_pend = stl_fresh = 0;
    stl_view = 0;
}
/* ---- the values */
static int32_t snd_val(uint32_t l, uint32_t id)          /* sound l's value of id, as it is (no lock) */
{
    return dsp_get(drum_model(), lane_snd(l), lane_lfo(l), l, id);
}
static int32_t lk_val(uint32_t id, uint32_t v)           /* a lock's byte as the value it holds (signed ones) */
{
    return id == DSP_FINE || id == DSP_NOTE || id == DSP_LDEP || id == DSP_LFAD || id == DSP_S0 + DS_FENV ||
           id == DSP_S0 + DS_LEVEL ? (int32_t)(int8_t)v : (int32_t)v;
}
/* the knob of id turned s, nothing held: the selected slot's value (wave 12: the project's own sound, edited directly; the
 * sends are the slot's too) */
static void slot_edited(uint32_t l);                    /* (ui_kit.c) */
static void snd_browse(int32_t s);
static void drum_param_set(uint32_t id, int32_t v);
static void drum_param_turn(uint32_t id, int32_t s, uint32_t role)
{
    uint32_t l = drum_lane & 15u, model = drum_model();
    const param_desc_t *d = dsp_desc(model, lane_snd(l), id);
    if (!d)
        return;
    drum_param_set(id, clamp(snd_val(l, id) + accel(role, s, d->max - d->min), d->min, d->max));
}
/* the selected slot's id set to v (in range) */
static void drum_param_set(uint32_t id, int32_t v)
{
    uint32_t l = drum_lane & 15u;
    fm1_irq_off();
    if (id == DSP_REV || id == DSP_DEL)
        sl_send_set(l, id - DSP_REV, (uint32_t)v);
    else if (id == DSP_KFX)
        sl_kfx_set(l, v == 0);
    else
        dsp_put(sl_mach(l), pkit.s[l].snd, &pkit.s[l].lfo, id, v);
    slot_edited(l);
    fm1_irq_on();
}
/* the trigs held (the selected sound's): the lock of id moved s (made at the sound's value first). All or none */
static void drum_lock_turn(uint32_t id, int32_t s, uint32_t role)
{
    uint32_t w, l = drum_lane & 15u, len = trk_len(TDRUM), need = 0, model = drum_model();
    const param_desc_t *d = dsp_desc(model, lane_snd(l), id);
    int32_t sk;
    if (!d)
        return;
    if (id == DSP_MODEL || id == DSP_KFX) {             /* (as the Rytm's machine: not lockable; KIT FX: the slot's) */
        ui_message("NOT LOCKABLE");
        return;
    }
    sk = accel(role, s, d->max - d->min);
    for (w = 0; w < 16u; w++) {
        uint32_t idx = sg_page() * 16u + w;
        need += ((sg_held >> w) & 1u) && idx < len && dt_has(idx, l) && dt_lk(idx, l, id) < 0;
    }
    if (need > dt_free_lk()) {
        ui_message("SOUND LOCKS FULL: 128");
        return;
    }
    sg_undo(TDRUM);
    fm1_irq_off();
    for (w = 0; w < 16u; w++) {
        uint32_t idx = sg_page() * 16u + w;
        int k;
        int32_t v;
        if (!((sg_held >> w) & 1u) || idx >= len || !dt_has(idx, l))
            continue;
        k = dt_lk(idx, l, id);
        v = clamp((k >= 0 ? lk_val(id, dpat.lk[k].val) : snd_val(l, id)) + sk, d->min, d->max);
        (void)dt_lk_set(idx, l, id, (uint32_t)(uint8_t)v);
    }
    fm1_irq_on();
    sg_pend &= (uint16_t)~sg_held;                      /* (edited: kept when let go) */
    dk_touch = (uint8_t)id;
    sync_reload = 1;
}
/* (review of 1.0.15, Ben 4 Dec 2026: "Match the synth") the drum TRIG's knobs in the synth TRIG's places: what they share in the
 * same slots (VEL KNOB 3 and COND KNOB 4 on 1/2, RETRIG KNOB 2 and NUDGE KNOB 3 on 2/2), NOTE where the synth's is, CHANCE beside
 * COND, the retrig's LENGTH and CURVE round RETRIG. DT_SLOT[the place, 0..7] = the value (0 VEL 1 RETRIG 2 NUDGE 3 COND, 4
 * CHANCE 5 LENGTH 6 CURVE, 7 NOTE) */
static const uint8_t DT_SLOT[8] = {7, 4, 0, 3, 5, 1, 2, 6};
/* TRIG with trigs held: knob k of the half shown (its value: DT_SLOT; 7 NOTE: a pitch lock, as chromatic mode records) */
static void drum_trig_turn(uint32_t k, int32_t s)
{
    uint32_t w, len = trk_len(TDRUM), sl = DT_SLOT[(dpg_half() * 4u + k) & 7u];
    sg_dk_enc = (uint8_t)(EN_K1 + k);
    if (sl == 7u) {
        drum_lock_turn(DSP_NOTE, s, EN_K1 + k);
        return;
    }
    sg_undo(TDRUM);
    sg_pend &= (uint16_t)~sg_held;
    fm1_irq_off();
    for (w = 0; w < 16u; w++) {
        uint32_t idx = sg_page() * 16u + w;
        if ((sg_held >> w) & 1u && idx < len)
            sg_drum_knob(idx, sl, s);
    }
    fm1_irq_on();
    sync_reload = 1;
}
/* OCT- with trigs held: on a sound page the lock of the knob last turned in this hold (none: every lock of the trig); on
 * TRIG all the trig holds (condition, chance, nudge, retrig, every lock, the drum voice's own locks on the step). OCT+:
 * the next condition (sg_held_oct) */
static void drum_held_oct(uint32_t up)
{
    uint32_t w, len = trk_len(TDRUM), l = drum_lane & 15u, n = 0, one = drum_pg && dk_touch != 0xFFu;
    char b[24];
    if (up)                                             /* (wave 9: OCT+ with a step held is no gesture: its condition is
                                                         * TRIG's KNOB 4 COND; a combo with no obvious link, removed) */
        return;
    if (dpg_bus()) {                                    /* (wave 8) the FX tab: the drum voice's own locks of the half shown */
        const page_t *pg = &PAGES[dbus_page(dpg_half())];
        if (!up && pg->scope != SC_TRACK) {
            ui_message("NO LOCK ON THIS PAGE");
            return;
        }
        sg_lpage = (uint8_t)(pg - PAGES);
        sg_held_oct(up);
        sg_lpage = 0xFF;
        return;
    }
    if (!drum_pg) {                                     /* (wave 10) TRIG: the hit itself goes, with all it holds */
        sg_held_erase();
        return;
    }
    if (sg_lpage < NPAGES) {
        sg_held_oct(up);
        return;
    }
    sg_undo(TDRUM);
    sg_pend &= (uint16_t)~sg_held;
    fm1_irq_off();
    for (w = 0; w < 16u; w++) {
        uint32_t idx = sg_page() * 16u + w;
        if ((sg_held >> w) & 1u && idx < len && dt_has(idx, l))
            n += dt_lk_del(idx, l, one ? dk_touch : DSP_ALL);
    }
    fm1_irq_on();
    sync_reload = 1;
    if (!n && !one) {                                   /* (wave 10) no lock left: the hit itself goes */
        sg_held_erase();
        return;
    }
    if (one && n) {
        const param_desc_t *d = dsp_desc(drum_model(), lane_snd(l), dk_touch);
        str_cpy(b, d ? d->label : "", 8);
        work_say("LOCK OFF: ", b, 3u);
    } else {
        fmt_int(b, (int32_t)n);
        work_say(b, n == 1u ? " LOCK OFF" : " LOCKS OFF", 3u);
    }
    dk_touch = 0xFF;                                    /* (OCT- again: every lock) */
}
/* (review of 1.0.15, Ben 4 Dec 2026: "the legend names what the next press does") OCT- with steps held, the next press's word:
 * LOCK (the lock of the knob last turned in this hold), LOCKS (every lock of the steps), STEP (the step itself: on TRIG, or no
 * lock left). The drums' FX tab: LOCKS (the half's) */
static const char *sg_oct_word(void)
{
    const track_t *t = TSEL;
    uint32_t w, len = trk_len(t), any = 0, k;
    if (is_drum(t)) {
        if (dpg_bus())
            return "LOCKS";
        if (!drum_pg)
            return "STEP";
        if (dk_touch != 0xFFu)
            return "LOCK";
        for (w = 0; w < 16u; w++) {
            uint32_t idx = sg_page() * 16u + w;
            if ((sg_held >> w) & 1u && idx < len && dt_has(idx, drum_lane & 15u))
                any |= dt_lk_n(idx, drum_lane & 15u) != 0u;
        }
        return any ? "LOCKS" : "STEP";
    }
    if (!syn_tab)
        return "STEP";
    if (syn_touch != 0xFFu)
        return "LOCK";
    for (w = 0; w < 16u; w++) {
        uint32_t idx = sg_page() * 16u + w;
        if ((sg_held >> w) & 1u && idx < len)
            for (k = 0; k < NLOCK; k++)
                any |= t->lock[k].step == idx;
    }
    return any ? "LOCKS" : "STEP";
}

/* ---- drawing */
static uint16_t drum_tile_col(uint32_t l)               /* a sound's tile in the map: lit as it plays, dim with trigs */
{
    uint32_t i, len = trk_len(TDRUM), has = 0;
    for (i = 0; i < len && !has; i++)
        has = dt_has(i, l);
    return pad_lit[l] ? TE_DRUM : has ? TE_MID[3] : TE_G1;
}
static uint8_t drum_map_nosel;                          /* (a kit page: the map frames no sound) */
/* the 16 sounds as a 4 x 4 map at (x0, y0), tiles w x h on a pitch of px, py: the drum grid (drums.c DRUM_GRID) */
static void drum_map(int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t px, int32_t py)
{
    uint32_t i;
    for (i = 0; i < DRUM_LANES; i++) {
        uint32_t l = DRUM_GRID[i];
        int32_t x = x0 + (int32_t)(i % 4u) * px, y = y0 + (int32_t)(i / 4u) * py;
        cv_rect(x, y, w, h, drum_tile_col(l));
        if ((drum_mute >> l) & 1u)
            cv_rect(x + w - 5, y + 2, 3, h - 4, TE_MUTE);
        else if ((drum_solo >> l) & 1u)
            cv_rect(x + w - 5, y + 2, 3, h - 4, TE_SOLO);
        if (l == drum_lane && !drum_map_nosel)
            op_box(x - 1, y - 1, w + 2, h + 2, C_WHITE);
    }
}
static uint32_t drum_map_sig(void)
{
    uint32_t l, s = drum_mute * 7u + drum_solo * 131u + drum_lane;
    for (l = 0; l < DRUM_LANES; l++)
        s = s * 3u + (drum_tile_col(l) == TE_DRUM ? 2u : drum_tile_col(l) == TE_MID[3] ? 1u : 0u);
    return s;
}
/* sound l's trigs of page bank in a row at y (cells w x h on a pitch of p from x0); held: framed; the playhead under */
static void drum_trig_row(uint32_t l, uint32_t bank, int32_t x0, int32_t y, int32_t w, int32_t h, int32_t p, int held)
{
    uint32_t j, len = trk_len(TDRUM), pl = song.playing ? TDRUM->seq_idx % len : 0xFFFFu;
    for (j = 0; j < 16u; j++) {
        uint32_t idx = bank * 16u + j;
        int32_t x = x0 + (int32_t)j * p, xi;
        if (idx >= len)
            continue;
        if (dt_has(idx, l)) {
            cv_rect(x, y, w, h, vel_col(dt_vel(idx, l)));
            if (dt_lk_n(idx, l))                        /* a lock: a square in it (the Rytm's lock trig) */
                cv_rect(x + w / 2 - 2, y + 4, 5, 5, C_BLACK);
            xi = dt_x(idx, l);
            if (xi >= 0 && dpat.x[xi].rrate) {          /* a retrig: three lines */
                uint32_t r;
                for (r = 0; r < 3u; r++)
                    cv_rect(x + 2, y + h - 10 + (int32_t)r * 3, w - 4, 1, C_BLACK);
            }
            if (xi >= 0 && dpat.x[xi].cond) {           /* a condition: a notch */
                cv_rect(x + w - 3, y, 3, 3, C_BLACK);
            }
        } else {
            op_box(x, y, w, h, j % 4u ? TE_G2 : TE_G3);
        }
        if (held && ((sg_held >> j) & 1u))
            op_box(x - 1, y - 1, w + 2, h + 2, C_WHITE);
        if (idx == pl)
            cv_rect(x, y + h + 3, w, 2, C_WHITE);
        else if (!(j % 4u))
            cv_rect(x, y + h + 3, 2, 2, TE_G3);         /* (the quarters) */
    }
}
static uint32_t drum_trig_sig(uint32_t l, uint32_t bank)
{
    uint32_t j, len = trk_len(TDRUM), s = l * 7919u + bank * 31u + len;
    for (j = 0; j < 16u; j++) {
        uint32_t idx = bank * 16u + j;
        int xi = dt_x(idx, l);
        s = s * 31u + dt_vel(idx, l) + dt_lk_n(idx, l) * 977u + (xi >= 0 ? dpat.x[xi].rrate * 13u + dpat.x[xi].cond * 7u : 0u);
    }
    return s + sg_held * 3u + (song.playing ? TDRUM->seq_idx % len + 1u : 0u) * 65537u;
}
/* the dials (PHEBUS wave 3; wave 4: every voice's, in its colour): each knob a 60 px column, its label at the top, the value
 * under it (a locked one inverted); the touched knob's label inverted and its value underlined. (Review of 1.0.15, Ben 4 Dec
 * 2026: "Bar instead of ring") where the value is, a 2 px bar the column's width under the label, in place of the 13 px ring at
 * the column's left, so the value has the whole column: up to three letters in the large face (16 px a letter), up to seven
 * in the tall face at the font's own 8 px a letter (until 1.0.15 squeezed to 7 beside the ring: CHROM read CHRDM). Nothing is
 * cut: dial_over counts any value past its column (0, always: tests/ui_pages_test.c) */
#define DIAL_CW 56                                      /* a column's room (60 apart: 4 px clear of the next) */
#define DIAL_BAR_Y 22                                   /* the bar's top row in the band (2 px): 6 px under the label */
#define DIAL_VAL_Y 26                                   /* the value's top (its capitals: rows 4 .. 23 of the 32), 6 px under it */
#define DIAL_VX 1                                       /* the value's start in its column */
#define DIAL_VW DIAL_CW                                 /* its room */
static uint32_t dial_over;                              /* values drawn past their column (0, always) */
static uint32_t dials_y = CUE_KNOB_Y;                    /* where the dials go (PHEBUS wave 6: PERFORM's lower) */
static const uint16_t *dial_tint;                       /* (wave 7) a colour a knob (HOME, the mixer); 0: col for all four */
static uint8_t dial_mark;                               /* (wave 11) a bit a knob: something is mapped onto it (ui_map.c) */
static int dial_big(const char *s) { return str_len(s) * 16u - 2u <= (uint32_t)DIAL_CW; }   /* the large face fits */
static int32_t dial_w(const char *s) { return dial_big(s) ? (int32_t)str_len(s) * 16 - 2 : (int32_t)str_len(s) * 8 - 1; }
static int dial_wide(const char *s) { return DIAL_VX + dial_w(s) > DIAL_CW + 1; }
static void dial_value(int32_t x, int32_t y, const char *s, uint16_t c)   /* the large face where it fits, else the tall one */
{
    if (dial_big(s))
        cv_text(x, y, &FONT_L, s, c);
    else
        cv_text_tall_n(x, y, s, c, 8);
}
/* the bar: kind 1 a position (ratio 0..1000, from the left), 2 an amount either side of the middle (-64..64), 0 none (a choice
 * with no position: its track alone). The part up to the value in c, the rest dark; a white end where the value is */
static void dial_bar(int32_t x0, int32_t y, uint32_t kind, int32_t v, uint16_t c, uint16_t dim)
{
    int32_t w = DIAL_CW, m = x0 + w / 2;
    cv_rect(x0, y, w, 2, dim);
    if (kind == 1u) {
        int32_t e = clamp(v, 0, 1000) * (w - 2) / 1000;
        cv_rect(x0, y, e, 2, c);
        cv_rect(x0 + e, y, 2, 2, C_WHITE);
    } else if (kind == 2u) {
        int32_t e = clamp(v, -64, 64) * (w / 2) / 64;
        if (e > 0)
            cv_rect(m, y, e, 2, c);
        else if (e < 0)
            cv_rect(m + e, y, -e, 2, c);
        cv_rect(m + e - 1, y, 2, 2, C_WHITE);
    }
}
/* (review of 1.0.15, Ben 4 Dec 2026: "red REC bar") the message bar is red, the record colour, while it says the voice records */
static int msg_rec(void)
{
    return (song.rec || sr_on) && ui.msg[0] == 'R' && ui.msg[1] == 'E' && ui.msg[2] == 'C';
}
/* one column: the label (inverted when hot), the bar, the value (frame 1 inverted: locked; 2 boxed: a map set), the hot
 * underline, the mapped mark */
static void dial_col(int32_t x0, const char *lab, uint16_t lc, uint32_t hot, uint32_t kind, int32_t v, uint16_t bc,
                     const char *val, uint16_t vc, uint32_t frame, uint32_t mark)
{
    int32_t vx = x0 + DIAL_VX, vw = dial_w(val);
    if (hot) {
        cv_rect(x0, 4, text_w(&FONT_S, lab) + 2, 16, lc);
        cv_text(x0 + 1, 4, &FONT_S, lab, C_BLACK);
    } else {
        cv_text(x0 + 1, 4, &FONT_S, lab, lc);
    }
    dial_bar(x0, DIAL_BAR_Y, kind, v, bc, TE_G2);
    dial_over += dial_wide(val);
    if (frame == 1u) {                                  /* locked on the trig held: inverted (the Rytm's way) */
        cv_rect(vx - 3, DIAL_VAL_Y + 1, vw + 6, 26, vc);
        dial_value(vx, DIAL_VAL_Y, val, C_BLACK);
    } else {
        if (frame == 2u)
            op_box(vx - 3, DIAL_VAL_Y + 1, vw + 6, 26, vc);
        dial_value(vx, DIAL_VAL_Y, val, vc);
    }
    if (hot)
        cv_rect(vx, DIAL_VAL_Y + 28, vw, 2, lc);
    if (mark) {                                         /* (wave 11) mapped: a small wave, the voice's, at the column's right */
        int32_t mx = x0 + DIAL_CW - 9, my = vw <= DIAL_CW - 12 ? DIAL_VAL_Y + 18 : 8;
        if (my == 8 && text_w(&FONT_S, lab) > DIAL_CW - 12)
            return;
        cv_rect(mx, my + 2, 2, 2, bc), cv_rect(mx + 2, my, 2, 2, bc), cv_rect(mx + 4, my + 2, 2, 2, bc);
        cv_rect(mx + 6, my + 4, 2, 2, bc), cv_rect(mx + 8, my + 2, 1, 2, bc);
    }
}
/* the 27 keys as a piano (CHROMATIC's; review V8: ARP > KEY's too): white 15 px, black over them; the keys in on lit in col,
 * the unlit white ones grey; a dot on the keys in dot (CHROMATIC: the sound's own pitch; KEY: the root) */
static void piano_draw(int32_t y0, int32_t wh, int32_t bh, uint32_t on, uint32_t dot, uint16_t col, uint16_t off)
{
    static const int8_t W[12] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6};
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (W[k % 12u] >= 0) {
            int32_t x = ((int32_t)(k / 12u) * 7 + W[k % 12u]) * 15;
            uint32_t o = (on >> k) & 1u;
            cv_rect(x + 1, y0, 13, wh, o ? col : off);
            if ((dot >> k) & 1u)
                te_disc(x + 7, y0 + wh - 6, 2, o ? C_BLACK : col);
        }
    for (k = 0; k < 27u; k++)
        if (W[k % 12u] < 0) {
            int32_t x = ((int32_t)(k / 12u) * 7 + W[(k - 1u) % 12u]) * 15 + 10;
            uint32_t o = (on >> k) & 1u;
            cv_rect(x, y0, 10, bh, o ? col : C_BLACK);
            op_box(x, y0, 10, bh, off);
            if ((dot >> k) & 1u)
                te_disc(x + 5, y0 + bh - 5, 2, o ? C_BLACK : col);
        }
}
/* (the screen's cues, 5 Dec 2026) the four knob cues, y 136..211 (ui_cue.c cue_knob_col); the knob being turned passes its name
 * and value to the stage, which shows it big (stage_touch). dim bits 0..3: a knob that does nothing now (grey); bits 4..7: a
 * shared value on a voice's page (white-grey). A message goes to the stage (ui_cue.c stage_message) */
static void op_dials(const char *const lab[4], const char *const val[4], const int32_t ratio[4], uint32_t locked,
                     uint32_t dim, uint16_t col, uint32_t sig, uint32_t *cache)
{
    uint32_t k;
    if (dial_tint)
        col = (uint16_t)(dial_tint[0] ^ dial_tint[1] * 3u ^ dial_tint[2] * 5u ^ dial_tint[3] * 7u);
    if (ui.hot_t && ui.hot_col < 4u && lab[ui.hot_col][0]) {   /* the knob turned: its detail in the stage */
        k = ui.hot_col;
        stage_touch(lab[k], val[k], ratio[k], (dim >> (4u + k)) & 1u ? G_4 : dial_tint ? dial_tint[k] : col, ui.hot_t == 40u);
    }
    sig = studio_hash(sig + locked * 97u + dim * 7u + col * 131u + dial_mark * 40503u, "");
    for (k = 0; k < 4u; k++) {
        sig = studio_hash(sig * 7u + (uint32_t)ratio[k] + (ui.hot_t && ui.hot_col == k) * 5003u, lab[k]);
        sig = studio_hash(sig, val[k]);
    }
    if (!ui.force && sig == *cache)
        return;
    *cache = sig;
    cv_begin(240, dials_y + CUE_KNOB_H > 240u ? 240u - dials_y : CUE_KNOB_H, C_BLACK);   /* (PERFORM's lower: no bars) */
    for (k = 0; k < 4u; k++) {
        uint32_t hot = ui.hot_t && ui.hot_col == k;
        uint16_t c = (dim >> (4u + k)) & 1u ? TE_G4 : dial_tint ? dial_tint[k] : col;
        if (!lab[k][0])
            continue;
        cue_knob_col(60 * (int32_t)k, lab[k], val[k], ratio[k], cue_fill(c) == G_4 ? G_4 : c, hot, (locked >> k) & 1u,
                     (dim >> k) & 1u, (dial_mark >> k) & 1u);
    }
    cv_blit(0, dials_y);
}
static void drum_dials(const char *const lab[4], const char *const val[4], const int32_t ratio[4], uint32_t locked,
                       uint32_t dim, uint32_t sig, uint32_t *cache)
{
    op_dials(lab, val, ratio, locked, dim, TE_DRUM, sig, cache);
}
/* a value made to fit its column (56 px: seven letters of the tall face at most) */
static void dval_fit(char *b)
{
    while (str_len(b) > 7u)
        b[str_len(b) - 1u] = 0;
}

/* (wave 12, Ben 23 Nov 13:35: "I don't need to see the sequence on screen, it's shown on my keys") a picture of the selected
 * slot's sound, in the synth pages' language: its level over time (filled, the drums' teal; a noise layer of its own in
 * grey), its pitch sweep (a white line from the top, the drop in semitones). Worked out from the sound's values (the
 * machines' envelope laws, approximately for HEX), not rendered: no RAM, a few hundred operations. (Review 26 Nov, U3, Ben's
 * picker "Each page its own picture": the time across is scaled to the sound, the shortest of 125 MS, 250 MS, 500 MS, 1 S
 * and 2 S it fits in, named at the top right; four marks a quarter of it each) */
#define SP_W 232
static const uint16_t SP_SPAN[5] = {125, 250, 500, 1000, 2000};
static uint32_t snd_len_ms(const dslot_t *sl)           /* how long the sound lasts (to 1 % of its level), 2000 at most */
{
    if (sl->mach & 1u) {
        const dsnd_t *d = (const dsnd_t *)sl->snd;
        uint32_t ka = ds_k32(d->decay), kn = ds_k32(d->ndec), b, nb = (uint32_t)FS * 2u / CTL;
        uint32_t hold = ds_blocks(d->hold), nhold = ds_blocks(d->nhold);
        int32_t a = d->wave ? (int32_t)d->tlev * 258 : 0, z = (d->src & 15u) ? (int32_t)d->nlev * 258 : 0;
        for (b = 0; b < nb && (a > 327 || z > 327 || hold || nhold); b++) {
            if (hold) hold--; else a = (int32_t)(((uint32_t)a * ka) >> 16);
            if (nhold) nhold--; else z = (int32_t)(((uint32_t)z * kn) >> 16);
        }
        return b * 1000u / ((uint32_t)FS / CTL);
    } else {
        const hex_snd_t *d = (const hex_snd_t *)sl->snd;
        uint32_t ms = (uint32_t)(12 * (int32_t)d->dec + 2 * (int32_t)d->dec * (int32_t)d->dec / 10 + 10) + d->atk / 2u;
        return ms < 2000u ? ms : 2000u;
    }
}
static uint32_t snd_span_ms(const dslot_t *sl)          /* the picture's span: the shortest of SP_SPAN the sound fits in */
{
    uint32_t len = snd_len_ms(sl), i;
    for (i = 0; i < 4u && SP_SPAN[i] < len + len / 8u; i++)
        ;
    return SP_SPAN[i];
}
static void snd_picture(const dslot_t *sl, int32_t x0, int32_t y0, int32_t h, int32_t pw)   /* (pw: its width, SP_W at most) */
{
    int32_t c, amp[SP_W / 2], nz[SP_W / 2], pit[SP_W / 2];
    uint32_t n = (uint32_t)pw / 2u, i, span = snd_span_ms(sl);
    if (sl->mach & 1u) {                               /* CLASSIC: hold, then DECAY_K a sample (ds_k32 a block); the noise
                                                        * its own; the pitch BEND semitones falling at BTIME */
        const dsnd_t *d = (const dsnd_t *)sl->snd;
        uint32_t ka = ds_k32(d->decay), kn = ds_k32(d->ndec), kp = ds_k32(d->btime), b, done = 0;
        uint32_t total = (uint32_t)FS / CTL * span / 1000u; /* (the blocks across: 44100 / 32 x 2000 / 1000, 32 bits) */
        int32_t a = d->wave ? (int32_t)d->tlev * 258 : 0, z = (d->src & 15u) ? (int32_t)d->nlev * 258 : 0, pe = 32767;
        uint32_t hold = ds_blocks(d->hold), nhold = ds_blocks(d->nhold);
        for (i = 0; i < n; i++) {
            uint32_t to = (i + 1u) * total / n;         /* (constant divisor n) */
            amp[i] = a, nz[i] = z, pit[i] = d->bend ? (pe * (int32_t)d->bend) >> 15 : 0;
            for (b = done; b < to; b++) {
                if (hold) hold--; else a = (int32_t)(((uint32_t)a * ka) >> 16);
                if (nhold) nhold--; else z = (int32_t)(((uint32_t)z * kn) >> 16);
                pe = (int32_t)(((uint32_t)pe * kp) >> 16);
            }
            done = to;
        }
    } else {                                           /* HEX (the LXR's laws, from its own tables' marks, hex_drums.c):
                                                        * DEC 5 ~60 ms .. 60 ~1.3 s to silence; PAMT 20 ~10 semitones; PDEC
                                                        * 10 ~13 ms */
        const hex_snd_t *d = (const hex_snd_t *)sl->snd;
        int32_t ms_dec = 12 * (int32_t)d->dec + 2 * (int32_t)d->dec * (int32_t)d->dec / 10 + 10;
        int32_t ms_atk = (int32_t)d->atk / 2, semis = (int32_t)d->pamt * 6 / 10, ms_p = (int32_t)d->pdec * 17 / 10 + 2;
        int32_t lv = (int32_t)d->level * 258;
        for (i = 0; i < n; i++) {
            int32_t t = (int32_t)(i * span / n), e;     /* (ms; constant divisor n) */
            e = t < ms_atk ? lv * t / (ms_atk ? ms_atk : 1) : t - ms_atk >= ms_dec ? 0
                : lv - lv * (t - ms_atk) / ms_dec;   /* (32766 x 2000: 32 bits; ms_dec > 0) */
            e = e * e / (lv ? lv : 1);                   /* (a curve: the LXR's fall is exponential-ish; 32766^2 < 2^31) */
            amp[i] = e, nz[i] = 0;
            pit[i] = d->model <= HM_CLAP && semis ? semis * 64 / (64 + t * 64 / ms_p) : 0;
        }
    }
    op_box(x0 - 1, y0 - 1, pw + 2, h + 2, TE_G1);
    for (c = 1; c < 4; c++)                            /* a quarter of the span a mark (the span itself: its word is gone, the
                                                        * screen's cues) */
        cv_rect(x0 + c * pw / 4, y0, 1, h, TE_G1);
    for (i = 0; i < n; i++) {
        int32_t ha = amp[i] * h / 32767, hn = nz[i] * h / 32767, x = x0 + (int32_t)i * 2;
        if (hn > 0)
            cv_rect(x, y0 + h - (hn > h ? h : hn), 2, hn > h ? h : hn, TE_G2);
        if (ha > 0)
            cv_rect(x, y0 + h - (ha > h ? h : ha), 2, ha > h ? h : ha, TE_MID[3]);
        if (pit[i] > 0) {
            int32_t py = y0 + h - 1 - (pit[i] > 24 ? 24 : pit[i]) * (h - 2) / 24;
            cv_rect(x, py, 2, 1, C_WHITE);
        }
    }
}
static uint32_t snd_pic_sig(const dslot_t *sl)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < 22u; i++)
        h = (h ^ sl->snd[i]) * 16777619u;
    return h ^ sl->mach;
}

/* (28 Nov 2026) the page tiles drawn, black keys 1 to 4 live (ui_grid.c sg_page_pick): the GRID's steps on the keys (not the
 * STUTTER lane, STEP REC, SEQ > A-D's patterns); on the drum screen also not CHROMATIC or MUTE, the FX tab's kit pages, the
 * sound list (gone: the big list covers the screen), or with a step held (the line they share then says the step's locks) */
static int sg_pages_on(uint32_t held)                   /* (held: the drum screen's step held, as it counts) */
{
    if (!kb_grid || stl_shown() || sr_on || !on_drum_page())
        return 0;
    if (song.sel != TRK_DRUM)
        return syn_tab || syn_hcur() != TH_AD || sg_held;
    return drum_keys == DK_PLAY && (drum_pg || dpg_half() != TH_AD) && !dpg_bus() && !held;
}
static int sg_pages_live(void) { return sg_pages_on(sg_held); }
/* the page tiles' lights (ui_lights.c page_n): as drawn, and on the drum screen through a step key's tap too (Ben, 26 Nov 2026,
 * 19:40, picker "Only after 0.4 s held": a tap changes only that key's light), until the step's hints show (ui.step_vis) */
static int sg_pages_lit(void) { return sg_pages_on(ui.step_vis & 1u ? sg_held : 0u); }
static void drum_page_tiles(void)                      /* (band 2, its first line's right end: four tiles, 20 x 12) */
{
    uint32_t j, len = trk_len(TDRUM), pages = sg_npages(TDRUM);
    for (j = 0; j < pages && j < 4u; j++) {
        int32_t x = 150 + (int32_t)j * 22;
        char lb[2] = {(char)('1' + j), 0};
        cv_rect(x, 1, 20, 12, j == sg_page() ? TE_DRUM : TE_G1);
        te_text_c(x + 10, -1, lb, j == sg_page() ? C_BLACK : TE_G4);
        if (song.playing && TDRUM->seq_idx % len / 16u == j)
            cv_rect(x, 14, 20, 2, C_WHITE);
    }
}
/* (the screen's cues) the drum stage's pieces: the 4 x 4 large (a hit white, a sound with trigs teal, the rest dark; the selected
 * one framed white; muted a yellow bar, soloed ice-blue), the held step big */
static void drum_map_big(int32_t x0, int32_t y0)
{
    uint32_t i, len = trk_len(TDRUM);
    for (i = 0; i < DRUM_LANES; i++) {
        uint32_t l = DRUM_GRID[i], j, has = 0;
        int32_t x = x0 + (int32_t)(i % 4u) * 24, y = y0 + (int32_t)(i / 4u) * 24;
        for (j = 0; j < len && !has; j++)
            has = dt_has(j, l);
        if (pad_lit[l])
            cv_rect(x, y, 20, 20, C_WHITE);
        else if (has)
            cv_rect(x, y, 20, 20, TE_DRUM);
        else
            cv_rect(x, y, 20, 20, TE_G1), op_box(x, y, 20, 20, TE_G2);
        if ((drum_mute >> l) & 1u)
            cv_rect(x + 2, y + 15, 16, 3, TE_MUTE);
        else if ((drum_solo >> l) & 1u)
            cv_rect(x + 2, y + 15, 16, 3, TE_SOLO);
        if (l == drum_lane && !drum_map_nosel)
            op_box(x - 3, y - 3, 26, 26, C_WHITE), op_box(x - 2, y - 2, 24, 24, C_WHITE);
    }
}
static uint8_t dhv_lane, dhv_step, dhv_bank;            /* (the held view's step, kept for its last 1.2 s) */
static void dpic_filter_in(uint32_t l);                 /* (ui_synth.c) */
static void dpic_lfo_in(uint32_t l);
static void dpic_kit_filter(void);
static void drum_held_view(void)
{
    uint32_t j, on = 0, len = trk_len(TDRUM);
    char n[4];
    for (j = 0; j < 16u; j++)
        if (dhv_bank * 16u + j < len && dt_has(dhv_bank * 16u + j, dhv_lane))
            on |= 1u << j;
    cv_text(8, 4, &FONT_L, LANE_NAME[dhv_lane & 15u], TE_DRUM);
    cv_text(8, 36, &FONT_L, "STEP", G_5);
    fmt_int(n, dhv_step + 1);
    cv_text(234 - text_w(&FONT_XL, n), 4, &FONT_XL, n, C_WHITE);
    cue_step_row(78, on, (int32_t)(dhv_step % 16u), TE_DRUM);
}
/* the drum screen (the GRID, chromatic mode): header, name, map, the sound (wave 12: no step row), tabs, dials, strip */
static void drum_main_draw(void)
{
    static uint32_t head, sa, sb, sc, foot, bar;
    uint32_t l = drum_lane & 15u, len = trk_len(TDRUM), bank = sg_page(), model = drum_model(), i, sig;
    int32_t first = sg_held ? sg_first() : -1;
    int chrom = drum_keys == DK_CHROM;
    char sub[28], info[32];
    (void)sub, (void)info, (void)model, (void)i, (void)sa;
    if (map_lyr && map_vis) {                           /* (wave 12) HOLD LFO: MAP LFO in the band (OCT-: off) */
        map_chip(map_lyr);
        hdr_mchip = 0;
        cue_band("MAP LFO", TE_DRUM, 0, 0, cue_pm(), 0, &head);
    } else if (sg_pages_live()) {                       /* (the screen's cues) the page tiles: the dots are the pages of
                                                         * steps the black keys pick, -/+ step them */
        uint32_t k, n, c = nav_cat(&k, &n);
        cue_chip_state();
        cue_dot_play = (int8_t)(song.playing ? (int32_t)(TDRUM->seq_idx % len / 16u) : -1);
        cue_band(c < CT_N && CUE_NAME[c] ? CUE_NAME[c] : "", TE_DRUM, sg_npages(TDRUM), sg_page(), cue_pm(), 0, &head);
        cue_chip = 0, cue_dot_play = -1;
    } else {
        cue_page_band(TE_DRUM, dpg_kit() ? "KIT" : 0, &head);
    }
    cue_strip(TE_DRUM, &sc);
    sg_pages_mark();
    /* (the screen's cues) the stage: a step held, it big (its sound, STEP 5, the page's 16); A-D the four tiles; CHROMATIC the
     * keys; else the 16 sounds as the Rytm's 4 x 4 at the right (the selected one framed white, a hit white) and at the left the
     * art, or the page's picture where it says something (AMP the sound's level over time, FLTR its filter, LFO its wave, the
     * kit's filter), the sound's name in a black chip under it */
    if (first >= 0) {
        dhv_lane = (uint8_t)l, dhv_step = (uint8_t)first, dhv_bank = (uint8_t)bank;
        stage_hold(drum_held_view, (uint32_t)first * 977u + l * 31u + drum_trig_sig(l, bank) + bank);
    }
    {
        uint32_t pic = 0, half = dpg_half(), tiles = !drum_pg && half == TH_AD && first < 0;
        if (chrom || tiles)
            pic = 2;
        else if (!dpg_bus() && !dpg_sends() && !dpg_kit() && drum_pg >= 2u && drum_pg <= 4u)
            pic = 1;                                    /* FLTR, AMP, LFO */
        else if (dpg_bus() && half >= 3u)
            pic = 1;                                    /* the kit's FILTER */
        sig = drum_map_sig() * 7u + l * 131u + (uint32_t)dpg_kit() * 977u + ((drum_mute >> l) & 1u) * 3u + ((drum_solo >> l) & 1u) * 5u;
        if (pic == 1u)
            sig += snd_pic_sig(&pkit.s[l]) + dpic_sig(l) + (uint32_t)TDRUM->p[P_TFLT] * 31u + drum_pg * 7919u;
        else if (pic == 2u)
            sig += chrom ? fm1_in.notes * 7u + 3u + drum_chr_oct * 11u : patt_tiles_sig() * 40503u;
        sig += drum_pg * 104729u + half * 7u;
        if (stage_open(pic ? STG_PIC : STG_ART, sig)) {
            if (chrom) {
                piano_draw(4, 56, 34, fm1_in.notes, 1u << CHR_KEY0, TE_DRUM, TE_G3);
                cv_text(8, 66, &FONT_L, LANE_NAME[l], TE_DRUM);
            } else if (tiles) {
                patt_tiles(TE_DRUM);
            } else {
                if (pic == 1u) {                        /* the picture instead of the art, at the left */
                    cv_rect(0, 0, 128, CUE_STAGE_H, C_BLACK);
                    sp_l = 6, sp_r = 122, sp_t = 6, sp_b = 60;
                    if (drum_pg == 3u)
                        snd_picture(&pkit.s[l], 4, 6, 56, 120);
                    else if (drum_pg == 2u)
                        dpic_filter_in(l);
                    else if (drum_pg == 4u)
                        dpic_lfo_in(l);
                    else
                        dpic_kit_filter();
                    sp_l = 8, sp_r = 232, sp_t = 40, sp_b = 114;
                }
                cv_rect(128, 0, 112, CUE_STAGE_H, C_BLACK);
                drum_map_nosel = (uint8_t)dpg_kit();
                drum_map_big(142, 5);
                drum_map_nosel = 0;
                {   /* the name: the 4x face where it fits in four letters, else the 2x; yellow muted, ice-blue soloed */
                    const char *nm = dpg_kit() ? "KIT" : LANE_NAME[l];
                    uint16_t nc = dpg_kit() ? TE_DRUM : (drum_mute >> l) & 1u ? TE_MUTE : (drum_solo >> l) & 1u ? TE_SOLO : TE_DRUM;
                    if (str_len(nm) <= 3u) {
                        cv_rect(0, 30, text_w(&FONT_XL, nm) + 10, 70, C_BLACK);
                        cv_text(4, 34, &FONT_XL, nm, nc);
                    } else {
                        char b[9];
                        str_cpy(b, nm, sizeof b);
                        while (text_w(&FONT_L, b) > 116)
                            b[str_len(b) - 1u] = 0;
                        cv_rect(0, CUE_STAGE_H - 36, text_w(&FONT_L, b) + 12, 36, C_BLACK);
                        cv_text(6, CUE_STAGE_H - 34, &FONT_L, b, nc);
                    }
                }
            }
            stage_close();
        }
    }
    if (map_lyr && map_vis) {
        dmap_dials(&foot);
        op_trackbar(&bar);
        return;
    }
    /* the dials */
    {
        static char v[4][12];
        const char *lab[4] = {"", "", "", ""}, *val[4] = {v[0], v[1], v[2], v[3]}, *u;
        int32_t ratio[4] = {-1, -1, -1, -1};
        uint32_t k, locked = 0, dim = 0;
        for (k = 0; k < 4u; k++)
            v[k][0] = 0;
        if (dpg_bus()) {                                /* (wave 8) the FX tab: the drum voice's own pages; a trig held, the
                                                         * values locked on its step (its sends: not lockable, grey) */
            const page_t *pg = &PAGES[dbus_page(dpg_half())];
            for (k = 0; k < 4u; k++) {
                uint32_t id = pg->id[k];
                int16_t *hv;
                const param_desc_t *d = page_desc(pg, k, &hv);
                int32_t x = -1, vv;
                if (!hv || id == 0xFFu || dkit_dead(pg, k, d))
                    continue;                           /* (an empty INSERT's values: not shown, as a synth's empty slot) */
                lab[k] = d->label;
                if (pg->scope == SC_TRACK && first >= 0)
                    x = lock_find(TDRUM, (uint32_t)first, id, 0);
                vv = x >= 0 ? TDRUM->lock[x].val : *hv;
                locked |= (uint32_t)(x >= 0) << k;
                if (pg->scope != SC_TRACK && first >= 0)
                    dim |= 1u << k;
                param_format(d, vv, v[k], &u);
                dval_fit(v[k]);
                ratio[k] = (vv - d->min) * 1000 / (d->max > d->min ? d->max - d->min : 1);
            }
        } else if (!drum_pg && dpg_half() >= TH_PATT) { /* (wave 9) PATTERN: GATE (--) DIV SWING STEPS (wave 10: SHIFT, A-D) */
            patt_vals(TDRUM, dpg_half() - TH_PATT, lab, v, ratio, &dim);
        } else if (!drum_pg) {                          /* TRIG: the held trig's own values (nothing held: VEL for new) */
            static const char *const TL[8] = {"VEL", "RETRIG", "NUDGE", "COND", "CHANCE", "LENGTH", "CURVE", "NOTE"};
            uint32_t h = dpg_half();
            int xi = first >= 0 ? dt_x((uint32_t)first, l) : -1;
            dtx_t c;
            memset(&c, 0, sizeof c);
            c.prob = DT_PROB_DEF;
            c.rlen = DT_RLEN_DEF;
            if (xi >= 0)
                c = dpat.x[xi];
            for (k = 0; k < 4u; k++) {
                uint32_t sl = DT_SLOT[(h * 4u + k) & 7u];
                lab[k] = TL[sl];
                if (first < 0 && h == 1u && k == 0u) {  /* TRIG 2/2, nothing held: the drums' SPICE (spice.c) */
                    lab[k] = "SPICE";
                    fmt_int(v[k], drum_spice);
                    str_cpy(v[k] + str_len(v[k]), "%", 2);
                    ratio[k] = drum_spice * 10;
                    continue;
                }
                if (first < 0 && sl) {                  /* (nothing held: only VEL, KNOB 3, the new hits') */
                    str_cpy(v[k], "--", 4);
                    dim |= 1u << k;
                    continue;
                }
                switch (sl) {
                case 0: { uint32_t vel = first >= 0 ? dt_vel((uint32_t)first, l) : drum_newvel;
                          fmt_int(v[k], (int32_t)vel); ratio[k] = (int32_t)vel * 1000 / 127; break; }
                case 1: str_cpy(v[k], SG_RATE[c.rrate % 18u], 6); ratio[k] = c.rrate * 1000 / 17; break;
                case 2: fmt_int(v[k], c.micro); if (c.micro > 0) { v[k][0] = '+'; fmt_int(v[k] + 1, c.micro); }
                        ratio[k] = (c.micro + 32) * 1000 / 63; break;
                case 3: str_cpy(v[k], SG_COND[c.cond & 3u], 6); ratio[k] = c.cond * 333; break;
                case 4: fmt_int(v[k], c.prob); str_cpy(v[k] + str_len(v[k]), "%", 2); ratio[k] = c.prob * 10;
                        dim |= (uint32_t)(c.cond != FC_CHANCE) << k; break;
                case 5: sg_rlen_str(v[k], c.rlen); ratio[k] = c.rlen ? c.rlen * 1000 / 255 : 1000;
                        dim |= (uint32_t)(!c.rrate) << k; break;
                case 6: fmt_int(v[k], c.rfade); ratio[k] = (c.rfade + 128) * 1000 / 255;
                        dim |= (uint32_t)(!c.rrate || !c.rlen) << k; break;
                default: {
                    int lk = dt_lk((uint32_t)first, l, DSP_NOTE);
                    int32_t nv = lk >= 0 ? lk_val(DSP_NOTE, dpat.lk[lk].val) : 0;
                    param_format(&DNOTE_DESC, nv, v[k], &u);
                    locked |= (uint32_t)(lk >= 0) << k;
                    ratio[k] = (nv + 48) * 1000 / 96;
                    break;
                }
                }
                dval_fit(v[k]);
            }
        } else {                                        /* a sound page: the sound's values, a held trig's locks inverted */
            for (k = 0; k < 4u; k++) {
                uint32_t id = dpg_id(k);
                const param_desc_t *d = id != 0xFFu ? dsp_desc(model, lane_snd(l), id) : 0;
                int32_t vv;
                int lk = -1;
                if (!d)
                    continue;
                lab[k] = d->label;
                vv = snd_val(l, id);
                if (first >= 0 && (lk = dt_lk((uint32_t)first, l, id)) >= 0)
                    vv = lk_val(id, dpat.lk[lk].val);
                locked |= (uint32_t)(lk >= 0) << k;
                dsp_format(id, d, vv, v[k], &u);
                dval_fit(v[k]);
                ratio[k] = (vv - d->min) * 1000 / (d->max > d->min ? d->max - d->min : 1);
                if (id == DSP_MODEL && first >= 0)
                    dim |= 1u << k;                     /* (not lockable: grey with a trig held) */
            }
        }
        dial_mark = (uint8_t)(dpg_snd() ? dmap_marks() : 0u);   /* (wave 12: the knob the LFO moves) */
        drum_dials(lab, val, ratio, locked, dim, drum_pg * 977u + dpg_half() * 31u + pkit_gen, &foot);
        dial_mark = 0;
    }
    op_trackbar(&bar);
}

/* MUTE mode (the mock "drum mute"): the 16 sounds as tiles, a muted one dark with a yellow M (a soloed one an ice-blue S),
 * the keys' jobs, the selected sound's trigs */
static void drum_mute_draw(void)                        /* (the screen's cues) the band: MUTE; the stage: the 16 sounds in the drum
                                                         * grid, their names in the tall face (muted yellow, soloed ice blue, the
                                                         * selected one teal, a hit mid teal); the knob zone: the selected sound
                                                         * large and its 16 steps */
{
    static uint32_t head, strip, sb, bar;
    uint32_t p, sig = drum_map_sig() * 7u + drum_trig_sig(drum_lane & 15u, sg_page());
    cue_band("MUTE", TE_DRUM, 0, 0, 0, 0, &head);
    cue_strip(TE_DRUM, &strip);
    if (stage_open(STG_PIC, sig)) {
        for (p = 0; p < DRUM_LANES; p++) {
            uint32_t l = DRUM_GRID[p];
            int32_t x = 2 + (int32_t)(p % 4u) * 60, y = (int32_t)(p / 4u) * 25;
            uint32_t m = (drum_mute >> l) & 1u, so = (drum_solo >> l) & 1u, sel = l == drum_lane, lit = pad_lit[l] != 0;
            char nm[8];
            te_upper(nm, LANE_SHORT[l], sizeof nm);
            if (m || so)
                cv_rect(x, y, 56, 24, m ? TE_MUTE : TE_SOLO);
            else if (sel || lit)
                cv_rect(x, y, 56, 24, sel ? TE_DRUM : TE_MID[3]);
            else
                op_box(x, y, 56, 24, TE_DRUM);
            cv_text_tall(x + 28 - (int32_t)str_len(nm) * 4, y - 5, nm, m || so || sel || lit ? C_BLACK : TE_DRUM);
        }
        stage_close();
    }
    if (ui.force || sig != sb) {
        uint32_t j, on = 0, l = drum_lane & 15u, len = trk_len(TDRUM), bank = sg_page();
        sb = sig;
        for (j = 0; j < 16u; j++)
            if (bank * 16u + j < len && dt_has(bank * 16u + j, l))
                on |= 1u << j;
        cv_begin(240, CUE_KNOB_H, C_BLACK);
        cv_text(8, 0, &FONT_L, LANE_NAME[l], (drum_mute >> l) & 1u ? TE_MUTE : TE_DRUM);
        cue_step_row(44, on, -1, TE_DRUM);
        cv_blit(0, CUE_KNOB_Y);
    }
    op_trackbar(&bar);
}

/* ---- input (the drum track on the drum screen; the synth GRID's and the STUTTER lane's: ui_studio.c) */
static void drum_keys_fix(void)                         /* once a frame: the modes are the drum screen's */
{
    if (drum_keys != DK_PLAY && (!on_drum_page() || song.sel != TRK_DRUM || stl_shown()))
        drum_keys = DK_PLAY;
    if (!sg_held)
        dk_touch = 0xFF;
    if (dlk_full) {
        dlk_full = 0;
        ui_message("SOUND LOCKS FULL: 128");
    }
}
static void drum_grid_input(uint32_t pressed)
{
    uint32_t k, ob = 1u << panel.btn[B_OCTDN], pb = 1u << panel.btn[B_OCTUP];
    int32_t s;
    if (drum_keys == DK_CHROM) {                        /* (wave 10) chromatic: -/+ the sound before / after (its octave: a
                                                         * double tap, ui_input.c pm_input) */
        if (pressed & (ob | pb)) {                      /* (the drum grid: in key order, stopping at either end) */
            drum_lane = (uint8_t)lane_step(drum_lane, (pressed & pb) ? 1 : -1, 0);
            ui.force = 1;
        }
    } else if (drum_keys == DK_PLAY && (pressed & (ob | pb))) {
        uint32_t up = (pressed & pb) != 0u, pages = (trk_len(TDRUM) + 15u) / 16u, pg;
        if (sg_held) {
            drum_held_oct(up);
        } else if (!drum_pg && dpg_half() == TH_AD) {   /* (wave 10) SEQ > A-D: the pattern before / after */
            ad_tap(up);                                 /* (stopped: once no second tap came, ui_input.c) */
        } else if (up && sg_page() + 1u == pages && pages < 4u) {
            sg_page_add(TDRUM);
        } else {                                        /* (picked: it stays in view, ui_grid.c sg_page_pick) */
            pg = (sg_page() + (up ? 1u : pages - 1u)) % pages;
            sg_page_pick(pg);
        }
    }
    if ((s = panel_enc(EN_SELECT)) != 0)                /* (wave 9) SELECT: the sound (ui_sel.c) */
        sel_turn(s);
    if ((s = panel_enc(EN_PRESET)) != 0 && !sg_held)   /* (wave 12, Ben: "sounds on the drum screen") the slot's sound */
        snd_browse(s);
    if (sg_held)
        (void)panel_enc(EN_ALGO);
    for (k = 0; k < 4u; k++) {
        uint32_t id;
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        ui.hot_col = (uint8_t)k;
        ui.hot_t = 40;
        if (dpg_bus()) {                                /* (wave 8) the FX tab: the drum voice's own pages */
            const page_t *pg = &PAGES[dbus_page(dpg_half())];
            int16_t *hv;
            const param_desc_t *d = pg->id[k] != 0xFFu ? page_desc(pg, k, &hv) : 0;
            if (dkit_dead(pg, k, d))                    /* (an empty INSERT: its values do nothing, are not lockable: as a
                                                         * synth voice's empty slot) */
                continue;
            if (sg_held && pg->scope != SC_TRACK)
                ui_message("NOT LOCKABLE");
            else if (sg_held)
                sg_lock_turn(pg->id[k], s, EN_K1 + k);
            else
                edit_param_pg(pg, k, s);
        } else if (!drum_pg && dpg_half() >= TH_PATT) { /* (wave 9) PATTERN: the pattern's settings */
            if (sg_held)
                ui_message("NOT LOCKABLE");
            else
                patt_turn(TDRUM, dpg_half() - TH_PATT, k, s);
        } else if (!drum_pg) {
            if (sg_held)
                drum_trig_turn(k, s);
            else if (!k && dpg_half() == 1u)            /* TRIG 2/2: SPICE, 0..100 % (spice.c) */
                drum_spice = (uint8_t)clamp(drum_spice + accel(EN_K1, s, 100), 0, 100);
            else if (k == 2u && dpg_half() == 0u)       /* (review of 1.0.15: VEL on KNOB 3, as the synth's) */
                drum_newvel = (uint8_t)clamp(drum_newvel + accel(EN_K3, s, 126), 1, 127);
            else
                ui_message("HOLD A STEP");             /* (wave 7: a key is a step) */
        } else if ((id = dpg_id(k)) != 0xFFu) {
            if (sg_held)
                drum_lock_turn(id, s, EN_K1 + k);
            else
                drum_param_turn(id, s, EN_K1 + k);
        }
    }
}
