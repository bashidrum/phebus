/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI input: LEDs, knobs and buttons, the layers (ui_layers.c), holds, SEQ step entry, panel setup. */
#define BTN_BIT(b) (1u << panel.btn[b])
static uint32_t ly_eat;                                  /* (wave 9) layer buttons pressed in the menu: no tap after it */
static void layer_unlock(void);
#include "ui_nav.c"                                     /* (wave 9) how to move around: categories, pages */
/* ----------------------------------------------------------- LEDs --- */
/* The LED picture is built off-line and copied one byte per column: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker. */
static uint8_t led_pos[41];                        /* (col << 3) | row bit, 0xFF = none */

static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}

static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}

static uint32_t cur_fam(void) { return cur_page()->fam; }
static uint32_t cur_btn(void)                      /* the button of the screen shown (wave 9: the group it is in) */
{
    uint32_t k, n, b = nav_btn_of(nav_cat(&k, &n));
    return b < NB ? b : B_HOME;
}

/* PLAY flashes on every beat, as heard (the sound leaves ~9 ms after it is rendered) */
static int play_led(void)
{
    uint32_t p = clk_pos, lat = HALF_FRAMES * 3u / 2u * (uint32_t)song.g[G_BPM];
    if (!song.playing)
        return 0;
    p = p >= lat ? p - lat : p + BEAT_U - lat;
    return p < BEAT_U / 4u;
}

/* what sounds on track t, as keys: the drum hits (each lights its key a few frames) or, on a synth
 * track, the voices still held, mapped back through the keyboard (octave, scale, chords; by
 * @renebohne, PR #11). Lit with menu NOTES on (ui_lights.c ui_leds) */
static uint32_t keys_sounding(const track_t *t)
{
    uint32_t i, m = 0;
    if (is_drum(t)) {
        for (i = 0; i < DRUM_LANES; i++)
            if (pad_lit[i])
                m |= 1u << key_of_lane(i);         /* (its sound's key: the grid's order) */
        return m;
    }
    for (i = 0; i < NVOICE; i++) {
        const voice_t *v = &t->v[i];
        if (v->active && v->gate && v->stage <= 2) {
            uint32_t k, note = v->note;
            for (k = 0; k < 27u; k++)
                if (kb_map(t, k) == note)
                    m |= 1u << k;
        }
    }
    if (t == TSEL)                                 /* + the notes just started, a few frames (pads_tick) */
        for (i = 0; i < 27u; i++)
            if (key_lit[i])
                m |= 1u << i;
    return m;
}

/* the keys' landmarks, dim: the first key of each row of the 4 x 4 grid on screen (white keys
 * 1, 5, 9, 13) while a layer is held, and on the drum track (its 16 sounds, 4 x 4 as on KIT) */
static uint32_t keys_guide(void)
{
    if ((ui.layer == LY_PLAY && !is_drum(TSEL) && !kb_grid) || ui.layer == LY_EDIT || ui.layer == LY_ARP ||
        ui.layer == LY_ENV || ui.layer == LY_LFO)   /* (wave 10: the pair-only holds have no tiles) */
        return 0u;
    return 1u << key_of_white(0) | 1u << key_of_white(4) | 1u << key_of_white(8) | 1u << key_of_white(12);
}

/* the keys the backlight lights (menu KEYS): the Cs, every white key, or every key; bit k = key k (0 = F3) */
static uint32_t lights_keys_mask(void)
{
    uint32_t k, m = 0;
    if (!lights_lvl || !lights_keys)
        return 0u;
    for (k = 0; k < 27u; k++) {
        uint32_t pc = (53u + k) % 12u;             /* key 0 = F3 (53) */
        if (lights_keys == KEYS_ALL || (lights_keys == KEYS_C ? pc == 0u : ((0xAB5u >> pc) & 1u) != 0u))   /* 0xAB5: C D E F G A B */
            m |= 1u << k;
    }
    return m;
}

static void ui_leds(void);                              /* (wave 11: ui_lights.c) */


/* ---------------------------------------------------------- input --- */
static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    uint32_t now = fm1_ticks(), dt = now - ui.enc_t[role];
    ui.enc_t[role] = now;
    if (range > 40 && dt < 60u * 1000u * FM1_TICKS_PER_US)
        return s * (range > 150 ? 6 : 3);
    return s;
}

/* HOME's knobs (ui_studio.c home_dial says what each is). A voice, 1, 2, 3 or the drums: KNOB 1 CUTOFF, 2 DECAY, 3 SLICER, 4
 * SPICE; the FX position: KNOB 1 LANE, 2 FILTER, 3 SPACE, 4 FOLLOW. (LEVEL: the mixer, hold GLO, and hold EDIT + PRESETS; PAN:
 * the mixer's second page) */
static void tracks_edit(uint32_t slot, int32_t steps)
{
    track_t *t = TSEL;
    int32_t x;
    if (home_fx) {
        switch (slot) {
        case 0:                                         /* the FX sequence (the STUTTER lane) on / off, everyone's */
            stl.act = (uint8_t)(steps > 0);
            break;
        case 1:                                         /* the DJ filter on the whole mix (fx.c G_FILT) */
            song.g[G_FILT] = (int16_t)clamp(song.g[G_FILT] + accel(EN_K2, steps, 127), GP[G_FILT].min, GP[G_FILT].max);
            break;
        case 2:                                         /* the throws, delay and reverb (fx.c) */
            fx_space = (uint8_t)clamp((int32_t)fx_space + accel(EN_K3, steps, 100), 0, 100);
            break;
        default:                                        /* FOLLOW, voices 2 and 3 together (their KEY > FOLLOW keep the rest) */
            kx[1][KX_FOLLOW] = kx[2][KX_FOLLOW] = (int16_t)(steps > 0);
            break;
        }
        return;
    }
    switch (slot) {
    case 0:
        if (is_drum(t)) {
            t->p[P_TFLT] = (int16_t)clamp(t->p[P_TFLT] + accel(EN_K1, steps, 127), TP[P_TFLT].min, TP[P_TFLT].max);
        } else {
            t->p[P_FCUT] = (int16_t)clamp(t->p[P_FCUT] + accel(EN_K1, steps, 127), TP[P_FCUT].min, TP[P_FCUT].max);
            ml_knob(t, P_FCUT);                         /* MIDI LEARN (2.6) */
        }
        return;
    case 1:
        if (is_drum(t)) {                               /* the selected sound's decay, any kit (a CLASSIC sound: tone and noise) */
            home_ddec_move(accel(EN_K2, steps, 127));
            return;
        }
        x = clamp(home_dec_pos(t) + accel(EN_K2, steps, HOME_SUS), 0, HOME_SUS);
        fm1_irq_off();
        if (x == HOME_SUS) {                            /* the top: the note held (SUSTAIN full, unless it was on already) */
            if (!t->p[P_SUS])
                t->p[P_SUS] = TP[P_SUS].max;
        } else {                                        /* below: no SUSTAIN, the note dies away over DECAY */
            t->p[P_SUS] = 0;
            t->p[P_DEC] = (int16_t)x;
        }
        fm1_irq_on();
        ml_knob(t, P_DEC);
        return;
    case 2:                                             /* SLICER: left of 0 % OFF; on as it was set, else STUT */
        x = t->p[P_SLCR] == SL_OFF ? -1 : t->p[P_SLDEPTH];
        x = clamp(x + accel(EN_K3, steps, 128), -1, TP[P_SLDEPTH].max);
        if (t->p[P_SLCR] != SL_OFF)
            sl_last[trk_index(t) % NTRK] = (uint8_t)t->p[P_SLCR];   /* (its type, for the next time it is switched on) */
        fm1_irq_off();
        if (x < 0) {
            t->p[P_SLCR] = SL_OFF;
        } else {
            if (t->p[P_SLCR] == SL_OFF)
                t->p[P_SLCR] = sl_last[trk_index(t) % NTRK] ? sl_last[trk_index(t) % NTRK] : SL_STUT;
            t->p[P_SLDEPTH] = (int16_t)x;
        }
        fm1_irq_on();
        return;
    default:                                            /* SPICE (spice.c) */
        x = clamp((int32_t)spice_pct(t) + accel(EN_K4, steps, 100), 0, 100);
        if (is_drum(t))
            drum_spice = (uint8_t)x;
        else
            mxt[trk_index(t) % NPART].spice = (uint8_t)x;
        return;
    }
}

/* a new project: every track empty, the default sounds, 90 BPM (TOOLS > NEW) */
static void project_new(void)
{
    uint32_t i;
    memset(&stl, 0, sizeof stl);                        /* (PHEBUS) the STUTTER lane empty, ON, 4 bars as the patterns */
    stl.len = PAT_LEN_DEF, stl.act = 1;
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
#if FELUCCA_ARRANGER
    live_sec = -1;                                      /* (no section's any more: edits stick would keep the empty
                                                         * project in the one last played) */
#endif
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        undo_mark(t, (undo_sess += 4u) | 3u);
        fm1_irq_off();
        if (i < NPART)
            sound_change(t);                            /* (2.6: what sounds fades out with its own sound) */
        track_defaults(t);
        if (i < NPART)
            trk_def_sound(t, i);                        /* (dry: ui.c) */
        fm1_irq_on();
    }
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    pkit_load_kit(DRUM_DEFAULT_KIT);                    /* (wave 12) the kit: the 606's 16 sounds, every one dry */
    drum_mute = 0;                                      /* (2.6: the live mutes) */
    drum_solo = 0;
    memset((void *)mac_env, 0, sizeof mac_env);         /* (wave 10) the pairs' macros: as stored */
    memset((void *)mac_dep, 0, sizeof mac_dep);
    fx_wet = 100;
    fx_space = 0;                                       /* (29 Nov 2026) HOME's FX SPACE: none (FILTER: G_FILT, below) */
    fill_mode = 0;                                      /* (4 Dec 2026) FILL MODE: AUTO */
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_DRCH && i != G_SYNC && i != G_MIDI && i != G_ROUTE && (i < G_CH1 || i > G_CHOTH) &&
            i != G_BEND)                                                                                   /* (the
                                                                 * FM-1's settings: GLO > MIDI 2.6) */
            song.g[i] = GP[i].def;
    song.solo = 0;
    song.octave = 0;
    sync_reload = 1;
    ui.force = 1;
}

