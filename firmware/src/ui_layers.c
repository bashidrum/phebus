/* SPDX-License-Identifier: GPL-3.0-only */
/* LAYERS: hold a button, touch a key or a knob (or turn PRESETS). While the button is held the screen shows what the keys,
 * KNOB 1..4, OCT- / OCT+ and PRESETS do now; tapped (pressed and let go without touching anything) the button opens its
 * categories. (Wave 10, Ben 23 Nov 2026: "every control has ONE idea") each hold is its button's idea, a shortcut or a
 * performance layer, never the only way:
 *   FX    PERFORM: the keys are pads; knobs: the last pad's; OCT+ latch, OCT- latches off; PRESETS: FX MIX (ui_perf.c)
 *   SEQ   RHYTHM: the white keys ROLL (drums: RETRIG); black keys F#3..C#4 play pattern A..D, D#4 the fill bar (drawn
 *         in the strip); PLAY: FILL while held, OCT+ with it latches; knobs: RATE SHIFT GATE STEPS (review U6; STEPS in bars); OCT-
 *         clears the voice's steps (at once; SAVE + OCT- undoes it; on FX's STUT the lane's pads), OCT+ doubles; PRESETS: SWING
 *   ARP   NOTES: OCT- / OCT+ transpose the voice's pattern a semitone; PRESETS: TRANSP (KEY 2's TRANS)
 *   GLO   the MIXER (wave 13: one map): the white keys the 16 drum sounds, F#3 .. C#4 the voices; a tap mutes, OCT+ held with
 *         a key solos, OCT- clears; SEL the pans; PRESETS: TEMPO
 *   SAVE  keys 1..4 store the playing state into A..D; OCT- undo, OCT+ redo; with a question showing, the confirm's ring
 *   EDIT  OCT- clears the voice's steps at once, again resets its sound too (one undo); PRESETS: LEVEL. ENV: PRESETS ENV LENGTH. LFO: PRESETS MOD DEPTH
 *   SEL   no layer (the PAGE button); HOME, REC: none
 * The keys' part runs in the audio ISR (seq.c layer_now); the GLO, SAVE and SEQ black keys come to the UI through seq.c
 * lk_q */
static const uint8_t LAYER_BTN[LY_COUNT] = {NB, B_FX, B_EDIT, B_ARP, B_SEQ, B_SCL, B_GLO, B_SAVE, B_ENV, B_LFO};
static const char *const LAYER_NAME[LY_COUNT] = {"", "perform", "voice", "notes", "rhythm", "", "mix", "patterns", "envelope",
                                                 "modulation"};
static const char *layer_name(uint32_t l) { return LAYER_NAME[l % LY_COUNT]; }
static void section_store(uint32_t s);                  /* project.c */
static void perf_knob(uint32_t k, int32_t s);           /* ui_perf.c (wave 6: PERFORM) */
static void section_load(uint32_t s);
#include "ui_master.c"                                  /* (wave 10) a button held + PRESETS: its pair; MASTER the volume */
static void map_chip(uint32_t l)                        /* (wave 11) mapping: PRESETS' pair of the held button, as a chip */
{
    mpair_t m;
    if (master_pair(l, &m))
        hdr_mchip = m.chip, hdr_mcol = m.col, hdr_mratio = (m.v - m.lo) * 1000 / (m.hi - m.lo);
}
/* (wave 8, Ben 22 Nov 2026: "keep them few and consistent") THE TIMES, all of them, in one place (GUIDE.md section 2):
 *   HOLD_MS        the one threshold of a press (Ben, 28 Nov 2026: "They need to agree obviously, but the feel of the button
 *                  should be a little quicker, but not so quick that it interferes with the tap behaviour"; 400 ms, Android's
 *                  long press). A layer button let go before it, nothing else touched (no knob, key, SEL or other button): a
 *                  tap (a button's pages). Held to it untouched: its layer (or hold to map's MAP view) shows AND it is kept
 *                  open: let go, it stays (LOCK). A knob, a key, PRESETS, SEL or another button used while it is held shows
 *                  it at once and makes it momentary: it goes on release. The screen never says "held" before it is
 *   HOLD_CLEAR_MS  the ring of the confirm: SAVE held this long with a question showing
 * (Ben, 26 Nov 2026, first install: "I have to give a short, sharp and decisive press, as opposed to my normal single press
 * speed". Until then a press shown after 140 ms was no tap, so a normal press of 150 to 400 ms opened the hold screen.)
 * No action waits for a second press: nothing is reached by pressing twice quickly */
#define HOLD_MS 400u                                    /* under it, untouched: a tap; from it: the layer shows, kept open */
static uint8_t mix_pan;                                 /* (PHEBUS) the mixer's knobs are the pans (wave 13: its second page, SEL
                                                         * held GLO; wave 10 had a G#3 PAN key), until it closes */

/* the ISR's view of the panel: the layers' buttons, OCT- / OCT+ */
static void layers_init(void)
{
    uint32_t l;
    for (l = LY_FX; l < LY_COUNT; l++)
        ly_bit[l] = l == LY_SEL ? 0u : 1u << panel.btn[LAYER_BTN[l]];   /* (wave 9, Ben 23 Nov 2026: SEL is the PAGE button;
                                                         * held, nothing: "Leave it unused") */
    dyn_bit[0] = 1u << panel.btn[B_OCTDN];
    dyn_bit[1] = 1u << panel.btn[B_OCTUP];
}