static void bank_ask(uint32_t op);                        /* (the bank, below) */
static void go_do(uint32_t id);
static void voice_clear_now(uint32_t ti);
static void edit_param_pg(const page_t *pg, uint32_t slot, int32_t steps)   /* (wave 4: any page; the GRID's tabs) */
{
    int16_t *vp;
    const param_desc_t *d;
    uint32_t id = pg_id(pg, slot);
    int32_t v;
    if (is_drum(TSEL) && !page_for_drum(pg))
        return;                                           /* "DRUM TRACK": nothing to edit here */
    if (id >= V_DEV0 && id <= V_DEVN) {                   /* (review U5) GLO > DEVICE's settings, MIDI 3's CLEAR */
        dev_edit(id, steps);
        return;
    }
    if (id == V_LEARN) {                                  /* (wave 9) GLO > MIDI 3 LEARN: on right, off left (was GLO + F#3) */
        if ((steps > 0) != (mlu.on != 0))
            ml_toggle();
        return;
    }
    if (id >= P_FATK && id <= P_FREL && !TSEL->p[P_FLINK]) {   /* (wave 4) the filter's envelope turned while LINKed: its
                                                         * own from here, starting where the amp ENV is (one turn) */
        fm1_irq_off();
        TSEL->p[P_FATK] = TSEL->p[P_ATK];
        TSEL->p[P_FDEC] = TSEL->p[P_DEC];
        TSEL->p[P_FSUS] = TSEL->p[P_SUS];
        TSEL->p[P_FREL] = TSEL->p[P_REL];
        TSEL->p[P_FLINK] = 1;
        fm1_irq_on();
        ui_message("FILTER ENV: OWN");
    }
    if (pg->scope == SC_TRK) {
        tracks_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_MATRIX && !is_drum(TSEL) && id == V_MDST) {   /* (wave 11) DEST: the columns shown, in order */
        uint8_t cols[MD_N];
        uint32_t ti = song.sel % NPART, n = mx_vis(ti, cols);
        int32_t q = clamp((int32_t)mx_vis_pos(ti, (uint32_t)mx_col) + (steps > 0 ? 1 : -1), 0, (int32_t)n - 1);
        mx_col = cols[q];
        return;
    }
    if (pg->graph == GR_MATRIX && !is_drum(TSEL) && (id == V_MAMT || id == V_MK4)) {   /* (wave 5) the grid's cell, TARGET */
        uint32_t ti = song.sel % NPART, r = (uint32_t)mx_row % MS_N, c = (uint32_t)mx_col % MD_N;
        if (id == V_MAMT) {
            int32_t v = clamp(mx_get(ti, r, c) + accel(EN_K1 + slot, steps, 127), -64, 63), e;
            fm1_irq_off();
            e = mx_set(ti, r, c, v);
            fm1_irq_on();
            if (e < 0)
                ui_message(MX_FULL_MSG);
        } else if (c >= MD_AS1) {                         /* TARGET: the next / previous parameter a column can move */
            int32_t a = mxt[ti].as[c - MD_AS1] ? mxt[ti].as[c - MD_AS1] - 1 : -1, n;
            for (n = 0; n < (int32_t)P_COUNT + 1; n++) {
                a += steps > 0 ? 1 : -1;
                if (a < -1)
                    a = (int32_t)P_COUNT - 1;
                if (a >= (int32_t)P_COUNT)
                    a = -1;
                if (a < 0 ? !mx_col_cells(ti, c) : mx_as_ok((uint32_t)a) && mx_as_find(ti, (uint32_t)a) < 0)
                    break;                                /* (wave 11: one column a parameter; none only while empty) */
            }
            mxt[ti].as[c - MD_AS1] = (uint8_t)(a + 1);
        } else if (mx_get(ti, r, c)) {                    /* CLEAR: the cell to 0 (a fixed one: its parameter's 0) */
            fm1_irq_off();
            mx_set(ti, r, c, 0);
            fm1_irq_on();
            work_say("CELL", " CLEARED", OV_SEL());
        }
        return;
    }
    if (pg->graph == GR_UKIT) {                           /* (wave 12) SAVE > KITS: KNOB 1 the kit; LOAD ERASE SAVE */
        ukit_turn(slot, steps);
        return;
    }
    if (pg->graph == GR_BROWSE) {                         /* KNOB 1: one preset, KNOB 2: the next / previous engine */
        if (slot == 0u) {                                 /* (the drums never have this page: KITS, ui.c page_fix) */
            preset_turn(steps);
        } else if (slot == 1u && !is_drum(TSEL)) {
        {                                                 /* (the track's engines only: ACID <-> JUNO) */
            uint32_t e = TSEL->eng_req, j;
            for (j = 0; j < NENGINES; j++) {
                e = (e + (steps > 0 ? 1u : NENGINES - 1u)) % NENGINES;
                if (eng_allowed(TSEL, e))
                    break;
            }
            if (e != TSEL->eng_req) {
                snd_undo(TSEL, NK_BROWSE);                /* (28 Nov 2026: an engine's sound, as a preset: undone) */
                select_engine(e);
            }
            lst_show(LK_PRESET);                          /* (the big list: where the engine's sounds sit) */
        }
        }
        return;
    }
    if (pg->graph == GR_PROJ) {                           /* (the bank) KNOB 1 KEEP, KNOB 2 SWAP, KNOB 4 NEW: turned right */
        if (steps > 0 && slot != 2u)
            bank_ask(slot == 3u ? 2u : slot);
        return;
    }
    if (pg->graph == GR_SPATT) {                          /* (wave 11) KNOB 1 the pattern; KNOB 2 STORE: right stores (over a
                                                         * stored one it asks: hold SAVE), as hold SAVE + key 1..4 */
        if (slot == 0u)
            spatt_sel = (uint8_t)clamp((int32_t)spatt_sel + steps, 0, 3);
        else if (slot == 1u && steps > 0)
            patt_store(spatt_sel);
        return;
    }
    if (pg->graph == GR_USER) {                           /* KNOB 1 slot; LOAD / ERASE / SAVE: GO buttons */
        if (slot == 0u) {
            ui.uslot = (uint8_t)clamp((int32_t)ui.uslot + steps, 0, UP_SLOTS - 1);
            lst_show(LK_USER);
            return;
        }
        if (steps <= 0)
            return;
        if (slot == 1u) {                                 /* LOAD: at once (SAVE + OCT- brings the sound back), once a turn */
            if (!same_turn(EN_K2)) {
                if (up_used(ui.uslot))
                    snd_undo(TSEL, NK_USER);              /* (the drums: none; up_ui says DRUM VOICE: NO SOUND) */
                up_ui(0, ui.uslot);
            }
            return;
        }
        ask_set(ASK_UP, (slot - 1u) | (uint32_t)ui.uslot << 2,   /* (wave 8) ERASE, SAVE write flash: they ask; hold SAVE */
                slot == 2u ? Q_UERASE : up_used(ui.uslot) ? Q_USAVE : Q_USAVE0);
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min)
        return;
    if (pg->scope == SC_GLOBAL && (id == G_CLRSEQ || id == G_INITSND)) {   /* (SAVE > TOOLS) turned right: done at once (28 Nov
                                                         * 2026, Ben: undone, not asked), once a turn */
        if (!same_turn(EN_K1 + slot) && steps > 0)
            go_do(id);
        return;
    }
    v = d->names == ESYNC_NAMES || d->names == N_IBITS || d->names == N_IRATE ? names_turn(d, *vp, steps)   /* (a name a detent) */
                                    : clamp(*vp + accel(EN_K1 + slot, steps, d->max - d->min), d->min, d->max);
    *vp = (int16_t)v;
    if (pg->scope == SC_TRACK && (id == P_ROOT || id == P_SCALE) && !is_drum(TSEL)) {
        uint32_t i;                                       /* (wave 9) ARP > KEY: the song's key and scale, every synth voice's
                                                         * (as the KEY layer, hold SEL, set them: its job now) */
        for (i = 0; i < NPART; i++)
            trk[i].p[id] = (int16_t)v;
    }
    if (pg->scope != SC_GLOBAL)
        ml_knob(TSEL, id);                                /* MIDI LEARN: this parameter (2.6) */
}
/* a GO done: TOOLS CLEAR and INIT at once (undone by SAVE + OCT-); MIDI LEARN's CLEAR once its question is confirmed */
static void go_do(uint32_t id)
{
    switch (id) {
    case G_CLRSEQ:
        voice_clear_now(song.sel);
        break;
    case G_INITSND:                                             /* (28 Nov 2026: was the engine's first factory preset)
                                                                 * the engine's defaults, then its INIT, dry */
        snd_undo(TSEL, NK_INIT);
        set_engine(TSEL->eng_req);
        apply_preset_to(TSEL, eng_init_preset(TSEL->eng_req));
        did_say("INIT", " LOADED", OV_SEL());
        ui.force = 1;
        break;
    case V_LCLEAR:                                              /* (review U5) GLO > MIDI 3 > CLEAR */
        if (ml_clear_all())
            work_say("LEARN", " CLEARED", OV_RED);
        else
            ui_message("NOTHING LEARNED");
        break;
    default:
        break;
    }
}

/* ---- (wave 8, Ben 22 Nov 2026: "One rule everywhere: one latch gesture, one keep-open gesture, one confirm gesture, no
 * double presses") THE CONFIRM. (Ben, 28 Nov 2026: "It should only check if I want to do something, if it can't be undone with
 * undo") Whatever erases or replaces for good asks first, in a white bar on the screen it was asked on: HOLD SAVE TO START
 * NEW, HOLD SAVE TO STORE PATTERN B, HOLD SAVE TO ERASE PRESET U07 (its words: ui.c QW). What undo brings back never asks.
 * Hold SAVE: a ring fills (HOLD_CLEAR_MS); full, it is done; let go before, nothing (the question stays). Any other
 * button, or another screen, drops the question; REC tapped drops it too (and records nothing). No second turn, no timing
 * to hit: it replaced "turn again within 1.5 s" (GO, USER, the kit), "the key again within 3 s" (SAVE + 5..8) and "KNOB 3
 * twice" (the lane's pads) */
static void ask_set(uint32_t kind, uint32_t arg, uint32_t q)   /* q: its words (ui.c QW) */
{
    char sub[12], b[24];
    ui.ask = (uint8_t)kind;
    ui.ask_arg = (uint8_t)arg;
    ask_q = (uint8_t)q;
    ask_sub(sub);
    q_fill(b, sizeof b, QW[q][0], sub);
    ui_say("HOLD SAVE TO ", b);
}
/* (the bank, Ben 22:45: "one live one and one dead one") SAVE > PROJECT's three actions, the standing way: a knob turned right,
 * then hold SAVE with the ring where something could be lost. KEEP into an empty bank: at once (nothing is lost); over a kept
 * project: it asks (red, the kept one is replaced). SWAP: asks with a white ring (nothing is lost: SWAP again goes back).
 * NEW: asks (red: the live project goes; the bank is untouched). Stopped only: a flash write stalls the audio */
static void bank_do(uint32_t op)
{
    static const char *const OK[3][2] = {{"COPIED", " TO SPARE"}, {"SWITCHED", " TO SPARE"}, {"NEW PROJECT", " STARTED"}};
    uint32_t np;
    int32_t bpm;
    char kit[9];
    int was = bank_summary(&np, &bpm, kit), rc = bank_op(op % 3u);
    if (rc == 0 && op % 3u == 2u && !was) {              /* (28 Nov 2026: the old one went into the empty bank first) */
        work_say("NEW,", " OLD ONE IS YOUR SPARE", OV_MIX);
        ui.force = 1;
        return;
    }
    if (rc == 0)                                         /* (a NEW over a kept spare: this one went for good) */
        work_say(OK[op % 3u][0], OK[op % 3u][1], op % 3u == 2u ? OV_RED : OV_MIX);
    else if (rc == -1 && op % 3u == 2u)
        work_say("NEW,", " NOT SAVED YET", OV_MIX);
    else
        ui_message(rc == 1 ? "SPARE IS EMPTY: COPY FIRST" : rc == 2 ? "STOP PLAYING FIRST" : rc == 3 ? "NO FLASH: NOTHING SAVED" :
                   rc == -2 ? "SAVE ERROR: SPARE AS BEFORE" : "SAVE ERROR: NOTHING CHANGED");
    ui.force = 1;
}
static void bank_ask(uint32_t op)
{
    uint32_t np;
    int32_t bpm;
    char kit[9];
    int full = bank_summary(&np, &bpm, kit);
    if (song.playing || transport_req) {
        ui_message("STOP PLAYING FIRST");
        return;
    }
    if (op == 0u && !full)
        bank_do(0);
    else if (op == 0u)
        ask_set(ASK_BANK, 0, Q_COPY);
    else if (op == 1u && !full)
        ui_message("SPARE IS EMPTY: COPY FIRST");
    else if (op == 1u)
        ask_set(ASK_BANK, 1, Q_SWITCH);
    else if (!full)                                     /* (28 Nov 2026) NEW: the old one saved into the empty bank first */
        ask_set(ASK_BANK, 2, Q_NEWSP);
    else                                                /* the bank full: the live project and its A to D go */
        ask_set(ASK_BANK, BANK_NEW_FULL, Q_NEWER);
}
/* (wave 10, Ben: "Holding - and edit should clear the whole voice"; 28 Nov 2026, 20:51: "Would be better if it just did it and
 * there was a one step undo history") THE VOICE CLEARED, AT ONCE: its pattern (steps, locks, nudges, conditions) and its
 * latched arp chord; the sound stays. Hold EDIT (or SEQ) + OCT-, SAVE > TOOLS CLEAR. One undo (SAVE + OCT-). Nothing in it:
 * NOTHING TO CLEAR, and the undo stays as it was */
static void steps_wipe(track_t *t)
{
    fm1_irq_off();
    track_defaults_steps(t);
    t->nheld = 0;                                         /* and the latched arp chord */
    t->arp_phys = 0;
    fm1_irq_on();
}
static void voice_clear_now(uint32_t ti)
{
    track_t *t = &trk[ti %= NTRK];
    if (!steps_used(t, 0, NSTEP) && !t->nheld) {
        ui_message("NOTHING TO CLEAR");
        msg_scr |= 0x8000u;
        now_kind = NK_EMPTY;
        return;
    }
    undo_mark(t, (undo_sess += 4u) | 3u);
    now_kind = NK_CLR;
    steps_wipe(t);
    did_say(UNDO_WHO[ti], " CLEARED", ti);
}
/* (28 Nov 2026) hold EDIT + OCT-: the first press clears the steps (above); a second, EDIT still held, RESETS the voice: the
 * sound too, back to the voice's own start (trk_def_sound: voice 1 JUNO poly, voice 2 the ACID bass, voice 3 JUNO poly, dry),
 * the mix, the pattern's parameters and the key as they are (ui.c reset_keeps). The same undo as the first press: one SAVE +
 * OCT- brings the steps and the sound back as they were before it. A third press: nothing more (the voice is at its start).
 * The drums: the first press only (their start is the kit: PRESETS on HOME) */
static void voice_clear_press(uint32_t ti)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t i;
    if (now_kind == NK_RESET || (now_kind == NK_CLR && ti >= NPART))
        return;                                           /* (reset already; the drums cleared already: nothing more) */
    if ((now_kind != NK_CLR && now_kind != NK_EMPTY) || (now_kind == NK_CLR && !now_holds(ti, NK_CLR))) {
        voice_clear_now(ti);                              /* (the first press: EDIT let go since the last, layers_input; or
                                                           * something else done since) */
        return;
    }
    if (ti >= NPART)
        return;
    if (now_kind == NK_EMPTY)                             /* (nothing was cleared: this press's own undo) */
        undo_mark(t, (undo_sess += 4u) | 3u);
    now_kind = NK_RESET;
    undo_snd_take(t);
    steps_wipe(t);
    for (i = 0; i < P_COUNT; i++)                         /* the sound's own parameters to their defaults, then the start */
        if (!reset_keeps(i) && (i < P_E0 || i > P_E7))
            t->p[i] = TP[i].def;
    mx_clear_sound(ti);
    mxt[ti].spice = 0;
    trk_def_sound(t, ti);
    sync_reload = 1;
    did_say(UNDO_WHO[ti], " RESET", ti);
}
static void ask_drop(void)
{
    if (!ui.ask)
        return;
    ui.ask = 0;
    ui.msg_t = 0;
    ui.force = 1;
}
static void ask_do(void)
{
    uint32_t kind = ui.ask, a = ui.ask_arg;
    ui.ask = 0;
    ui.msg_t = 0;
    switch (kind) {
    case ASK_GO:
        go_do(a);
        break;
    case ASK_UP:
        up_ui(a & 3u, a >> 2);
        break;
    case ASK_UKIT:                                        /* (wave 12) SAVE > KITS: LOAD, ERASE, SAVE over */
        ukit_do(a & 3u, (a >> 2) & 7u);                   /* (UK_ASK_STOP: ukit_do stops the transport first) */
        break;
    case ASK_BANK:                                        /* (the bank) KEEP over a kept one, SWAP, NEW */
        bank_do(a);
        break;
    case ASK_STORE: {
        char b[12] = "PATTERN A";
        b[8] = (char)('A' + (a & 3u));
        section_store(a & 3u);
        work_say(b, " STORED", OV_MIX);
        break;
    }
    default:
        break;
    }
    ui.force = 1;
}

static void edit_param(uint32_t slot, int32_t steps) { edit_param_pg(cur_page(), slot, steps); }

/* SLOOP 2.6: the MIDI keyboard's notes as the UI sees them (seq.c step_in_q), every frame: recording, armed or in a free
 * take, a note for another track than the one recording says which one it plays (once a take). The notes themselves
 * sound, and set the GRID's pen, in seq.c (the old STEP page's entry is gone: REVIEW.md 2, 21 Nov 2026) */
static void midi_entry(void)                              /* (top of ui_input: every frame) */
{
    int rec_arm = (song.rec & ~REC_LANE) || (rec_wait && !rec_lane);   /* (2.6) recording or armed: on which track (wave 14:
                                                         * the lane's take: none) */
    uint32_t rec_trk = song.sel % NTRK;
    static uint8_t rh_st, rh_trk;                         /* its hint: 0 off, 1 not said yet, 2 said (or not needed) */
    if (!rec_arm)
        rh_st = 0;
    else if (!rh_st || rh_trk != rec_trk)
        rh_st = 1, rh_trk = (uint8_t)rec_trk;
    if (step_in_lost) {                                   /* (the queue overflowed: what is in it is unknown: dropped) */
        step_in_lost = 0;
        step_in_r = step_in_w;
    }
    while (step_in_r != step_in_w) {
        uint32_t ev = step_in_q[step_in_r % STEP_IN_Q], tr = (ev >> 8) % NTRK;
        step_in_r++;
        if (sr_on && tr == song.sel)                      /* (PHEBUS) STEP REC: the note goes on the GRID (ui_grid.c) */
            sr_event(ev & 127u, (ev >> 7) & 1u);
        if (!(ev & 0x80u))
            continue;
        if (rh_st == 1u && tr != rec_trk) {               /* (2.6, a YouTube comment) the keyboard plays another track
                                                         * than the one recording: nothing is recorded, say why (once a
                                                         * take, and not when MIDI plays that track too: an external
                                                         * sequencer on the other tracks does not flash it) */
            char b[2] = {(char)('1' + tr), 0};
            ui_say("MIDI PLAYS VOICE ", b);
            rh_st = 2;
        } else if (rec_arm && tr == rec_trk) {
            rh_st = 2;
        }
    }
}

/* HOME: tap on release (held, nothing: no second time). t0 = press time | 1, bit 1 = swallowed (then the release is no
 * tap) */