/* ------------------------------------------------------------ tools --- */
/* EDIT layer knobs; each a step of one undo (the layer's hold) */
static void layer_undo_mark(track_t *t)
{
    if (!ui.step_sess)
        ui.step_sess = (undo_sess += 4u) | 3u;
    undo_mark(t, ui.step_sess);
}
static void pattern_rotate(track_t *t, int32_t d)       /* every step one later (d > 0) / earlier */
{
    uint32_t len = trk_len(t), i;
    step_t keep;
    layer_undo_mark(t);
    fm1_irq_off();
    if (is_drum(t)) {                                   /* (PHEBUS wave 2) the drum trigs, their extras and locks with them */
        uint8_t kv[DRUM_LANES];
        uint32_t k, sh = d > 0 ? 1u : len - 1u;
        if (d > 0) {
            memcpy(kv, dpat.vel[len - 1u], sizeof kv);
            for (i = len - 1u; i > 0; i--)
                memcpy(dpat.vel[i], dpat.vel[i - 1u], sizeof kv);
            memcpy(dpat.vel[0], kv, sizeof kv);
        } else {
            memcpy(kv, dpat.vel[0], sizeof kv);
            for (i = 0; i + 1u < len; i++)
                memcpy(dpat.vel[i], dpat.vel[i + 1u], sizeof kv);
            memcpy(dpat.vel[len - 1u], kv, sizeof kv);
        }
        for (k = 0; k < DT_NX; k++)
            if (dpat.x[k].step < len)
                dpat.x[k].step = (uint8_t)((dpat.x[k].step + sh) % len);
        for (k = 0; k < DT_NLK; k++)
            if (dpat.lk[k].step < len)
                dpat.lk[k].step = (uint8_t)((dpat.lk[k].step + sh) % len);
        fm1_irq_on();
        return;
    }
    if (d > 0) {
        keep = t->step[len - 1u];
        for (i = len - 1u; i > 0; i--)
            t->step[i] = t->step[i - 1u];
        t->step[0] = keep;
    } else {
        keep = t->step[0];
        for (i = 0; i + 1u < len; i++)
            t->step[i] = t->step[i + 1u];
        t->step[len - 1u] = keep;
    }
    fm1_irq_on();
}
/* (wave 9, Ben 23 Nov 2026: "+oct and sequence could double it as a clone") SEQ held + OCT+ on the selected voice's pattern:
 * the steps cloned after themselves, with their locks, nudges and conditions (the drum trigs with their extras and sound
 * locks); one undo. (28 Nov 2026, Ben: "It would work if Seq + oct- cleared the pattern", "Just the selected voice") SEQ held
 * + OCT- clears the voice's steps, EDIT + OCT-'s CLEAR VOICE n (ui_input.c); halving went to KNOB 4, whole bars (seq_bars).
 * steps_used: anything in steps from .. to (a note, a tie, a drum trig, a lock, a nudge, a condition) */
static int steps_used(const track_t *t, uint32_t from, uint32_t to)
{
    uint32_t i, k;
    for (i = from; i < to && i < NSTEP; i++) {
        if (is_drum(t) ? dt_mask(i) != 0u : t->step[i].time == ST_TIE || step_on(&t->step[i]))
            return 1;
        if (t->micro[i] || step_fill(t, i))
            return 1;
        for (k = 0; k < NLOCK; k++)
            if (t->lock[k].step == i)
                return 1;
    }
    return 0;
}
/* (28 Nov 2026, Ben: "you come up with a sensible solution for halving the sequence length easily") hold SEQ's KNOB 4: the
 * length in whole bars, 16 32 48 64 (from an odd length the first click goes to the bar in the turned direction). Nothing is
 * deleted: the steps past the length stay stored and come back when it grows again, so it never asks (single steps: SEQ >
 * PATTERN's STEPS) */
static void seq_bars(track_t *t, int32_t s)
{
    uint32_t len = trk_len(t), b = s > 0 ? len / 16u + (uint32_t)s : (len + 15u) / 16u - (uint32_t)clamp(-s, 0, 4);
    uint32_t nl = (uint32_t)clamp((int32_t)b, 1, NSTEP / 16) * 16u;
    if (s > 0 ? nl > len : nl < len)
        t->p[P_SLEN] = (int16_t)nl;
}
static void seq_double(void)
{
    track_t *t = TSEL;
    uint32_t len = trk_len(t), i, k, lost = 0;
    char b[8];
    if (len * 2u > NSTEP) {
        ui_message("64 STEPS: FULL");
        return;
    }
    undo_mark(t, (undo_sess += 4u) | 3u);
    fm1_irq_off();
    for (i = 0; i < len; i++) {
        lock_del(t, len + i, P_COUNT);
        if (is_drum(t))
            lost |= (uint32_t)!dt_copy_step(i, len + i);
        else
            t->step[len + i] = t->step[i];
        t->micro[len + i] = t->micro[i];
        step_fill_set(t, len + i, step_fill(t, i));
    }
    for (k = 0; k < NLOCK; k++)                         /* (the locks: a copy each, as many as the 24 hold) */
        if (t->lock[k].step < len && !lock_set(t, t->lock[k].step + len, t->lock[k].param, t->lock[k].val))
            lost = 1;
    t->p[P_SLEN] = (int16_t)(len * 2u);
    fm1_irq_on();
    sync_reload = 1;
    if (lost) {
        work_say("DOUBLED:", " SOME LOCKS LEFT OUT", OV_SEL());
        return;
    }
    fmt_int(b, (int32_t)len * 2);
    work_say("CLONED: STEPS ", b, OV_SEL());
}
static void pattern_transpose(track_t *t, int32_t d)    /* every note a semitone up / down (synth parts) */
{
    uint32_t i, j;
    if (is_drum(t))
        return;
    layer_undo_mark(t);
    fm1_irq_off();
    for (i = 0; i < NSTEP; i++)
        for (j = 0; j < t->step[i].n && j < 4u; j++)
            t->step[i].note[j] = (uint8_t)clamp(t->step[i].note[j] + (d > 0 ? 1 : -1), 0, 127);
    fm1_irq_on();
}

/* ------------------------------------------------------- patterns --- */
/* (wave 10, Ben: "The sequence button should be in charge of patterns") play pattern w (0..3, A..D): playing, on the next bar
 * (NEXT: A); stopped, loaded (LOADED A); empty: EMPTY A. SEQ's A-D category (KNOB 1, -/+) and hold SEQ's black keys 1 to 4 */
static void patt_pick(int32_t w)
{
    char b[2] = {(char)('A' + (w & 3)), 0};
    if (w < 0 || w > 3)
        return;
    if (!((arrangement_ready() >> w) & 1u)) {
        ui_say("EMPTY ", b);
    } else if (song.playing) {
        fm1_irq_off();
        live_req = (int8_t)w;
        fm1_irq_on();
        ui_say("NEXT: ", b);
    } else {
        char p[12] = "PATTERN A";
        p[8] = b[0];
        section_load((uint32_t)w);
        work_say(p, " LOADED", OV_MIX);
    }
    ui.force = 1;
}
static int32_t patt_shown(void) { return live_req >= 0 ? live_req : live_sec; }
/* (wave 10) storing stays SAVE's (Ben's "save keeps"): hold SAVE + key 1..4 stores the playing state into A..D; over a used
 * one it asks, and SAVE is held already, so the ring fills at once (let go before: nothing) */
static void patt_store(uint32_t w)
{
    char b[2] = {(char)('A' + (w & 3u)), 0};
    if ((arrangement_ready() >> (w & 3u)) & 1u) {
        ask_set(ASK_STORE, w & 3u, Q_STORE);
    } else {
        char p[12] = "PATTERN A";
        p[8] = b[0];
        section_store(w & 3u);
        work_say(p, " STORED", OV_MIX);
    }
}
/* (wave 10, the black-key strip: Ben, "Only live when drawn") the 11 black keys, F#3 .. F#5, by their key numbers */
static int32_t black_idx(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < 11u; i++)
        if (PUNCH_BLACK[i] == k)
            return (int32_t)i;
    return -1;
}

/* ------------------------------------------------------------ keys --- */
/* a key of the layers the UI runs (seq.c lk_q): GLO the mixer, SAVE the store, SEQ's black keys */
static int combo_live(uint32_t h, uint32_t c);          /* (wave 11, ui_lights.c) */
#define HC_LY(l) (6u + (l))                             /* (ui_lights.c HC_LY0 + a layer) */
#define HC_STEPS 2u                                     /* (ui_lights.c HC_STEP: a step held) */
/* (review of 1.0.15, Ben 4 Dec 2026: "Solo in either order") the mixer key last pressed without OCT+ (it muted): -1 none, else
 * its key | its target (0..15 a drum sound, 16..19 a voice) << 8; OCT+ pressed while it is still held makes that mute a solo */