enum { BT_NONE, BT_TAP };
static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now)
{
    uint32_t tap;
    if ((fm1_in.buttons >> panel.btn[label]) & 1u) {
        if (!*t0)
            *t0 = (now | 1u) & ~2u;
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

/* a layer button tapped (pressed and let go, nothing touched): (wave 9, Ben 23 Nov 2026) its group's first category, on it
 * already its next category (ui_nav.c). Held, the layer (PERFORM, ERASE, ROLL, STEPS, MIX, PATTERN): a shortcut or a
 * performance layer only */
static void layer_tap(uint32_t layer)
{
    static const uint8_t BTN[LY_COUNT] = {NB, B_FX, B_EDIT, B_ARP, B_SEQ, B_SCL, B_GLO, B_SAVE, B_ENV, B_LFO};
    if (layer == LY_SEQ && sr_on)
        return;                                           /* (STEP REC: SEQ is the rest, ui_grid.c sr_input) */
    nav_button(BTN[layer % LY_COUNT]);
}

/* a layer locked open (wave 8, Ben 22 Nov 2026: "one keep-open gesture ... nothing deeper than a hold"): ANY layer button
 * held HOLD_MS (0.4 s, when its screen shows: the one threshold) without touching anything, then let go: the layer stays (LOCK),
 * both hands free for the keys and the knobs. Any other button but PLAY, REC and OCT- / OCT+ lets it go, the same button too (and does only that:
 * its press is eaten). (Until wave 7 GLO and FX did this and every layer also stayed with HOME tapped while held: that
 * second gesture, a chord, is gone) */
static uint8_t home_eat;                                  /* HOME pressed to unlock: its tap is eaten */
static void layer_unlock(void)
{
    if (ly_lock != LY_PLAY) {
        ly_lock = LY_PLAY;
        ui.force = 1;
    }
}

/* #39 of Felucca: a layer that showed lets go; KNOB 1..4 belong to no page for LY_QUIET_MS after (the knob still
 * turning as the button comes up is the layer's, not the page's under it). fm1_ms | 1, 0 = none */
#define LY_QUIET_MS 250u
static uint32_t ly_quiet_t;
static uint8_t ly_held_now;                               /* (the layer held or kept open this frame, LY_PLAY none) */
static uint8_t seq_fill;                                  /* (wave 10) the FILL PLAY holds while SEQ is held */
static uint32_t ly_prev_b;                                /* the buttons last frame (a press of OCT- OCT+ PLAY SEL under a layer) */
static int ly_quiet(void)
{
    if (ly_quiet_t && fm1_ms - (ly_quiet_t & ~1u) >= LY_QUIET_MS)
        ly_quiet_t = 0;
    return ly_quiet_t != 0;
}
/* the layers, once a frame: which one is held (or locked), the taps on release, its keys and knobs.
 * Returns 1 while one is held or locked (the page does not take the knobs then) */
static int layers_input(uint32_t note_edges, uint32_t *pressed, uint32_t home)
{
    static uint8_t down[LY_COUNT], used[LY_COUNT];
    static uint32_t t0[LY_COUNT];
    uint32_t l, now = fm1_ms, held = LY_PLAY, eat = 0, was_lock = ly_lock != LY_PLAY, prevh;
    ly_eat &= fm1_in.buttons;                             /* (a press the menu took: eaten only while it is still down) */
    ly_eatm = ly_eat;                                     /* (seq.c: an eaten button is no layer for the keys either) */
    if (ui.ask || ui.hold_kind)                           /* (wave 10: SAVE down with a question: the confirm's, not a layer) */
        ly_eat |= ly_bit[LY_SAVE] & fm1_in.buttons;
    if (ly_lock != LY_PLAY) {
        uint32_t ly_lock_was = ly_lock;
        uint32_t keep = 1u << panel.btn[B_PLAY] | 1u << panel.btn[B_REC] | 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP] |
                        (map_lyr || ly_lock == LY_GLO ? 1u << panel.btn[B_SCL] : 0u);   /* (wave 11: kept open mapping, SEL
                                                          * flips the source; review of 1.0.15: the kept mixer's SEL its pans, as
                                                          * with GLO held) */
        uint32_t close = *pressed & ~keep;
        if (close) {
            if (close & 1u << panel.btn[B_HOME])
                home_ret_take();                          /* (HOME's run begins with the layer still kept open: the
                                                           * screensaver, opened next, comes back to it) */
            layer_unlock();
            if (close & 1u << panel.btn[B_HOME])
                home_eat = 1;
            eat = close & (ly_bit[ly_lock_was % LY_COUNT] | 1u << panel.btn[B_HOME]);   /* (review of 1.0.15, Ben 4 Dec 2026:
                                                          * "the closing press also does its job": any other button closes the
                                                          * kept layer and does what it does; only the layer's own button and
                                                          * HOME just close it) */
            *pressed &= ~eat;
        }
    }
    for (l = LY_FX; l < LY_COUNT && (!down[l] || (l == LY_ARP && is_drum(TSEL))); l++)
        ;
    prevh = l < LY_COUNT ? l : LY_PLAY;                   /* (the layer held last frame, if any) */
    for (l = LY_FX; l < LY_COUNT; l++) {
        uint32_t d = (fm1_in.buttons & ly_bit[l] & ~ly_off) != 0u;   /* (STEP REC: SEQ and ARP are no layers) */
        if (d && !down[l] && ly_bit[l] &&
            ((prevh != LY_PLAY && prevh != l && !was_lock && !combo_live(HC_LY(prevh), LAYER_BTN[l])) ||
             (kb_grid && (sg_held || (stl_held && stl_shown())) && !combo_live(HC_STEPS, LAYER_BTN[l])))) {
            ly_eat |= ly_bit[l];
        }                          /* (wave 11: a button with nothing to do with what is held (a layer, a
                                                         * step) does nothing, as its light says: dark) */
        if (ly_eat & ly_bit[l])
            d = 0;                                        /* (wave 10: SAVE pressed or held for the confirm: no layer, no tap,
                                                         * until it is let go; wave 11: any button eaten) */
        if (d && !down[l]) {
            t0[l] = now;
            used[l] = (uint8_t)((eat & ly_bit[l]) != 0u || (ly_eat & ly_bit[l]) != 0u);   /* (the press that unlocked, or
                                                         * one the menu took: not a tap) */
            ly_eat &= ~ly_bit[l];
        }

        if (d && (note_edges || (*pressed & ~ly_bit[l])))
            used[l] = 1;                                  /* a key or another button while held: not a tap */
        if (!d && down[l] && !used[l] && now - t0[l] < HOLD_MS && !ui.menu)
            layer_tap(l);                                 /* (Ben, 26 Nov 2026: let go before HOLD_MS, nothing touched: a
                                                           * tap, always, even if its layer had begun to show) */
        if (!d && down[l] && !used[l] && now - t0[l] >= HOLD_MS && ly_lock == LY_PLAY && !ui.menu &&
            !ui.hold_kind && l == LY_ARP && !is_drum(TSEL)) {
            nav_go(CT_KEY, nav_list(CT_KEY, 0) - 1u);     /* (Ben, 30 Nov 2026: "the long press for arp took you to the chord
                                                           * page", picker "Last page"; a synth voice's ARP held HOLD_MS, nothing
                                                           * used (no OCT-, OCT+, PRESETS, key or step), let go: KEY's last
                                                           * page, PROG (3/3) on voice 1, FOLLOW (4/4) on 2 and 3. Used, it is
                                                           * momentary as ever. The drums' ARP hold stays open as before) */
            ui.force = 1;
        } else if (!d && down[l] && !used[l] && now - t0[l] >= HOLD_MS && ly_lock == LY_PLAY && !ui.menu &&
            !ui.hold_kind && !(l == LY_ARP && is_drum(TSEL))) {
            ly_lock = (uint8_t)l;                      /* held until its screen showed, nothing touched: it stays (Ben,
                                                           * 28 Nov 2026: the screen is the cue, so it is true then); any
                                                           * other button, or the same again, lets it go */
            ui.force = 1;
        }
        down[l] = (uint8_t)d;
        if (d && held == LY_PLAY && !(l == LY_ARP && is_drum(TSEL)))   /* (review of 1.0.15, Ben 4 Dec 2026: the drums' ARP
                                                          * held does nothing, no empty layer; tapped it is its page as ever) */
            held = l;
    }
    if (held == LY_PLAY && ly_lock != LY_PLAY) {
        held = ly_lock;
        used[held] = 1;
    }
    {   /* (wave 11) LFO or ENV held on a synth voice's sound page: HOLD TO MAP (ui_map.c); the page stays, no layer shows */
        uint32_t mp = (held == LY_LFO || held == LY_ENV) && map_ok_for(held) ? held : 0u;
        if (mp != map_lyr) {
            if (map_lyr && !mp && map_vis)
                ly_quiet_t = fm1_ms | 1u;                 /* (as a layer let go: the knobs' last turns are not the page's) */
            map_lyr = (uint8_t)mp;
            map_vis = 0;
            ui.force = 1;
        }
    }
    if (held != LY_EDIT && now_kind <= NK_RESET)
        now_kind = NK_NONE;                               /* (EDIT let go: its next OCT- clears again, voice_clear_press) */
    if (held != LY_PLAY && held != ui.layer && ui.layer != LY_PLAY)
        ui.layer = (uint8_t)held;                         /* (from one layer straight to another) */
    for (l = LY_FX; l < LY_COUNT; l++)
        if (down[l] && l != held && held != LY_PLAY)
            used[l] = used[held] = 1;                     /* (two layer buttons down at once: neither is a tap) */
    ly_held_now = LY_PLAY;
    if (held == LY_PLAY) {
        ly_prev_b = fm1_in.buttons;
        while (lk_r != lk_w) {                            /* a key let go after its layer: its release only */
            uint32_t e = lk_q[lk_r % LKQ];
            lk_r++;
            if ((e >> 8) == KB_GRID) {                    /* the GRID: a step key (its release always) */
                if (!((e >> 7) & 1u) || grid_keys_on())
                    grid_key(e & 31u, (e >> 7) & 1u);
            } else if (!((e >> 7) & 1u)) {
                layer_key(e >> 8, e & 31u, 0);
            }
        }
        mix_pan = 0;                                      /* (the mixer closed: its knobs are the levels again) */
        if (seq_fill) {                                   /* (SEQ let go with PLAY still down: the fill ends) */
            seq_fill = 0;
            fill_held = 0;
        }
        if (ui.layer != LY_PLAY) {
            ly_quiet_t = fm1_ms | 1u;                     /* a layer shown lets go: KNOB 1..4 quiet a while (#39) */
            ui.layer = LY_PLAY;
            ui.force = 1;                                 /* the page comes back */
        }
        ui.step_sess = 0;
        return 0;
    }
    ui.layer_used = used[held];
    ly_held_now = (uint8_t)held;
    while (lk_r != lk_w) {                                /* the keys of SEQ, SEL, GLO (seq.c) */
        uint32_t e = lk_q[lk_r % LKQ];
        lk_r++;
        used[held] = 1;
        layer_key(e >> 8, e & 31u, (e >> 7) & 1u);
    }
    layer_knobs(held);
    {   /* (28 Nov 2026) PRESETS: the held button's pair, relative (it was MASTER's; with a layer held PRESETS browsed nothing) */
        int32_t s = panel_enc(EN_PRESET);
        if (s)
            pair_turn(held, s);
    }
    if (mp_used)                                          /* (PRESETS turned, its pair) */
        ui.layer_used = 1, mp_used = 0;
    if (ui.layer_used)
        used[held] = 1;
    if (map_lyr) {                                        /* (mapping: the page stays; the MAP view once it is a hold, not a
                                                           * tap: a knob or SEL used, or held HOLD_MS) */
        uint32_t v = used[held] || ui.layer_used || now - t0[held] >= HOLD_MS;
        if (v != map_vis)
            map_vis = (uint8_t)v, ui.force = 1;
    } else if (ui.layer == LY_PLAY && (used[held] || now - t0[held] >= HOLD_MS)) {
        ui.layer = (uint8_t)held;                         /* show it (not for a tap) */
    }
    {   /* (wave 10, Ben: "I don't mind the octave button working as + and -") OCT- and OCT+ with a layer held: its minus and
         * plus (layer_pm names them on its screen); PLAY with SEQ held: the FILL */
        uint32_t ob = 1u << panel.btn[B_OCTDN], pb = 1u << panel.btn[B_OCTUP], yb = 1u << panel.btn[B_PLAY];
        uint32_t sb = 1u << panel.btn[B_SCL];
        uint32_t b = fm1_in.buttons & (ob | pb | yb | sb), press = b & ~ly_prev_b, seq_down = (fm1_in.buttons & ly_bit[LY_SEQ]) != 0u;
        ly_prev_b = b;                                    /* (wave 11: kept every frame, a layer held or not: OCT- already
                                                           * down when a layer starts is no press of it) */
        if (press & sb)
            used[held] = 1;
        if (press & (ob | pb))
            used[held] = 1;
        switch (held) {
        case LY_FX:                                       /* PERFORM: OCT+ latches the pads held (a pad pressed with OCT+ held:
                                                           * seq.c); OCT- lets the held pads' latches go, or every latch */
            if ((press & pb) && combo_live(HC_LY(LY_FX), B_OCTUP)) {
                fm1_irq_off();
                perf_latch_held();
                fm1_irq_on();
                ui.force = 1;
            }
            if ((press & ob) && combo_live(HC_LY(LY_FX), B_OCTDN)) {
                uint32_t mine = perf.held & perf.lat;
                fm1_irq_off();
                if (mine)
                    perf.lat &= ~mine;
                else
                    perf_unlatch();
                fm1_irq_on();
                ui_message(mine ? "LATCH OFF: HELD PADS" : "LATCH OFF");
            }
            break;
        case LY_SEQ:                                      /* PLAY: FILL while held (a latched one: off); OCT+ with PLAY held
                                                           * latches it, OCT- lets it go; else OCT- clears the voice's
                                                           * steps (EDIT + OCT-'s question; 28 Nov 2026), OCT+ doubles */
            if ((press & yb) && seq_down) {             /* (review of 1.0.15: the FILL only while SEQ is held; kept open, PLAY
                                                           * starts and stops) */
                used[held] = 1;
                if (fill_lat) {
                    fill_lat = 0;
                    ui_message("FILL OFF");
                } else {
                    seq_fill = 1;
                    fill_held = 1;
                }
            } else if (seq_fill && !(b & yb)) {
                seq_fill = 0;
                fill_held = 0;
            }
            if ((b & yb) && seq_down) {
                if ((press & pb) && combo_live(HC_LY(LY_SEQ), B_OCTUP)) {
                    fill_lat = 1;
                    ui_message("FILL LATCHED");
                } else if ((press & ob) && combo_live(HC_LY(LY_SEQ), B_OCTDN)) {
                    fill_lat = 0;
                    ui_message("FILL OFF");
                }
            } else if (press) {
                if ((press & ob) && stl_shown())
                    stl_pads_clear_ask();                 /* (Ben, 28 Nov 2026: "Hold SEQ + OCT- clears the pads on STUT", as
                                                           * its KNOB 3, one undo; OCT+: nothing here) */
                else if ((press & ob) && combo_live(HC_LY(LY_SEQ), B_OCTDN))
                    voice_clear_now(song.sel);            /* (at once; OCT- again here: nothing more, RESET is EDIT's) */
                else if ((press & pb) && combo_live(HC_LY(LY_SEQ), B_OCTUP))
                    seq_double();
            }
            ui.force |= (press & yb) != 0u;
            break;
        case LY_ARP:                                      /* the selected voice's pattern a semitone down / up */
            if ((press & (ob | pb)) && combo_live(HC_LY(LY_ARP), (press & pb) ? B_OCTUP : B_OCTDN)) {
                pattern_transpose(TSEL, (press & pb) ? 1 : -1);
                work_say("PATTERN", (press & pb) ? " +1 SEMITONE" : " -1 SEMITONE", OV_SEL());
            }
            break;
        case LY_EDIT:                                     /* OCT-: clear the voice at once; again: reset it */
            if ((press & ob) && combo_live(HC_LY(LY_EDIT), B_OCTDN))
                voice_clear_press(song.sel);
            break;
        case LY_LFO:
        case LY_ENV:                                      /* (wave 11) mapping: SEL the other LFO / envelope, OCT- this source's
                                                           * mappings on this page off */
            if ((press & sb) && combo_live(HC_LY(held), B_SCL)) {
                if (is_drum(TSEL))
                    ;                                     /* (the drums: one LFO a sound, nothing to flip) */
                else if (held == LY_LFO)
                    map_lfo2 = (uint8_t)!map_lfo2;
                else
                    map_fenv = (uint8_t)!map_fenv;
                ui.force = 1;
            }
            if ((press & ob) && combo_live(HC_LY(held), B_OCTDN))
                map_remove();
            break;
        case LY_GLO:                                      /* (wave 13) the mixer: SEL its second page (the pans), OCT- every mute
                                                           * and solo off (OCT+ is held with a key: ui_layers.c layer_key) */
            if ((press & sb) && combo_live(HC_LY(LY_GLO), B_SCL)) {
                mix_pan = (uint8_t)!mix_pan;
                ui.force = 1;
            }
            if ((press & pb) && glo_mkey_held())        /* (review of 1.0.15: a key held, then OCT+: its mute a solo, as OCT+
                                                           * then the key; either order) */
                glo_solo_late();
            if ((press & ob) && combo_live(HC_LY(LY_GLO), B_OCTDN)) {
                uint32_t i;
                fm1_irq_off();
                drum_mute = drum_solo = 0;
                song.solo = 0;
                for (i = 0; i < NTRK; i++)
                    trk[i].p[P_MUTE] = 0;
                fm1_irq_on();
                ui_message("MUTES AND SOLOS OFF");
            }
            break;
        case LY_SAVE:                                     /* OCT- undo, OCT+ redo (it was EDIT's) */
            if ((press & ob) && combo_live(HC_LY(LY_SAVE), B_OCTDN))
                undo_say(0, undo_swap(0));
            else if ((press & pb) && combo_live(HC_LY(LY_SAVE), B_OCTUP))
                undo_say(1, undo_swap(1));
            break;
        default:
            break;
        }
    }
    return 1;
}

/* the REC screen while armed (ui_studio.c rec_screen_draw): KNOB 3 START note / count (a setting of the FM-1: panel.c
 * lights_word, saved once stopped). (Wave 8: its KNOB 2 STEPS was the pattern's length a second time, hold SEQ's: gone)
 * (5 Dec 2026) KNOB 4 QUANT: how far a note played live is pulled onto its step, 0 % (as played, the default) .. 100 %, 5 % a
 * click (seq.c rec_quant; a setting of the FM-1 too: project.c persist) */
static void rec_knobs(void)
{
    int32_t s;
    panel_enc(EN_K1);
    panel_enc(EN_K2);
    if ((s = panel_enc(EN_K3)) != 0) {
        rec_count = (uint8_t)(s > 0);
        settings_later = 1;
        ui.hot_col = 2, ui.hot_t = 40;
    }
    if ((s = panel_enc(EN_K4)) != 0) {
        rec_quant = (uint8_t)clamp((int32_t)rec_quant + 5 * s, 0, 100);
        settings_later = 1;
        ui.hot_col = 3, ui.hot_t = 40;
    }
}

/* REC: acts on the press (no lag), and (wave 10, Ben: "I don't like the record button taking things away") only records:
 * held it clears nothing and confirms nothing. THE CONFIRM is SAVE's ("wouldn't save be the logical confirm button"): with a
 * question showing, SAVE held fills the ring (from its press; SAVE already held when the question came, as for a pattern
 * store: from then); full, it is done; let go before, nothing (tapped: the question goes) */
static void holds_input(uint32_t pressed, uint32_t now_ms)
{
    uint32_t rb = 1u << panel.btn[B_REC], sb = 1u << panel.btn[B_SAVE];
    uint32_t save_down = (fm1_in.buttons & sb) != 0u;
    static uint32_t save_t0;
    static uint8_t ring_pressed;                          /* the ring started by SAVE's press (not SAVE held already) */
    if (pressed & sb)
        save_t0 = now_ms;
    if (pressed & rb) {
        if (sr_on)                                        /* (PHEBUS) a synth track's GRID: STEP REC ends; */
            sr_set(0);
        else if (sr_here() && !song.playing && !song.rec && !rec_wait)
            sr_set(1);                                    /* stopped, it starts (playing: live, as ever) */
        else
            rec_toggle();
    }
    if (ui.ask && save_down && !ui.hold_kind && !ui.menu) {   /* the ring starts */
        ring_pressed = (uint8_t)((pressed & sb) != 0u);
        ui.hold_kind = 3;
        ui.hold_t0 = now_ms;
        ui.force = 1;
    }
    if (ui.hold_kind == 3u) {
        if (!ui.ask) {
            ui.hold_kind = 0;
            ui.force = 1;
        } else if (save_down && now_ms - ui.hold_t0 >= HOLD_CLEAR_MS) {
            ui.hold_kind = 0;
            ask_do();
        } else if (!save_down) {
            ui.hold_kind = 0;                             /* let go before: nothing (a tap: the question goes too) */
            if (ring_pressed && now_ms - save_t0 < HOLD_MS)
                ask_drop();
            ui.force = 1;
        }
    }
}

/* ---- (wave 10, Ben 23 Nov 2026, 09:08: "Couldn't you free up a lot of the oct + and - bindings by making the actully oct +-
 * keys require a double tap to change octave. Then have the + and - function according to whatever is on screen?"; picker
 * "Double tap for octave") OCT- AND OCT+ ARE MINUS AND PLUS. A single tap is always the screen's minus / plus, acting at once:
 *   a page of steps before / after (the GRID, the drum screen, the STUTTER lane), the pattern before / after (SEQ > A-D), the
 *   step before / after (STEP REC), the sound before / after (the drums' CHROMATIC), the preset (SAVE > PRESETS) or slot (SAVE
 *   > USER) before / after, else the control last touched on this page (KNOB 1..4, or SELECT) one fine step down / up;
 *   nothing on HOME, the screensaver, the REC screen, or a page where nothing was touched yet (and no legend then).
 * A DOUBLE TAP (the same button again within DTAP_MS of the first press) changes the octave instead (CHROMATIC: its keys'
 * octave), the one exception to the no-double-press rule (Ben's choice): the second press takes back what the first did, so
 * nothing waits for a second press and the single tap never lags. Both at once: octave 0. With something held: minus removes
 * (a step: ui_grid.c; a key: seq.c oct_erase; a layer's own: layers_input), and no double tap.
 * (Ben, 26 Nov 2026: "Wait 0.3 s on load pages") where a single tap loads something (SAVE > PRESETS, SEQ > A-D while
 * stopped), taking it back could not bring an edited sound back: there the tap waits out DTAP_MS and acts only if no second
 * tap came (dt_load_tick, each frame); a double tap there loads nothing. Another button first: the tap acts at once */
#define DTAP_MS 300u
static uint8_t pm_touch = 0xFF, pm_touch_pg = 0xFF;     /* the control last touched on page pm_touch_pg: KNOB 1..4, 4 SELECT */
static int8_t pm_did_k = -1, pm_did_d;                  /* the fine step a first tap took (the second takes it back) */
static uint8_t dt_btn = 0xFF;                           /* the button of the last single tap (0 OCT-, 1 OCT+), its time */
static uint32_t dt_t;
static struct {
    uint8_t cursor, bank, dcur, stlpg, lane, uslot;
    int8_t req, sec, chr;
    uint8_t load;                                       /* (a load page's tap waiting out DTAP_MS: DT_LOAD | up << 1 | DT_AD; in
                                                         * the byte before slen that was padding: no RAM) */
    int16_t slen;
    uint32_t ppos;
} dt_s;
static void pm_edit(uint32_t k, int32_t d)               /* KNOB k one fine step (no acceleration: a tap is one step) */
{
    ui.enc_t[EN_K1 + (k & 3u)] = fm1_ticks() - 0x7FFFFFFFu;
    edit_param(k, d);
}
#define DT_LOAD 1u
#define DT_AD 4u                                        /* (SEQ > A-D; else SAVE > PRESETS) */
static void dt_load_fire(void)                          /* a load page's waiting tap: done now (on the page it was made on) */
{
    uint32_t l = dt_s.load, k, n;
    int32_t d = (l & 2u) ? 1 : -1, p;
    dt_s.load = 0;
    if (!l || ui.menu || vis_shown())
        return;
    if (l & DT_AD) {
        if (on_drum_page() && !sg_held && nav_cat(&k, &n) == CT_PATTS) {
            p = patt_shown();
            patt_pick(clamp((p < 0 ? 0 : p) + d, 0, 3));
        }
    } else if (cur_page()->graph == GR_BROWSE) {
        pm_edit(0, d);
    }
}
static void ad_tap(uint32_t up)                         /* SEQ > A-D's -/+ (ui_grid.c, ui_drum.c): stopped, a load: it waits */
{
    int32_t p;
    if (!song.playing && !transport_req) {
        dt_s.load = (uint8_t)(DT_LOAD | (up ? 2u : 0u) | DT_AD);
        return;
    }
    p = patt_shown();                                   /* (playing: queued, and a double tap takes it back: at once) */
    patt_pick(clamp((p < 0 ? 0 : p) + (up ? 1 : -1), 0, 3));
}
static void dt_load_tick(uint32_t pressed)              /* each frame: the window passed with no second tap, or another button */
{
    if (dt_s.load && (fm1_ms - dt_t >= DTAP_MS || (pressed & ~(BTN_BIT(B_OCTDN) | BTN_BIT(B_OCTUP)))))
        dt_load_fire();
}
static int pm_go_id(uint32_t id)
{
    return id == G_LOAD || id == G_SAVE || id == G_CLRSEQ || id == G_INITSND || id == G_NEWPRJ || id == V_MK4 || id == V_CALIB ||
           id == V_ABOUT || id == V_LCLEAR || id == V_LOAD;
}
static void dt_save(void)
{
    uint32_t total;
    dt_s.cursor = ui.cursor, dt_s.bank = ui.bank, dt_s.dcur = drum_cursor, dt_s.stlpg = stl_pg, dt_s.lane = drum_lane;
    dt_s.uslot = ui.uslot, dt_s.req = live_req, dt_s.sec = live_sec, dt_s.chr = drum_chr_oct, dt_s.slen = TSEL->p[P_SLEN];
    dt_s.ppos = is_drum(TSEL) ? 0u : preset_pos(&total);
    pm_did_k = -1;
}
static void dt_revert(void)                             /* what the first tap did, taken back */
{
    uint32_t total;
    ui.cursor = dt_s.cursor, ui.bank = dt_s.bank, drum_cursor = dt_s.dcur, stl_pg = dt_s.stlpg, drum_lane = dt_s.lane;
    ui.uslot = dt_s.uslot;
    if (TSEL->p[P_SLEN] != dt_s.slen) {                 /* (a page added by OCT+ on the last: off again) */
        TSEL->p[P_SLEN] = dt_s.slen;
        sync_reload = 1;
    }
    if (!is_drum(TSEL) && preset_pos(&total) != dt_s.ppos && total)
        preset_go(dt_s.ppos);
    if (live_req != dt_s.req) {
        fm1_irq_off();
        live_req = dt_s.req;
        fm1_irq_on();
    }
    if (live_sec != dt_s.sec && dt_s.sec >= 0 && !song.playing)
        section_load((uint32_t)dt_s.sec);
    if (pm_did_k == 4)
        sel_turn(-pm_did_d);
    else if (pm_did_k >= 0)
        pm_edit((uint32_t)pm_did_k, -pm_did_d);
    pm_did_k = -1;
    ui.force = 1;
}
static void pm_octave(uint32_t up)                      /* the double tap */
{
    char b[4];
    int32_t o;
    if (on_drum_page() && is_drum(TSEL) && drum_keys == DK_CHROM) {
        drum_chr_oct = (int8_t)clamp(drum_chr_oct + (up ? 1 : -1), -2, 2);
        o = drum_chr_oct;
    } else {
        song.octave = (int8_t)clamp(song.octave + (up ? 1 : -1), -3, 3);
        o = song.octave;
    }
    b[0] = o > 0 ? '+' : 0;
    fmt_int(b + (o > 0), o);
    ui_say("OCTAVE ", b);
}
static uint32_t pm_input(uint32_t pressed)
{
    uint32_t ob = BTN_BIT(B_OCTDN), pb = BTN_BIT(B_OCTUP), both = ob | pb, pr = pressed & both, up;
    if (!pr)
        return pressed;
    if ((fm1_in.buttons & both) == both) {              /* both: octave 0 */
        if (on_drum_page() && is_drum(TSEL) && drum_keys == DK_CHROM)
            drum_chr_oct = 0;
        else
            song.octave = 0;
        dt_btn = 0xFF;
        ui_say("OCTAVE ", "0");
        return pressed & ~both;
    }
    up = (pr & pb) != 0u;
    if (fm1_in.notes && !kb_grid && !sr_on) {           /* a key held: OCT- erases it (seq.c oct_erase); OCT+ nothing */
        dt_btn = 0xFF;
        if (!up)
            ui_message("ERASING WHILE HELD");
        return pressed & ~both;
    }
    if (sg_held || stl_held || rec_wait || ui.menu) {   /* (the screen's own: a step held, the REC screen, the menu) */
        dt_btn = 0xFF;
        return pressed;
    }
    if (dt_btn == up && fm1_ms - dt_t < DTAP_MS) {      /* the double tap: the first one taken back, the octave */
        dt_btn = 0xFF;
        dt_s.load = 0;                                  /* (a load page: the first tap never loaded, nothing loads) */
        dt_revert();
        pm_octave(up);
        return pressed & ~both;
    }
    dt_load_fire();                                     /* (the other button's tap, still waiting: done first) */
    dt_save();
    dt_btn = (uint8_t)up;
    dt_t = fm1_ms;
    return pressed;
}
/* a single tap on a page screen (the sound pages, ARP, GLO, SAVE, FX's MIX pages) */
static void pm_page_tap(uint32_t up)
{
    const page_t *pg = cur_page();
    int32_t d = up ? 1 : -1;
    int16_t *vp;
    const param_desc_t *dd;
    if (vis_shown() || pg->scope == SC_TRK || (is_drum(TSEL) && !page_for_drum(pg)))
        return;
    if (pg->graph == GR_BROWSE) {                       /* the preset before, after: once no second tap came (a load page) */
        dt_s.load = (uint8_t)(DT_LOAD | (up ? 2u : 0u));
        return;
    }
    if (pg->graph == GR_USER || pg->graph == GR_UKIT) { /* the slot before, after */
        if (!is_drum(TSEL) || pg->graph != GR_USER)
            pm_edit(0, d);
        return;
    }
    if (pg->graph == GR_SPATT) {                        /* (wave 11) the pattern before, after */
        pm_edit(0, d);
        return;
    }
    if (pg->graph == GR_PROJ)                           /* (the bank: three actions, nothing to step) */
        return;
    if (pm_touch == 0xFFu || pm_touch_pg != ui.page)
        return;
    if (pm_touch == 4u) {
        char a[10], b[10];
        int32_t r;
        uint16_t c;
        if (!sel_chip(a, &r, &c))
            return;
        sel_turn(d);
        sel_chip(b, &r, &c);
        if (!str_eq(a, b))
            pm_did_k = 4, pm_did_d = (int8_t)d;
        return;
    }
    if (pm_go_id(pg_id(pg, pm_touch)) || !(dd = page_desc(pg, pm_touch, &vp)) || !vp)
        return;
    {
        int32_t old = *vp;
        pm_edit(pm_touch, d);
        if ((dd = page_desc(pg, pm_touch, &vp)) != 0 && vp && *vp != old)
            pm_did_k = (int8_t)pm_touch, pm_did_d = (int8_t)d;
    }
}
/* what a single tap of OCT- / OCT+ does on the screen shown, as the legend's words (0: nothing; nav_tabs draws them) */
static void pm_words(const char **m, const char **p)
{
    static char lab[8];
    const page_t *pg;
    int16_t *vp;
    const param_desc_t *d;
    *m = *p = 0;
    if (map_vis) {                                      /* (wave 11) mapping: OCT- removes this source's mappings here */
        *m = "REMOVE";
        return;
    }
    if (ui.menu || ui.layer != LY_PLAY || rec_wait)
        return;
    if (on_drum_page()) {
        uint32_t k, n;
        if (stl_shown()) {
            if (stl_held)
                *m = "ERASE";
            else
                *m = *p = "STEPS";
            return;
        }
        if (sr_on) {
            *m = *p = "STEP";
            return;
        }
        if (sg_held) {
            *m = sg_oct_word();                         /* (review of 1.0.15: what the next OCT- does) */
            return;
        }
        if (is_drum(TSEL) && drum_keys == DK_CHROM) {
            *m = *p = "SOUND";
            return;
        }
        *m = *p = nav_cat(&k, &n) == CT_PATTS ? "PATT" : "STEPS";
        return;
    }
    pg = cur_page();
    if (vis_shown() || pg->scope == SC_TRK || (is_drum(TSEL) && !page_for_drum(pg)))
        return;
    if (pg->graph == GR_BROWSE || pg->graph == GR_USER || pg->graph == GR_UKIT) {
        if (pg->graph == GR_UKIT)
            *m = *p = "KIT";
        else if (!is_drum(TSEL))
            *m = *p = pg->graph == GR_BROWSE ? "SOUND" : "SLOT";
        return;
    }
    if (pg->graph == GR_SPATT) {
        *m = *p = "PATT";
        return;
    }
    if (pg->graph == GR_PROJ)
        return;
    if (pm_touch == 0xFFu || pm_touch_pg != ui.page)
        return;
    if (pm_touch == 4u) {
        char a[10];
        int32_t r;
        uint16_t c;
        if (sel_chip(a, &r, &c))
            *m = *p = "TYPE";
        return;
    }
    if (pm_go_id(pg_id(pg, pm_touch)) || !(d = page_desc(pg, pm_touch, &vp)) || !vp)
        return;
    te_upper(lab, d->label, 7);
    *m = *p = lab;
}

/* ---- the screensaver by itself (Ben, 26 Nov 2026, 19:40: "I'd prefer if pads stayed live under the screensaver but not if
 * it means having the screensaver show anything apart from art. I'd also love it if the screensaver faded up and on
 * automatically after 30s of inactivity of anything apart from the keyboard / performance, so the knobs, oct and nav panel
 * would wake the screensaver"). The idle time (ui.idle_t0) counts from the last turn of any knob of the panel (panel.c
 * knob_touched) or press of any of its buttons but PLAY and REC, and while one is held; the keys, MIDI and the transport do
 * not count. SAVER_IDLE_MS of it, and the screensaver fades up over the page as it is (VIS_OVER | VIS_AUTO): the page, the
 * keys' mode (PERFORM's pads, notes, the drums' pads, CHROMATIC; a GRID's steps play notes instead, never edited unseen) and a
 * layer kept open stay. Any knob, OCT or panel button wakes it, and only wakes it: the page as it was, the touch does nothing
 * more. PLAY and REC work as always and neither wake it nor count. GLO > DEVICE > SCREEN > SAVER: 30 S or OFF */
static uint32_t saver_btns(void) { return ((1u << 14) - 1u) & ~(BTN_BIT(B_PLAY) | BTN_BIT(B_REC)); }
static int saver_may_start(void)                        /* not over something the screen must show, nor mid-gesture */
{
    return !ui.saver_off && !vis_on && boot_t >= BOOT_END && !ui.menu && !ui.ask && !ui.hold_kind &&
           !ui.msg_t && !sr_on && !song.rec && !rec_wait && !ci_on && !map_lyr && !sg_held && !stl_held &&
           !(fm1_in.buttons & saver_btns()) && ly_lock != LY_EDIT && ly_lock != LY_SAVE &&
           (ui.layer == LY_PLAY || ui.layer == ly_lock);
}
static void saver_tick(uint32_t *pressed)
{
    uint32_t act = *pressed & saver_btns(), k;
    int32_t turned = 0;
    if (vis_on & VIS_AUTO) {
        for (k = 0; k < NE; k++)                         /* (the panel's knobs; a MIDI controller's turns stay the page's) */
            turned |= fm1_enc_take(panel.enc[k]);
        if (!act && !turned)
            return;
        ly_eat |= act;                                  /* the waking press: no layer, no tap, no OCT- erase while held */
        ly_eatm |= act;                                 /* (seq.c's own look at OCT-: before the screensaver goes) */
        ly_prev_b |= act;                               /* (no OCT or SEL press for a layer kept open) */
        if (act & BTN_BIT(B_HOME))
            ui.home_t0 |= 2u;                           /* (its release: no tap) */
        *pressed &= ~act;
        vis_on = 0;
        ui.force = 1;
        ui.idle_t0 = fm1_ms;
        return;
    }
    if (vis_shown() && !rec_wait) {                     /* HOME's screensaver: KNOB 1..4 and SELECT do nothing (the page under
                                                         * it, out of sight); ALGORITHM and PRESETS as ever */
        panel_enc(EN_SELECT);
        for (k = 0; k < 4u; k++)
            panel_enc(EN_K1 + k);
    }
    if (act || (fm1_in.buttons & saver_btns()))
        ui.idle_t0 = fm1_ms;
    if (fm1_ms - ui.idle_t0 >= SAVER_IDLE_MS && saver_may_start()) {
        vis_open();                                     /* (one at random, as HOME's: another than the last) */
        vis_on |= VIS_OVER | VIS_AUTO;
        vis_name_t = 0;                                 /* (the picture only: no name) */
        ui.idle_t0 = fm1_ms - SAVER_IDLE_MS;            /* (the fade counts from now: ui_vis.c vis_fade_k) */
    }
}
/* the screensaver over a layer kept open, none held (ui_draw.c: the picture, not the layer's screen) */
static int vis_over_lock(void)
{
    return vis_shown() && (vis_on & VIS_OVER) && !ui.hold_kind && ly_lock != LY_PLAY && ui.layer == ly_lock &&
           !(fm1_in.buttons & ly_bit[ly_lock % LY_COUNT]);
}
/* the setting in the settings' word (panel.c lights_word, bit 3) */
static uint32_t saver_off_get(void) { return ui.saver_off != 0u; }
static void saver_off_set(uint32_t off) { ui.saver_off = (uint8_t)(off != 0u); }

static void ui_input(void)
{
    kit_ui_tick();                                      /* (wave 12) the PRESETS readout's time; an old kit kept */
    uint32_t pressed = fm1_input_edges(0), notes = fm1_input_note_edges(), now = fm1_ticks(), id, b, k;
    uint32_t home = btn_hold(&ui.home_t0, B_HOME, now);   /* (wave 10: held, nothing: the menu is GLO's DEVICE only) */
    int32_t s;
    int layered;
    saver_tick(&pressed);                               /* (Ben, 26 Nov 2026: the screensaver by itself; woken: the touch eaten) */
    if (home_fx && song.sel != TRK_DRUM)
        home_fx = 0, ui.force = 1;                      /* (HOME's FX position sits over DR: another voice picked, it goes) */
    if (pressed || notes)
        big_touch(NE);                                  /* (28 Nov 2026: the big overlay goes; the touch does its job) */
    pat_hold_end();                                     /* (28 Nov 2026: CHAIN or a pick brought other steps in: holds end) */
    if ((vis_on & VIS_OVER) && vis_shown()) {           /* HOME's screensaver over a page: HOME (let go) closes it, the page and
                                                         * a layer kept open stay as they are (it never lets that layer go) */
        pressed &= ~BTN_BIT(B_HOME);
        if (home == BT_TAP) {
            vis_on = 0;
            ui.force = 1;
            home = BT_NONE;
        }
    }
    dt_load_tick(pressed);                              /* (Ben, 26 Nov 2026: a load page's single tap, once 0.3 s passed) */
    enc_hold = 0;                                       /* (panel.c: every knob readable again this pass) */
    if (pressed || notes)
        ui_input_ms = fm1_ms;
    if ((pressed & ~BTN_BIT(B_HOME)) || notes)
        home_ret = 0;                                   /* (HOME's run ends: anything else touched; knobs: panel.c) */
    pc_poll();                                          /* MIDI Program Change: a sound (2.6, ui.c) */
    midi_chan_fix();                                    /* GLO > MIDI: no channel on two tracks (2.6, ui.c) */
    ml_poll();                                          /* MIDI LEARN: a CC came for the picked parameter (2.6) */
    learn_shown = mlu.on;                               /* (wave 9: GLO > MIDI 3 LEARN shows it) */
    page_fix();                                         /* (a page the track does not have: its neighbour, 2.6) */
    drum_keys_fix();                                    /* (PHEBUS wave 3: MUTE / CHROMATIC end with the drum screen) */
    stl_fix();                                          /* (wave 14: the STUTTER lane's screen left by any way: gone) */
    midi_entry();                                       /* (the MIDI notes' queue: read every frame, 2.6) */
    map_seen();                                         /* (wave 11: the LFO / envelope last shown, for hold to map) */
    if (perf.full) {                                    /* (wave 6) a pad recorded found the STUTTER lane full */
        perf.full = 0;
        ui_message("LANE FULL: 31 PADS");
    }
    if (pev_drop_n) {                                   /* (wave 13) a lane of waves 6 to 12 loaded: its pads with no place now */
        char b[28] = "LANE: ";
        fmt_int(b + 6, pev_drop_n);
        str_cpy(b + str_len(b), pev_drop_n == 1u ? " OLD PAD DROPPED" : " OLD PADS DROPPED", 18);
        pev_drop_n = 0;
        ui_message(b);
    }
    if (sr_on && (!sr_here() || song.sel != sr_trk || ui.menu))
        sr_set(0);                                      /* (STEP REC: the GRID or its track left) */
    chord_mods_drawn = (uint8_t)key_strip_live();       /* (wave 10: the chord modifiers live where drawn, ARP's KEY pages; a
                                                         * screensaver or the REC screen over them: still live) */
    if (ui.menu || on_drum_page())
        pm_touch = 0xFF;                                /* (wave 10: a page opened again starts with nothing touched; a
                                                         * screensaver over it leaves it as it was) */
    kb_grid = (uint8_t)(grid_keys_on() && !sr_on && !(((song.rec >> song.sel) & 1u) && sr_here()) && !vis_shown());   /* (seq.c: the keys are the grid's
                                                         * steps; STEP REC and a live take on a synth GRID: notes) */
    if (sg_held && (!kb_grid || song.sel != sg_trk))
        sg_drop();                                      /* (the GRID left with steps held: their keys clear nothing) */
    if (!on_drum_page() && !drum_mix_keys() && sg_pin != 0xFFu)
        sg_pin = sg_was = 0xFF;                         /* (28 Nov 2026) the screen left: back on it, the view follows again */
    if (kb_grid && drum_mix_keys())                     /* (Ben, 26 Nov 2026, "Make it follow") the drum voice's MIX: the steps
                                                         * on the white keys follow the playhead onto its next page, as on
                                                         * the drum screen (ui_studio.c) */
        sg_follow();
    if (ui.menu) {                                      /* (review U5) ABOUT (and LOAD), over GLO > DEVICE > TOOLS: OCT- back to TOOLS;
                                                         * another button closes it and does what it does; knobs nothing */
        if (!pressed && home != BT_TAP) {
            if (ui.menu == 2u) {                        /* (review of 1.0.15) ABOUT's two pages: KNOB 2 right, left */
                int32_t s2 = panel_enc(EN_K2);
                if (s2 && about_pg != (s2 > 0))
                    about_pg = (uint8_t)(s2 > 0), ui.force = 1;
            }
            enc_drop();
            return;
        }
        ui.menu = 0;
        ui.force = 1;
        if (pressed & BTN_BIT(B_OCTDN)) {
            enc_drop();
            return;
        }
    }
    if (ui.ask && (pressed & ~(1u << panel.btn[B_SAVE])))   /* (wave 8) another button: the question goes (wave 10: SAVE is
                                                         * the confirm) */
        ask_drop();
    layered = layers_input(notes, &pressed, home);
    if (home_eat && !((fm1_in.buttons >> panel.btn[B_HOME]) & 1u)) {   /* (the HOME that unlocked: let go) */
        if (home == BT_TAP)
            home = BT_NONE;
        home_eat = 0;
    }
    holds_input(pressed, fm1_ms);                       /* (SAVE's press: the confirm's ring) */
    pressed &= ~((ly_bit[LY_FX] | ly_bit[LY_EDIT] | ly_bit[LY_ARP] | ly_bit[LY_SEQ] | ly_bit[LY_SEL] | ly_bit[LY_GLO] |
                  ly_bit[LY_SAVE] | ly_bit[LY_ENV] | ly_bit[LY_LFO]) & ~ly_off);   /* (STEP REC: SEQ and ARP reach the GRID,
                                                         * ui_grid.c sr_input) */
    pressed &= ~(1u << panel.btn[B_REC]);
    if (layered || ui.hold_kind) {                      /* a layer / a hold: the rest waits */
        panel_enc(EN_SELECT);                           /* (wave 8: no tempo here; the tempo is GLO > GLOBAL's BPM only) */
        panel_enc(EN_ALGO);                             /* (track and sound wait: no jump afterwards) */
        panel_enc(EN_PRESET);
        if (ui.hold_kind)
            for (k = 0; k < 4u; k++)
                panel_enc(EN_K1 + k);
        pressed &= ~((1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]));   /* (undo, pages, ghost / hard) */
        if (!(pressed & (1u << panel.btn[B_PLAY])) || (ly_held_now == LY_SEQ && (fm1_in.buttons & ly_bit[LY_SEQ])))
            return;                                     /* (wave 10: with SEQ held PLAY is the FILL; review of 1.0.15: held, not
                                                         * kept open) */
        pressed &= 1u << panel.btn[B_PLAY];             /* PLAY still plays */
        enc_hold = (1u << NE) - 1u;                     /* #102: the knobs the layer took are not read again this
                                                         * pass (a detent counted since went to the page too) */
    } else if (ly_quiet()) {                            /* #39: the turns as a layer lets go are dropped */
        for (k = 0; k < 4u; k++)
            panel_enc(EN_K1 + k);
        enc_hold |= 15u << EN_K1;
    }
    if (rec_wait && !ci_on) {                           /* the REC screen, armed: how it records */
        rec_knobs();                                    /* (tempo and sound still work; the track too: */
    } else if (rec_wait) {                              /* the arm follows) */
        for (k = 0; k < 4u; k++)                        /* the count-in: KNOB 1..4 edit nothing */
            panel_enc(EN_K1 + k);
    }
    /* (wave 9, Ben 23 Nov 2026) the page buttons, the same on every screen, a step held too: HOME its group's next category
     * (the layer buttons, ENV and LFO too since wave 10: on release, layer_tap); SEL (PAGE) the next page of the category
     * shown. HOME acts on release (wave 10: held, nothing) */
    if (pressed & BTN_BIT(B_SCL))
        nav_page();
    if (home == BT_TAP)
        nav_button(B_HOME);
    pressed &= ~BTN_BIT(B_SCL);
    pressed = pm_input(pressed);                        /* (wave 10) OCT- / OCT+: the screen's minus and plus, the double tap
                                                         * the octave */
#if FELUCCA_ARRANGER
    if (on_drum_page()) {
        drum_screen_input(pressed, 0);
        return;
    }
#endif
    cursor_fix();                                       /* LEN may have changed (knob, editor, load) */
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
            transport_req = song.playing ? 2 : 1;
            break;
        case B_OCTDN:
        case B_OCTUP:                                   /* (wave 10) the page's minus / plus (pm_input: the double tap) */
            pm_page_tap(b == B_OCTUP);
            break;
        default:
            break;
        }
    }

    if ((s = panel_enc(EN_PRESET)) != 0) {
        /* PRESETS browses the selected part's presets (all engines, then user presets; the drum track: its kits). (Review of
         * 1.0.15, Ben 4 Dec 2026, "Everywhere": on every screen of the voice, its sound and FX pages, MIX and STUT too, not
         * only HOME and PRESETS; a turn is undone as anywhere, SAVE + OCT-.) Every detent counts */
        if (is_drum(TSEL))
            kit_browse(s);                              /* (wave 12, Ben: "Kits on HOME") the whole kit */
        else
            preset_turn(s);
    }
    if ((s = panel_enc(EN_ALGO)) != 0) {            /* ALGORITHM: the selected track, on every page (HOME: then FX) */
        if (cur_page()->scope == SC_TRK)
            home_algo(s);
        else
            track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
    }
    if (vis_shown() && !rec_wait) {                     /* a screensaver: KNOB 1..4 (the HOME screen's, out of sight) and
                                                         * SELECT do nothing (its style: SEL, the page button) */
        panel_enc(EN_SELECT);
        for (k = 0; k < 4u; k++)
            panel_enc(EN_K1 + k);
    }
    if ((s = panel_enc(EN_SELECT)) != 0 && !rec_wait) { /* (wave 9) SELECT: the type of the page shown (none: nothing) */
        if (sel_turn(s))
            pm_touch = 4, pm_touch_pg = ui.page;        /* (wave 10: -/+ step it too) */
    }
    for (k = 0; k < 4u; k++) {
        const page_t *pg = cur_page();
        int16_t *hv;
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        if (pg->scope == SC_TRK || page_desc(pg, k, &hv) ||
            (pg->graph == GR_USER && k == 0u)) {     /* (not an empty column, nor "DRUM TRACK") */
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
        pm_touch = (uint8_t)k, pm_touch_pg = ui.page;   /* (wave 10: the control -/+ step finely) */
        edit_param(k, s);
        if (lst_glo(k))                                 /* (28 Nov 2026) GLO's named settings: the big list */
            lst_show(LK_GLO);
    }
}