static int32_t glo_mkey = -1;
static void glo_solo_late(void)
{
    uint32_t k = (uint32_t)glo_mkey & 0xFFu, tg = (uint32_t)glo_mkey >> 8;
    if (glo_mkey < 0)
        return;
    glo_mkey = -1;
    if (!((fm1_in.notes >> k) & 1u))
        return;
    if (tg < 16u) {
        drum_mute ^= (uint16_t)(1u << tg);
        drum_solo ^= (uint16_t)(1u << tg);
    } else {
        trk[tg - 16u].p[P_MUTE] = (int16_t)!trk[tg - 16u].p[P_MUTE];
        song.solo ^= (uint8_t)(1u << (tg - 16u));
    }
    ui.force = 1;
}
static int glo_mkey_held(void) { return glo_mkey >= 0 && ((fm1_in.notes >> ((uint32_t)glo_mkey & 0xFFu)) & 1u); }
static void layer_key(uint32_t layer, uint32_t k, uint32_t down)
{
    int32_t w = punch_key(k), bi = black_idx(k);
    if (layer >= LY_COUNT) {                            /* KB_GRID: the GRID's (ui_grid.c); a layer held, only */
        if (!down)                                      /* its releases come: a step held let go */
            grid_key(k, 0);
        return;
    }
    if (!down || !combo_live(HC_LY(layer), 14u + k))    /* (wave 11: what the lights say works, works; nothing else) */
        return;
    switch (layer) {
    case LY_SEQ:                                        /* black keys 1 to 4: A to D; D#4: FILL on the next bar (again: off) */
        if (bi >= 0 && bi < 4)
            patt_pick(bi);
        else if (bi == 4) {
            fill_arm = (uint8_t)!fill_arm;
            ui_message(fill_arm ? "FILL: NEXT BAR" : "FILL BAR OFF");
        }
        return;
    case LY_SAVE:                                       /* keys 1 to 4: store into A to D */
        if (w >= 0 && w < 4)
            patt_store((uint32_t)w);
        return;
    case LY_GLO: {                                      /* (wave 13) THE MIXER, one map whichever voice is selected: the 16
                                                         * white keys the 16 drum sounds, F#3 G#3 A#3 C#4 voice 1, 2, 3 and the
                                                         * drums. A key tapped: mute (again: unmute); with OCT+ held: solo
                                                         * ("plus = only this"; again: off). Performance state */
        uint32_t plus = (fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u;
        if (w >= 0 && w < 16) {                         /* (the drum grid: key w is the grid's sound in the mixer's order, DG_MIX) */
            uint32_t l = lane_of_mixkey((uint32_t)w);
            if (plus)
                drum_solo ^= (uint16_t)(1u << l);
            else
                drum_mute ^= (uint16_t)(1u << l);
            drum_lane = (uint8_t)l;
            glo_mkey = plus ? -1 : (int32_t)(k | l << 8);
        } else if (bi >= 0 && bi < 4) {
            if (plus)
                song.solo ^= (uint8_t)(1u << bi);
            else
                trk[bi].p[P_MUTE] = (int16_t)!trk[bi].p[P_MUTE];
            glo_mkey = plus ? -1 : (int32_t)(k | (16u + (uint32_t)bi) << 8);
        }
        ui.force = 1;
        return;
    }
    default:
        return;
    }
}

static char ly_dv[4][10];                               /* the layer's dial values (layer_screen_draw) */
/* KNOB 1..4 while a layer is held: what the layer gives them (the page does not see them) */
static void layer_knobs(uint32_t layer)
{
    uint32_t k;
    int32_t s;
    track_t *t = TSEL;
    for (k = 0; k < 4u; k++) {
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        ui.layer_used = 1;
        ui.hot_col = (uint8_t)k;
        ui.hot_t = 40;
        switch (layer) {
        case LY_FX:                                     /* (wave 6) PERFORM: the last pad's knobs */
            perf_knob(k, s);
            break;
        case LY_SEQ:                                    /* (wave 10) RATE (the roll's; drums the RETRIG's), SHIFT, GATE (U6), STEPS:
                                                         * the rhythm's quick ones (GATE and DIV: SEQ's PATTERN page) */
            if (k == 0u && is_drum(t))
                drt_live = (uint8_t)clamp((int32_t)drt_live + s, 1, (int32_t)NRTRG);
            else if (k == 0u)
                song.g[G_ROLL] = (int16_t)clamp(song.g[G_ROLL] + s, 0, 4);
            else if (k == 1u)
                pattern_rotate(t, s);
            else if (k == 3u)
                seq_bars(t, s);                         /* (28 Nov 2026) STEPS in whole bars */
            else
                patt_turn(t, 0, 0u, s);                 /* (review U6, Ben: "One home each": KNOB 3 the GATE, the swing
                                                         * is PRESETS' on this screen; the drums have no gate: nothing) */
            break;
        case LY_LFO:
        case LY_ENV:                                    /* (wave 11) mapping: the source's amount onto the knob (ui_map.c) */
            if (map_lyr)
                map_turn(k, s);
            break;
        case LY_GLO: {
            int16_t *lv = mix_pan ? &trk[k].p[P_PAN] : k == TRK_DRUM ? &song.g[G_DRLVL] : &trk[k].p[P_LEVEL];
            *lv = (int16_t)clamp(*lv + accel(EN_K1 + k, s, 127), mix_pan ? -64 : 0, mix_pan ? 63 : 127);
            break;
        }
        default:
            break;
        }
    }
}

/* --------------------------------------------------------- drawing --- */
/* 16 tiles (the white keys, 4 x 4) under a title band, the knobs' dials at the bottom */
typedef struct {
    char lab[8];
    uint16_t bg, fg, top;        /* fill, text, the 3-pixel top band (0 = none) */
} tile_t;

#define LY_SUB_Y 22                                     /* (wave 7) under the header: what the layer does now, or a message */
#define LY_TILES_Y 40                                   /* the 16 tiles, 4 rows */
#define LY_TILE_H 28
/* (wave 10) the tiles under the black-key strip (as PERFORM's pads): 4 rows of 22 from y 67 */
#define LY_STILES_Y (BK_Y + BK_H + 1)
#define LY_STILE_H 22
static void tiles_draw(const tile_t *tl, int strip, uint32_t *cache)   /* (the screen's cues) the 16 keys in the stage: four rows of
                                                         * 25, their words in the tall face */
{
    uint32_t r, c, sig = 7u + (uint32_t)strip;
    (void)cache;
    for (r = 0; r < 16u; r++)
        sig = studio_hash(sig * 31u + tl[r].bg * 3u + tl[r].fg * 5u + tl[r].top * 7u, tl[r].lab);
    if (!stage_open(STG_PIC, sig))
        return;
    for (r = 0; r < 4u; r++)
        for (c = 0; c < 4u; c++) {
            const tile_t *t = &tl[r * 4u + c];
            int32_t x = 2 + (int32_t)c * 60, y = (int32_t)r * 25;
            if (!t->lab[0] && t->bg == TE_G1)           /* a key that does nothing here: an outline (review 19) */
                op_box(x, y, 56, 24, TE_G1);
            else
                cv_rect(x, y, 56, 24, t->bg);
            if (t->top)
                cv_rect(x, y, 56, 3, t->top);
            cv_text_tall(x + 28 - (int32_t)str_len(t->lab) * 4, y - 5, t->lab, t->fg);
        }
    stage_close();
}

/* (wave 7) a layer's top: the header every screen has (the button's name as the tag, in the layer's colour; wave 10: PRESETS'
 * chip in the title's place when the button has a pair, else the layer's name; the tempo, the transport, the unsaved dot), then
 * a line: what it does now in grey, the -/+ legend at its right, LOCK at the far right while it stays open; a message in a
 * white bar */
static const char *const LAYER_TAG[LY_COUNT] = {"", "FX", "EDIT", "ARP", "SEQ", "SEL", "GLO", "SAVE", "ENV", "LFO"};
static const char *pm_lm, *pm_lp;                       /* the layer's -/+ words (layer_pm) */
/* the words of OCT- and OCT+ while layer l is held (0: nothing) */
static void layer_pm(uint32_t l, const char **m, const char **p)
{
    *m = *p = 0;
    switch (l) {
    case LY_FX:
        *m = "OFF", *p = "LATCH";
        break;
    case LY_SEQ:
        if (fm1_in.buttons & (1u << panel.btn[B_PLAY]))
            *m = "UNLATCH", *p = "LATCH";
        else if (stl_shown())                           /* (the STUTTER lane: - clears its pads, + dark, ui_lights.c) */
            *m = W_CLEAR;
        else
            *m = W_CLEAR, *p = "DOUBLE";
        break;
    case LY_ARP:
        if (!is_drum(TSEL))
            *m = *p = "SEMITONE";
        break;
    case LY_EDIT: {                                     /* (review of 1.0.15: what the next OCT- does) CLEAR, then RESET (a synth
                                                         * voice), then nothing more */
        uint32_t ti = song.sel % NTRK;
        if (now_kind == NK_RESET || (ti >= NPART && (now_kind == NK_EMPTY || (now_kind == NK_CLR && now_holds(ti, NK_CLR)))))
            *m = 0;
        else if (now_kind == NK_EMPTY || (now_kind == NK_CLR && now_holds(ti, NK_CLR)))
            *m = "RESET";
        else
            *m = W_CLEAR;
        break;
    }
    case LY_SAVE:
        *m = "UNDO", *p = "REDO";
        break;
    case LY_GLO:                                        /* (wave 13) the mixer: OCT- every mute and solo off; OCT+ with a key:
                                                         * solo */
        *m = "CLEAR", *p = "SOLO";
        break;
    default:
        break;
    }
}
/* (the screen's cues) a layer's band: the button held, in the layer's colour; -/+ where OCT does something; LOCK in a chip while
 * it stays open; on SEQ its black keys A B C D BAR (lit: white). A message goes to the stage */
static const char *const *cue_bk_lab;                   /* (the band's black keys, for one layer_title) */
static uint32_t cue_bk_on;
static void layer_title(const char *name, const char *sub, uint16_t col, uint32_t *cache)
{
    uint32_t locked = ly_lock != LY_PLAY, sig, i;
    char w[8];
    (void)name, (void)sub;
    layer_pm(ui.layer, &pm_lm, &pm_lp);
    te_upper(w, LAYER_TAG[ui.layer % LY_COUNT], sizeof w);
    sig = (uint32_t)(cue_bk_lab != 0) * 7u + cue_bk_on * 31u;
    cue_chip = locked ? "LOCK" : 0;
    if (cue_bk_lab) {                                   /* (the black keys: drawn by the band's own right end below) */
        uint32_t hc = studio_hash(sig + col + (pm_lm ? 1u : 0u) + (pm_lp ? 2u : 0u) + locked * 5u, w);
        if (ui.force || hc != *cache) {
            int32_t x = 236;
            *cache = hc;
            cv_begin(240, CUE_HEAD_H, cue_fill(col));
            if (pm_lp)
                x -= 16, cv_text(x, 0, &FONT_L, "+", C_BLACK), x -= 4;
            for (i = 5u; i-- > 0u;) {
                const char *l = cue_bk_lab[i];
                int32_t cw = str_len(l) == 1u ? 20 : (int32_t)str_len(l) * 8 + 8;
                uint32_t on = (cue_bk_on >> i) & 1u;
                x -= cw;
                cv_rect(x, 2, cw - 2, 28, on ? C_WHITE : C_BLACK);
                if (str_len(l) == 1u)
                    cv_text(x + 1, 0, &FONT_L, l, on ? C_BLACK : cue_fill(col));
                else
                    cv_text_tall(x + 3, -2, l, on ? C_BLACK : cue_fill(col));
            }
            if (pm_lm)
                x -= 18, cv_text(x, 0, &FONT_L, "-", C_BLACK);
            cv_text(8, 0, &FONT_L, w, C_BLACK);
            if (locked)
                cv_rect(8, 28, text_w(&FONT_L, w), 3, C_BLACK);
            cv_blit(0, 0);
        }
    } else {
        cue_band(w, col, 0, 0, (pm_lm ? 1u : 0u) | (pm_lp ? 2u : 0u), 0, cache);
    }
    cue_chip = 0;
    {
        static uint32_t strip;
        cue_strip(col, &strip);
    }
}
/* (wave 10) a hold whose button has only its PRESETS pair (EDIT, ENV, LFO; ARP's semitones): the body says it large, its value
 * and a gauge, in what it acts on's colour */
static void pair_body_draw(uint32_t l, uint32_t *cache)   /* (the screen's cues) as a knob's detail: the pair's name, its value in
                                                         * the 4x face, a bar */
{
    mpair_t m;
    char vs[12];
    int has = master_pair(l, &m);
    uint32_t sig = has ? studio_hash((uint32_t)m.v * 7u + m.col, m.chip) : 1u;
    (void)cache;
    if (!stage_open(STG_PIC, sig))
        return;
    if (has) {
        int32_t e = (m.v - m.lo) * 224 / (m.hi - m.lo), vw;
        master_val_str(l, &m, vs);
        cv_text(8, 4, &FONT_L, m.chip, m.col);
        vw = text_w(&FONT_XL, vs);
        if (vw <= 224)
            cv_text(234 - vw, 22, &FONT_XL, vs, C_WHITE);
        else
            cv_text(234 - text_w(&FONT_L, vs), 46, &FONT_L, vs, C_WHITE);
        cv_rect(8, 88, 224, 8, G_2);
        cv_rect(8, 88, e, 8, m.col);
        cv_rect(8 + e - 1, 84, 3, 16, C_WHITE);
    } else {
        cv_text(120 - text_w(&FONT_L, "NOTHING") / 2, 14, &FONT_L, "NOTHING", G_3);
        cv_text(120 - text_w(&FONT_L, "ON DRUMS") / 2, 50, &FONT_L, "ON DRUMS", G_3);
    }
    stage_close();
}

/* (Ben, 23 Nov 2026, 22:31: "I tried to save a little sketch I'd made and was met with a screen that mentioned saving keys and
 * I had no idea what that was about"; picker "Plain words") THE HOLD-SAVE BODY, whole-instrument (white and grey):
 *   PRESS KEY 1-4: STORE PATTERN          what the keys do, as an instruction
 *   [A STORED] [B PLAYING] [C EMPTY] ...  the four patterns, as SAVE > PATTERNS shows them (the one playing: a white bar and
 *                                         PLAYING; the one a question is about: red, the confirm's colour)
 *   PROJECT: SAVED                        the unsaved dot in words (NOT SAVED YET in white: it is at risk)
 *   IT SAVES ITSELF WHEN YOU STOP         what "saving" is here
 *   COPY TO SPARE: SAVE > PROJECT         where the spare is
 * The keys' rows 2 to 4 do nothing here and are not drawn */
static void save_body_draw(uint32_t *cache)             /* (the screen's cues, mock 04 "SAVE held") the four tiles, a white bar on
                                                         * each a key would store into (the one a question is about: red) */
{
    uint32_t ready = arrangement_ready();
    int32_t pl = patt_shown();
    uint32_t sig = ready * 131u + (uint32_t)(pl + 1) * 7u + (ui.ask == ASK_STORE ? ui.ask_arg + 1u : 0u) * 977u;
    (void)cache;
    if (!stage_open(STG_PIC, sig))
        return;
    cue_tiles4(ready, pl, -1, -1, 15u, G_4);
    if (ui.ask == ASK_STORE) {
        int32_t x = (int32_t)(ui.ask_arg & 3u) * 60 + 3;
        op_box(x, 4, 54, 92, TE_RED), op_box(x + 1, 5, 52, 90, TE_RED), op_box(x + 2, 6, 50, 88, TE_RED);
    }
    stage_close();
}
#include "ui_perf.c"                                    /* (wave 6) PERFORM, the FX layer */
static uint8_t layer_shown;                              /* the screen holds a layer (1) or a hold screen (2) */
static const char *layer_sub_shown = "";                 /* the sub line last drawn (the host tests read it) */
static const char *const SEQ_BK[11] = {"A", "B", "C", "D", "BAR", 0, 0, 0, 0, 0, 0};   /* hold SEQ's black keys */
static uint32_t bk_shown;                               /* (the host tests: the strip's keys with a job, a bit each) */
static void layer_screen_draw(void)
{
    static uint32_t head, tiles, foot, bar, strip;
    static tile_t tl[16];
    static char sub[24], lu[4][8];
    char (*v)[10] = ly_dv;
    const char *lab[4] = {"", "", "", ""}, *val[4] = {v[0], v[1], v[2], v[3]};
    int32_t ratio[4] = {-1, -1, -1, -1};
    uint32_t i, layer = ui.layer, sel = song.sel;
    track_t *t = TSEL;
    uint16_t col = TE_COL[sel & 3u];
    if (layer_shown != 1u) {                            /* (from the page, or from a hold screen: 2) */
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui.force = 1;
        layer_shown = 1;
    }
    bk_shown = 0;
    if (layer == LY_FX) {                               /* (wave 6) PERFORM: its own screen (ui_perf.c) */
        perf_screen_draw();
        layer_sub_shown = "";
        return;
    }
    for (i = 0; i < 4u; i++)
        v[i][0] = 0;
    memset(tl, 0, sizeof tl);
    for (i = 0; i < 16u; i++) {
        tl[i].bg = TE_G1;
        tl[i].fg = TE_G3;
    }
    sub[0] = 0;
    switch (layer) {
    case LY_SEQ: {                                      /* (wave 10) the rhythm: the keys ROLL (drums RETRIG), lit = held */
        uint32_t held = fm1_in.notes;
        str_cpy(sub, !fill_now ? "play: fill" : fill_mode ? "fill on: steps" : "fill on: auto", sizeof sub);
        for (i = 0; i < 16u; i++) {                     /* (the drums: tile i is the grid's place i, and its sound's key; review
                                                         * R2, Ben: "Rows from the bottom": a synth voice's white keys read as hand
                                                         * play, RETRIG and SELECT, the bottom row first) */
            uint32_t l = DRUM_GRID[i], k = is_drum(t) ? key_of_lane(l) : key_of_white(dgrid_of_white_o(i, DG_ROWS)), down = (held >> k) & 1u, present = 0, j;
            if (is_drum(t)) {
                str_cpy(tl[i].lab, LANE_SHORT[l], 8);
                for (j = 0; j < trk_len(t); j++)
                    present |= (uint32_t)dt_has(j, l);
            } else {
                uint32_t n = kb_map(t, k);
                if (n == KB_SILENT) {
                    str_cpy(tl[i].lab, "-", 8);
                } else {
                    note_name(tl[i].lab, n);
                    for (j = 0; j < trk_len(t); j++)
                        if (t->step[j].time == ST_NOTE) {
                            uint32_t q;
                            for (q = 0; q < t->step[j].n; q++)
                                present |= t->step[j].note[q] == n;
                        }
                }
            }
            tl[i].bg = down ? C_WHITE : TE_G1;
            tl[i].fg = down ? C_BLACK : present ? C_WHITE : TE_G3;
            tl[i].top = present && !down ? col : 0;
        }
        lab[0] = "rate", lab[1] = "shift", lab[2] = is_drum(t) ? "" : "gate", lab[3] = "steps";
        if (is_drum(t)) {
            str_cpy(v[0], SG_RATE[drt_live % 18u], 8);
            ratio[0] = ((int32_t)drt_live - 1) * 1000 / ((int32_t)NRTRG - 1);
        } else {
            str_cpy(v[0], N_ROLL[clamp(song.g[G_ROLL], 0, 4)], 8);
            ratio[0] = song.g[G_ROLL] * 250;
        }
        str_cpy(v[1], "--", 8);                         /* (review V5: an action, as every GO knob: not a lone "< >") */
        if (!is_drum(t)) {                              /* (review U6) the GATE, as SEQ's PATTERN page */
            const char *u;
            param_format(&TP[P_SGATE], t->p[P_SGATE], v[2], &u);
            str_cpy(v[2] + str_len(v[2]), u, 8 - str_len(v[2]));
            ratio[2] = (t->p[P_SGATE] - 1) * 1000 / 126;
        } else {
            v[2][0] = 0;
            ratio[2] = -1;
        }
        if (trk_len(t) % 16u == 0u) {                   /* (28 Nov 2026: the knob moves in bars, it says so: 1BAR 4BARS,
                                                         * as REC's dial; an odd length its steps) */
            fmt_int(v[3], (int32_t)(trk_len(t) / 16u));
            str_cpy(v[3] + 1, trk_len(t) == 16u ? "BAR" : "BARS", 5);
        } else {
            fmt_int(v[3], t->p[P_SLEN]);
        }
        ratio[3] = (t->p[P_SLEN] - 1) * 1000 / 63;
        break;
    }
    case LY_SAVE:                                       /* (wave 10) store into A..D; the undo, the redo. (Ben 22:45, "Plain
                                                         * words": the body says it, save_body_draw; the line under the
                                                         * header keeps only the -/+ legend and LOCK) */
        col = C_WHITE;
        break;
    case LY_ARP:
        str_cpy(sub, ui.layer_used ? "pattern" : song.sel ? "let go: follow" : "let go: prog", sizeof sub);   /* (review of 1.0.15:
                                                         * held untouched, what letting go does: KEY's last page) */
        break;
    case LY_EDIT:
        str_cpy(sub, "the voice", sizeof sub);
        break;
    case LY_ENV:
    case LY_LFO:
        str_cpy(sub, is_drum(t) ? "the sound" : "the voice", sizeof sub);
        break;
    case LY_GLO: {                                      /* the mixer: levels or pans (SEL: its second page) */
        for (i = 0; i < 4u; i++) {
            uint32_t lv = trk_level(i);
            static const char *const L[4] = {"1", "2", "3", "dr"};   /* (the strip's numbers) */
            lab[i] = L[i];
            fmt_int(v[i], (int32_t)lv * 100 / 127);
            ratio[i] = (int32_t)lv * 1000 / 127;
            if (mix_pan) {                              /* (G#3: the pans, L 64 .. C .. R 63) */
                int32_t pn = trk[i].p[P_PAN];
                v[i][0] = pn < 0 ? 'L' : pn > 0 ? 'R' : 'C';
                if (pn)
                    fmt_int(v[i] + 1, pn < 0 ? -pn : pn);
                else
                    v[i][1] = 0;
                ratio[i] = (pn + 64) * 1000 / 127;
            }
        }
        {
            mpair_t m;
            if (!ui.msg_t && master_pair(LY_GLO, &m))   /* (a message shows in the title instead) */
                hdr_mchip = m.chip, hdr_mcol = m.col, hdr_mratio = (m.v - m.lo) * 1000 / (m.hi - m.lo);
        }
        op_mix_draw(val, ratio, (uint32_t)(song.playing && clk_pos < BEAT_U / 4u) << 3 | (uint32_t)mix_pan << 4);
        hdr_mchip = 0;
        bk_shown = 0xFu;                                /* (wave 13: the four voices on F#3 .. C#4) */
        layer_sub_shown = "";
        return;
    }
    default:
        break;
    }
    layer_sub_shown = sub;
    if (layer == LY_SEQ) {
        int32_t p = patt_shown();
        cue_bk_lab = SEQ_BK;
        cue_bk_on = (p >= 0 ? 1u << p : 0u) | (uint32_t)(fill_arm || fill_bar_on) << 4;
        bk_drawn = 0x1Fu, bk_drawn_f = ui.frame;
    }
    layer_title(layer_name(layer), sub, col, &head);
    cue_bk_lab = 0;
    (void)strip;
    if (layer == LY_SEQ) {
        bk_shown = 0x1Fu;
        tiles_draw(tl, 1, &tiles);
    } else if (layer == LY_SAVE) {
        save_body_draw(&tiles);
    } else {
        pair_body_draw(layer, &tiles);
    }
    {   /* (a message shows in the title: the dials stay) */
        uint8_t m = ui.msg_t;
        ui.msg_t = 0;
        for (i = 0; i < 4u; i++) {                      /* (the pages' dials: five letters at most, upper case) */
            te_upper(v[i], v[i], sizeof v[i]);
            dval_fit(v[i]);
            te_upper(lu[i], lab[i], sizeof lu[i]);
            lab[i] = lu[i];
        }
        if (layer == LY_SAVE) {                         /* (no knobs here: the project's state in plain words, large) */
            uint32_t ps = studio_hash(proj_unsaved * 7u + song.playing, proj_live_state());
            if (ui.force || ps != foot) {
                foot = ps;
                cv_begin(240, CUE_KNOB_H, C_BLACK);
                cue_text_c(4, proj_live_state(), proj_unsaved ? C_WHITE : G_4, 1);
                cv_blit(0, CUE_KNOB_Y);
            }
        } else {
            op_dials(lab, val, ratio, 0, 0, TE_COL[sel & 3u], layer * 7919u + sel, &foot);
        }
        ui.msg_t = m;
    }
    op_trackbar(&bar);
}

/* (wave 10, Ben 23 Nov 2026: "wouldn't save be the logical confirm button") THE CONFIRM: a ring fills while SAVE is held with a
 * question showing (HOLD SAVE TO ...); full, it is done. (Ben, 28 Nov 2026: "Title + consequence") the hold screen: the title
 * (what you are doing) in white, then what happens to your work (ui.c QW: red where something is erased or replaced for good,
 * grey where nothing is, THIS WILL STOP THE AUDIO white), the ring, KEEP HOLDING SAVE, LET GO TO
 * CANCEL. The ring red where something is lost, white where nothing is (Q_KEEPS) */
#define HOLD_CLEAR_MS 1300u                             /* the ring */
static uint8_t ask_q;                                   /* the question showing: its words (ui.c QW) */
#define ask_keeps ((Q_KEEPS >> ask_q) & 1u)             /* nothing is lost: a white ring */
static void ask_sub(char *b)                            /* what the question acts on, for its '#' (12 bytes) */
{
    uint32_t a = ui.ask_arg;
    b[0] = b[1] = 0;
    if (ui.ask == ASK_STORE)
        b[0] = (char)('A' + (a & 3u));
    else if (ui.ask == ASK_UP)
        up_slot_label(b, a >> 2);
    else if (ui.ask == ASK_UKIT && (a & 3u) == 2u) {     /* (a kit saved: the name it is saved as, MY KIT n) */
        str_cpy(b, "MY KIT 1", 12);
        b[7] = (char)('1' + ((a >> 2) & 7u));
    } else if (ui.ask == ASK_UKIT)
        ukit_name((a >> 2) & 7u, b, 12);
}
static void hold_screen_draw(void)                      /* (the screen's cues) the band: SAVE, the button held; the stage: what you
                                                         * are doing (white), then what happens to your work, in the tall face;
                                                         * the knob zone: the ring, KEEP HOLDING, LET GO: CANCEL */
{
    static uint32_t cache, head, rc_sig, bar;
    uint32_t span = HOLD_CLEAR_MS, el = fm1_ms - ui.hold_t0, i, n = 0;
    uint16_t rc = ask_keeps ? C_WHITE : TE_RED;
    int32_t ratio = el >= span ? 999 : (int32_t)(el * 1000u / span);
    char sub[12], ln[32];
    uint32_t sig;
    ask_sub(sub);
    sig = studio_hash(ui.hold_kind * 7u + rc + ask_q * 977u, sub);
    if (layer_shown != 2u) {                            /* (over a layer still held too: none of it left at the edges) */
        lcd_fill(0, 0, 240, 240, C_BLACK);
        layer_shown = 2;
        cache = ~sig, rc_sig = ~0u;
        ui.force = 1;
    }
    cue_band("SAVE", ask_keeps ? G_4 : TE_RED, 0, 0, 0, 0, &head);
    if (sig != cache || ui.force) {
        cache = sig;
        cv_begin(240, CUE_STAGE_H, C_BLACK);
        for (i = 1; i < 5u; i++)
            n += QW[ask_q % Q_N][i] != 0;
        for (i = 1; i < 5u; i++) {
            uint32_t ph = QW[ask_q % Q_N][i];
            if (!ph)
                continue;
            q_fill(ln, sizeof ln, ph, sub);
            cv_text_tall(120 - (int32_t)str_len(ln) * 4, n > 3u ? -4 + 25 * ((int32_t)i - 1) : 2 + 33 * ((int32_t)i - 1), ln,
                         i == 1u || ph == QPH_AUDIO ? C_WHITE : ask_keeps || ph == QPH_SPARE ? TE_G4 : TE_RED);
        }
        cv_blit(0, CUE_STAGE_Y);
    }
    if ((uint32_t)ratio / 20u + rc * 3u != rc_sig || ui.force) {   /* the ring: 30 px, 7 thick, filling clockwise from the top */
        int32_t a, rr, end = ratio * 1024 / 1000;
        rc_sig = (uint32_t)ratio / 20u + rc * 3u;
        cv_begin(240, CUE_KNOB_H, C_BLACK);
        for (a = 0; a < 1024; a += 2) {
            int32_t co = SINE[((uint32_t)a + 768u) & 1023u], si = SINE[(uint32_t)a & 1023u];
            uint16_t c = a < end ? rc : TE_G2;
            for (rr = 24; rr <= 31; rr++)
                cv_pset(38 + ((si * rr) >> 15), 36 + ((co * rr) >> 15), c);
        }
        cv_text_tall(80, 2, "KEEP HOLDING", G_4);
        cv_text_tall(80, 36, "LET GO: CANCEL", G_3);
        cv_blit(0, CUE_KNOB_Y);
    }
    op_trackbar(&bar);
}