/* ---------------------------------------------------- panel setup --- */
/* 30 s without input: give up and keep the old table (a stuck key cannot hang the boot) */
#define SETUP_IDLE_MS 30000u
static void panel_setup(void)
{
    uint32_t i, used = 0, t0 = fm1_ms;
    const panel_t old = panel;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 10, 240, &FONT_S, "HARDWARE CALIBRATION", C_WHITE, 1);
    draw_text_box(0, 30, 240, &FONT_S, "TEACH EACH BUTTON AND KNOB", C_GRAY, 1);
    while (fm1_in.buttons) {                             /* wait for OCT-/OCT+ release */
        fm1_wdt_feed();
        if (fm1_ms - t0 > SETUP_IDLE_MS)
            goto timeout;
    }
    fm1_input_edges(0);
    for (i = 0; i < NB; i++) {
        uint32_t p = 0, id;
        draw_text_box(0, 80, 240, &FONT_S, "PRESS", C_GRAY, 1);
        draw_text_box(0, 100, 240, &FONT_L, B_NAME[i], C_WHITE, 1);
        t0 = fm1_ms;
        while (!(p & ~used)) {
            fm1_wdt_feed();
            p |= fm1_input_edges(0);
            if (fm1_ms - t0 > SETUP_IDLE_MS)
                goto timeout;
        }
        for (id = 0; id < 14u; id++)
            if (((p & ~used) >> id) & 1u)
                break;
        panel.btn[i] = (uint8_t)id;
        used |= 1u << id;
    }
    used = 0;
    for (i = 0; i < NE; i++) {
        uint32_t e;
        int32_t st = 0;
        draw_text_box(0, 80, 240, &FONT_S, "TURN RIGHT", C_GRAY, 1);
        draw_text_box(0, 100, 240, &FONT_L, E_NAME[i], C_WHITE, 1);
        for (e = 0; e < 7u; e++)
            fm1_enc_take(e);
        t0 = fm1_ms;
        for (;;) {
            fm1_wdt_feed();
            if (fm1_ms - t0 > SETUP_IDLE_MS)
                goto timeout;
            for (e = 0; e < 7u; e++)
                if (!((used >> e) & 1u) && (st = fm1_enc_take(e)) != 0)
                    break;
            if (e < 7u)
                break;
        }
        panel.enc[i] = (uint8_t)e;
        panel.dir[i] = (int8_t)(st > 0 ? 1 : -1);
        used |= 1u << e;
        fm1_delay_ms(300);
        fm1_enc_take(e);
    }
    panel.magic = PANEL_MAGIC;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    layers_init();
    ui.force = 1;
    ui.idle_t0 = fm1_ms;                                /* (no screensaver the moment it ends) */
    return;
timeout:
    panel = old;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
    ui.idle_t0 = fm1_ms;
    ui_message("SETUP CANCELLED");
}

#include "ui_lights.c"                                  /* (wave 11) the lights: what works under a hold, the DISCO */
