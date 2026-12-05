/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca user interface. Four columns map to KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "PHEBUS 1.0"   /* the name and version on ABOUT and in the editor's INFO */
#endif
static void panel_setup(void);
static int project_used(uint32_t slot);
static int bank_op(uint32_t op);                 /* (the bank, project.c) 0 KEEP, 1 SWAP, 2 NEW: 0 done, else why not */
static int bank_summary(uint32_t *npat, int32_t *bpm, char *kit);   /* (the bank) 0 empty; its patterns, tempo, kit */
static int up_used(uint32_t k);              /* user presets: upreset.c */
static int up_load(uint32_t k);
static int up_load_to(track_t *t, uint32_t k);
static uint32_t up_count(void);
static uint32_t up_nth(uint32_t n);
static uint32_t up_engine(uint32_t k);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);
static void up_ui(uint32_t op, uint32_t k);
static uint32_t user_of(const track_t *t)    /* user preset slot its sound came from, UP_SLOTS = none */
{
    return t->user && up_used(t->user - 1u) ? t->user - 1u : UP_SLOTS;
}
static uint32_t up_gen;                      /* bumped on every user bank change (redraws) */
static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

#define ACC C_HI                   /* amber everywhere; white is the only accent */
#define VAL(c) ((c) == ui.hot_col && ui.hot_t ? C_WHITE : TE_COL[(c) & 3u])   /* LIVE: one colour per knob */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: four 60 px columns, 4 px inset */
/* Terminus 8x16 (S) and 16x32 (L) */
#define Y_HEAD 0
#define H_HEAD 20
#define Y_LABEL 26
#define Y_VALUE 44
#define Y_GAUGE 64
#define Y_SEP_END 70
#define Y_GRAPH 22
#define H_GRAPH 124
#define G_OY 24                       /* graphs draw in the lower 100 px; the focus readout sits on top */
#define Y_FOOT 202
#define H_FOOT 38

static struct {
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t cursor;              /* the synth GRID's cursor step (KNOB 2 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t menu;                /* 0 off, 1 list, 2 about (HOME held), 3 TOOLS > LOAD */
    uint8_t menu_sig;            /* (ABOUT drawn: 2, LOAD: 3) */
    uint8_t arp_from;            /* (29 Nov 2026) the synth's ARP page (+ 1) the drum voice was taken from to CHROMATIC: a synth
                                  * voice selected again in CHROMATIC returns there (page_fix); the drums leaving CHROMATIC
                                  * forget it */
    uint16_t ov_t;               /* (Ben, 28 Nov 2026, 23:03) the big overlay's start (ms | 1, low 16 bits; 0 none: ui_big.c).
                                  * (Was menu_sel, unused, and menu_sig's spare bytes) */
    uint32_t home_t0;            /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint8_t bpm_t;               /* frames the BPM stays highlighted after a SELECT turn */
    uint8_t kits_from, step_vis; /* (Ben, 26 Nov 2026, "Back to PRESETS on the synth") the synth voice's SAVE > PRESETS or USER
                                  * (its page + 1) the drums were taken from to KITS: a synth voice selected again on that KITS
                                  * returns there (page_fix); any other page change forgets it. (These two bytes were the
                                  * unused arm, arm_t of wave 7's timed second turn: no RAM added.) step_vis (Ben, 26 Nov
                                  * 2026: "Only after 0.4 s held"): a step key held, bit 1 since step_t0, bit 0 its hints lit
                                  * (ui_lights.c step_vis_tick; this byte was spare) */
    uint8_t ask, ask_arg;        /* (wave 8, Ben 22 Nov 2026: "One rule everywhere") a destructive or GO action asked for and
                                  * waiting: ASK_* and its argument. The one confirm: hold SAVE until the ring fills (ui_input.c, wave 10) */
    uint8_t ov_k, ov_on;         /* the overlay's colour and way back (OV_*); bit 7: it is on the screen, bit 6: to be drawn, bits 0-5: where work_say's a ends (ui_big.c). (Were
                                  * confirm, confirm_trk: the old clear dialogs', never set) */
    uint8_t uslot;               /* SAVE > USER: the selected user preset slot */
    /* layers (ui_layers.c): a function button held, the keys and knobs do something else */
    uint8_t layer;               /* the layer drawn (LY_*), LY_PLAY = none */
    uint8_t layer_used;          /* a key / knob / OCT was used while it was held: no tap on release */
    uint16_t step_t0;            /* (ms, low 16 bits) a step key held since (step_vis; in the place of layer_btn, unused) */
    uint32_t idle_t0;            /* (Ben, 26 Nov 2026) the last knob, OCT or panel button (ms; ui_input.c saver_tick: the
                                  * screensaver 30 s after it). (Was layer_t0, unused) */
    uint32_t step_sess;          /* SEQ layer: the undo session of this hold */
    uint8_t hold_kind;           /* a hold to confirm: 3 = the confirm's ring (SAVE held with a question showing, wave 10) */
    uint32_t hold_t0;            /* (ms) */
    uint8_t saver_off;           /* GLO > DEVICE > SCREEN > SAVER: 1 OFF, 0 30 S (the default; kept in the settings' word,
                                  * bit 3). (Was hold_trk, unused) */
    uint8_t step_kt[16];         /* (Ben, 28 Nov 2026: "A hold of 0.4 s+ keeps the step") each step key's press, ms / 4 (low 8
                                  * bits; ui_lights.c step_keep_tick). (Was tap_ms, tap_n: tap tempo's, unused) */
    char msg[30];                /* (wave 10: 29 letters, the screen's width: "HOLD SAVE TO " and 16 more) */
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][32];
    char big_l[4][8], big_v[4][10], big_u[4][8];   /* the four columns, for the big values (2.4: pages without a graph) */
    uint16_t big_c[4];
    uint32_t graph_sig, head_sig, foot_sig, col_sig, frame;
    uint8_t graph_top;           /* the graph strip's top G_OY rows hold something */
} ui;

static const page_t *cur_page(void) { return &PAGES[ui.page]; }
enum { ASK_NONE, ASK_GO, ASK_UP, ASK_STORE, ASK_UKIT, ASK_BANK };
#define BANK_NEW_FULL 5u                               /* ASK_BANK's NEW with the bank full (bank_do: 5 % 3 = NEW) */
/* (Ben, 28 Nov 2026: "Title + consequence", the same shape on every confirm) THE CONFIRMS' WORDS, one table. Only what undo
 * cannot bring back asks (Ben, 20:51: "It should only check if I want to do something, if it can't be undone with undo"). Each
 * question: the white bar's words after HOLD SAVE TO, the hold screen's title (what you are doing), then up to three lines of
 * what happens to your work: the thing by its everyday name, then WILL BE ERASED / REPLACED FOR GOOD. '#' is what it acts on
 * (ask_sub: pattern B, U07, MY KIT 2). A white ring where nothing is lost (Q_KEEPS), red otherwise */
enum { Q_COPY, Q_SWITCH, Q_NEWSP, Q_NEWER, Q_UERASE, Q_USAVE, Q_USAVE0, Q_KERASE, Q_KSAVE, Q_KSAVE0S, Q_KSAVES, Q_KERASES,
       Q_STORE, Q_LEARN, Q_N };
#define Q_KEEPS (1u << Q_SWITCH | 1u << Q_NEWSP | 1u << Q_USAVE0 | 1u << Q_KSAVE0S)
static const char *const QPH[] = {"",
    /* 1 */ "WILL BE ERASED FOR GOOD", "WILL BE REPLACED FOR GOOD", "NOTHING IS LOST", "THIS WILL STOP THE AUDIO",
    /* 5 */ "YOUR SPARE STAYS AS IT IS", "START NEW", "START A NEW PROJECT", "THE SOUND IN IT", "THE KIT IN IT",
    /* 10 */ "SAVE PRESET #", "SAVE AS USER PRESET #", "SAVE OVER USER PRESET #", "SAVE THE DRUMS AS #", "STOP AND SAVE",
    /* 15 */ "ERASE #", "COPY TO SPARE", "COPY THIS PROJECT TO SPARE", "THE PROJECT IN YOUR SPARE", "SWITCH TO SPARE",
    /* 20 */ "THIS ONE BECOMES YOUR SPARE", "THIS ONE IS SAVED", "AS YOUR SPARE", "THIS ONE AND ITS PATTERNS",
    /* 24 */ "ERASE PRESET #", "ERASE USER PRESET #", "IT IS EMPTY", "SAVE AS #", "STOP AND ERASE", "STORE PATTERN #",
    /* 30 */ "STORE OVER PATTERN #", "THE STEPS AND SOUNDS IN IT", "CLEAR MIDI LEARN", "EVERY MIDI KNOB YOU LEARNED",
    /* 34 */ "THE KIT ALREADY THERE"};
#define QPH_AUDIO 4u                                   /* (the hold screen: white, a warning, nothing lost by it) */
#define QPH_SPARE 5u                                   /* (grey: not a loss) */
static const uint8_t QW[Q_N][5] = {                    /* bar, title, the consequence's lines (QPH indices) */
    [Q_COPY] = {16, 17, 18, 2}, [Q_SWITCH] = {19, 19, 20, 3}, [Q_NEWSP] = {6, 7, 21, 22, 3}, [Q_NEWER] = {6, 7, 23, 1, 5},
    [Q_UERASE] = {24, 25, 8, 1}, [Q_USAVE] = {10, 12, 8, 2}, [Q_USAVE0] = {10, 11, 26, 3}, [Q_KERASE] = {15, 15, 9, 1},
    [Q_KSAVE] = {27, 13, 34, 2}, [Q_KSAVE0S] = {14, 13, 4, 3}, [Q_KSAVES] = {14, 13, 4, 34, 2},
    [Q_KERASES] = {28, 15, 4, 9, 1}, [Q_STORE] = {29, 30, 31, 2}, [Q_LEARN] = {32, 32, 33, 1}};
static void q_fill(char *d, uint32_t n, uint32_t ph, const char *sub)   /* a phrase, its '#' made sub */
{
    const char *t = QPH[ph], *s;
    uint32_t i = 0;
    for (; *t && i + 1u < n; t++) {
        if (*t != '#') {
            d[i++] = *t;
            continue;
        }
        for (s = sub; *s && i + 1u < n; s++)
            d[i++] = *s;
    }
    d[i] = 0;
}
static void ask_set(uint32_t kind, uint32_t arg, uint32_t q);   /* (ui_input.c, wave 8: the one confirm) */
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* ui_input.c */
static void layer_screen_draw(void);                            /* ui_layers.c */
static void hold_screen_draw(void);
static uint8_t layer_shown;

static uint32_t page_first(uint32_t fam)            /* the family's first page the selected track has */
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam && page_shown(&PAGES[i]))
            return i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

/* transient message in the top bar: a + b */
static uint16_t msg_scr;                                /* the screen a message showed on first (ui_draw: it goes with it);
                                                         * bit 15: it stays when a layer is let go (did_say) */
static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    msg_scr = 0x7FFFu;                                  /* (taken at the next frame: after what made the message) */
    ui.ov_t = 0;                                        /* (another message: the big overlay goes, work_say's own too) */
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    ui.msg_t = 40;
}

static void ui_message(const char *s) { ui_say(s, ""); }

/* (Ben, 28 Nov 2026, 23:03: "would be great if when you did clear a pattern or a voice that it came up in large text that filled
 * the whole screen, rather than small text within the display, it can be a pop up overlay"; picker "Anything that changes or
 * erases your work", "1.2 s, any touch dismisses it") WHAT CHANGES YOUR WORK SAYS SO FULL SCREEN: work_say is ui_say plus the
 * big overlay (ui_big.c): its words as big as they fit, in k's colour: a voice's (0 to 3), the
 * whole mix white (OV_MIX: the PERFORM pads too), red only what is gone for good (OV_RED); the way back under them
 * (OV_UNDO, OV_REDO). The bar keeps the message as ever; hints (ui_message) stay small. Never over the screensaver (the bar
 * shows there, as before), a hold's ring or ABOUT; the chooser's list, shown, wins */
enum { OV_MIX = 4u, OV_RED = 5u };
#define OV_UNDO 0x40u
#define OV_REDO 0x80u
#define OV_MS 1200u
#define OV_SEL() (song.sel & 3u)                        /* the selected voice's colour (the drums: teal) */
enum { LK_PRESET = 1u, LK_BRW, LK_SEL, LK_USER, LK_GLO };   /* (ui_big.c) the choosers' big list: which */
static void lst_show(uint32_t kind);
static void __attribute__((noinline)) work_say(const char *a, const char *b, uint32_t k)   /* (ui_big.c big_draw: where it may not show, it goes) */
{
    ui_say(a, b);
    ui.ov_t = (uint16_t)(fm1_ms | 1u);
    ui.ov_k = (uint8_t)k;
    ui.ov_on = (uint8_t)((ui.ov_on & 0x80u) | 0x40u | (str_len(a) & 0x3Fu));   /* (to be drawn; where a ends) */
}

static void page_entered(void)
{
    const page_t *pg = cur_page();
    song.seq_mode = pg->fam == FAM_SEQ;
    if (pg->fam == FAM_GLO && pg->id[0] == G_CH1 && song.g[G_ROUTE]) {   /* (2.6) GLO > MIDI while MIDI 2 >
                                                                                   * IN sets a channel aside */
        if (song.g[G_ROUTE] == 1)
            ui_message("IN = CLOCK: NO NOTES");
        else {
            char b[10];
            str_cpy(b, "IN CH ", sizeof b);
            fmt_int(b + 6, song.g[G_ROUTE] - 1);
            ui_say(b, ": SELECTED TRK");
        }
    }
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* the white value / focus box was the old page's */
    ui.force = 1;
}

/* (2.6) GLO > MIDI: two tracks never share a channel (it would play the first only, the other silent): a channel
 * turned (a knob, the editor, a backup) onto one another track has goes on to the next free one, the way it was
 * turned, and says whose it was. Every frame (ui_input) */
static void midi_chan_fix(void)
{
    static const uint8_t ID[4] = {G_CH1, G_CH2, G_CH3, G_DRCH};
    static int16_t was[4] = {-1, -1, -1, -1};
    uint32_t k, j;
    for (k = 0; k < 4u; k++) {
        int32_t v = song.g[ID[k]], dir, owner = -1;
        if (was[k] > 0 && v != was[k])
            keys_midi_end(k, (uint32_t)was[k] - 1u);   /* (29 Nov 2026: the keys held, their notes end where they went) */
        if (was[k] < 0 || v == was[k] || !v) {
            was[k] = (int16_t)v;
            continue;
        }
        dir = v > was[k] ? 1 : -1;
        for (;;) {
            int32_t o = -1;
            for (j = 0; j < 4u; j++)
                if (j != k && song.g[ID[j]] == v)
                    o = (int32_t)j;
            if (o < 0)
                break;
            if (owner < 0)
                owner = o;
            v += dir;
            if (v < 1) {                                /* (down past 1: OFF, never taken) */
                v = 0;
                break;
            }
            if (v > 16) {                               /* (none free up there: as it was) */
                v = was[k];
                break;
            }
        }
        if (owner >= 0) {
            char b[8];
            str_cpy(b, "CH ", sizeof b);
            fmt_int(b + 3, song.g[ID[k]]);
            ui_say(b, owner == 3 ? " = DRUM VOICE" : owner == 0 ? " = VOICE 1" : owner == 1 ? " = VOICE 2" : " = VOICE 3");
            song.g[ID[k]] = (int16_t)v;
        }
        was[k] = (int16_t)v;
    }
}

static int step_on(const step_t *st) { return st->time == ST_NOTE && st->n; }
/* LEN (SLOOP 2.6, after Felucca 1.5 by Leo Kuroshita, Discussions #178, #173): a NOTE step's length is the step and
 * the TIE steps after it (inside LEN, no wrap); the GRID's LEN (a step held, KNOB 2) sets it (ui_grid.c). Longer:
 * the steps after it become clean TIEs (a REST or an empty step; it stops at the next step holding notes, which stays,
 * and at LEN); shorter: its last TIEs become RESTs (one holding notes keeps them). The steps' locks and nudges stay;
 * the turns on one step are one undo (ui_input.c). Returns the length it got */
static uint32_t note_len(const track_t *t, uint32_t i)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = 1;
    while (i + n < len && t->step[i + n].time == ST_TIE)
        n++;
    return n;
}
/* (5 Dec 2026) a step's LEN as the GRID shows it: its steps (TIEs), a played step's (core.h SF_PLAYED) to a tenth of a step;
 * and as a 0..1000 bar of the pattern's length */
static void note_len_txt(char *b, const track_t *t, uint32_t i)
{
    const step_t *st = &t->step[i % NSTEP];
    uint32_t d;
    if (!st_played(st)) {
        fmt_int(b, (int32_t)note_len(t, i));
        return;
    }
    d = (st_len64(st) * 10u + 32u) / 64u;
    fmt_fix(b + (d < 10u), (int32_t)d, 1);             /* ("0.3", "2.4", "16.0") */
    if (d < 10u)
        b[0] = '0';
}
static int32_t note_len_ratio(const track_t *t, uint32_t i)
{
    const step_t *st = &t->step[i % NSTEP];
    int32_t len = clamp(t->p[P_SLEN], 1, NSTEP);
    if (!st_played(st))
        return (int32_t)note_len(t, i) * 1000 / len;
    return clamp((int32_t)st_len64(st) * 1000 / (64 * len), 0, 1000);
}
static uint32_t note_set_len(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = note_len(t, i);
    for (; n > want && n > 1u; n--) {
        if (!t->step[i + n - 1u].n)                    /* (a TIE holding notes, from TIME or an older SLOOP, */
            memset(&t->step[i + n - 1u], 0, sizeof(step_t));   /* keeps them, as TIME would) */
        t->step[i + n - 1u].time = ST_REST;
    }
    for (; n < want && i + n < len && !t->step[i + n].n; n++) {
        memset(&t->step[i + n], 0, sizeof(step_t));
        t->step[i + n].time = ST_TIE;
    }
    return n;
}
/* a synth step's velocity as it plays (seq.c step_vel: ACC 127, else its VEL, 96 when 0, through its first note's level) */
static uint32_t step_vel_shown(const step_t *st)
{
    uint32_t base = (st->flags & SF_ACCENT) ? 127u : (st->vel ? st->vel : 96u);
    return lvl_vel(st->lvl & 3u, base);
}
/* step i of track t has something to play (synth: notes, drums: a lane) */
static int trk_step_on(const track_t *t, uint32_t i)
{
    return is_drum(t) ? dt_mask(i % NSTEP) != 0u : step_on(&t->step[i % NSTEP]);
}

static void step_clear(step_t *st)
{
    memset(st, 0, sizeof *st);
    st->time = ST_REST;
}

#define UNDO_KIT 0xF0u                                /* (wave 12, ui_kit.c) the kit and the locks */
static void kit_undo_swap(void);
static int kit_pc(uint32_t n);
/* (28 Nov 2026) what RESET VOICE leaves as it is: the mix (LEVEL, PAN, MUTE, the voice's FILTER), the pattern's own
 * parameters (STEPS, DIV, SWING, GATE) and the key (ROOT, SCALE, QUANT); the rest of the sound goes back to the voice's start */
static int reset_keeps(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || i == P_TFLT || (i >= P_SLEN && i <= P_SGATE) ||
           (i >= P_ROOT && i <= P_QUANT);
}
static void undo_sound_swap(track_t *t)              /* (RESET VOICE's undo / redo; IRQ off) the sound and the one kept swap */
{
    uint32_t i, ti = trk_index(t) % NPART;
    undo_snd_t *u = &undo.so;
    uint8_t x, *a = (uint8_t *)&mxt[ti], *b = (uint8_t *)&u->mx;
    locks_restore(t);                                 /* (a lock in force: its base first) */
    sound_change(t);
    panic_req |= (uint8_t)(1u << trk_index(t));
    for (i = 0; i < P_COUNT; i++)
        if (!reset_keeps(i)) {
            int16_t v = t->p[i];
            t->p[i] = u->p[i];
            u->p[i] = v;
        }
    for (i = 0; i < __builtin_offsetof(mxt_t, l2ph); i++)   /* (the matrix as stored; the ISR's own LFO 2 state stays) */
        x = a[i], a[i] = b[i], b[i] = x;
    x = t->eng_req, t->eng_req = u->eng, u->eng = x;
    x = t->preset, t->preset = u->preset, u->preset = x;
    x = t->user, t->user = u->user, u->user = x;
}
/* undo / redo (EDIT + OCT- / OCT+): the marked pattern and the one now swap places */
static int undo_swap(int redo)
{
    track_t *t;
    int16_t len;
    if (!undo.valid || (uint32_t)!!redo != undo.undone)
        return 0;
    if (undo.trk == UNDO_KIT) {                       /* (wave 12) the drum kit and its sounds' locks (ui_kit.c) */
        kit_undo_swap();
        undo.undone = (uint8_t)!redo;
        ui.force = 1;
        return 1;
    }
    if (undo.trk > NTRK) {                            /* (wave 11) a voice's matrix (hold LFO / ENV + OCT-: ui_map.c) */
        uint8_t *u = (uint8_t *)undo.st, x;
        mxt_t *m = &mxt[(undo.trk - NTRK - 1u) % NPART];
        uint32_t i;
        fm1_irq_off();
        for (i = 0; i < sizeof m->c; i++)
            x = ((uint8_t *)m->c)[i], ((uint8_t *)m->c)[i] = u[i], u[i] = x;
        for (i = 0; i < sizeof m->as; i++)
            x = m->as[i], m->as[i] = u[sizeof m->c + i], u[sizeof m->c + i] = x;
        for (i = 0; i < NELEM(MX_ALIAS); i++) {       /* (the fixed cells' parameters) */
            int16_t *al = (int16_t *)(u + 64), y = trk[(undo.trk - NTRK - 1u) % NPART].p[MX_ALIAS[i][2]];
            trk[(undo.trk - NTRK - 1u) % NPART].p[MX_ALIAS[i][2]] = al[i];
            al[i] = y;
        }
        undo.undone = (uint8_t)!redo;
        fm1_irq_on();
        ui.force = 1;
        return 1;
    }
    if (undo.trk >= NTRK) {                           /* (PHEBUS) the STUTTER lane's (ui_stut.c stl_mark) */
        uint8_t x[sizeof stl];
        fm1_irq_off();
        memcpy(x, &stl, sizeof stl);
        memcpy(&stl, undo.st, sizeof stl);
        memcpy(undo.st, x, sizeof stl);
        undo.undone = (uint8_t)!redo;
        fm1_irq_on();
        ui.force = 1;
        return 1;
    }
    t = &trk[undo.trk % NTRK];
    fm1_irq_off();
    if (is_drum(t)) {                                 /* (PHEBUS wave 2) the drum pattern, whole */
        uint8_t *a = (uint8_t *)&dpat, *b = (uint8_t *)&undo.dp;
        uint32_t i;
        for (i = 0; i < sizeof dpat; i++) {          /* (swapped in place: no 2 KB of RAM for it) */
            uint8_t c = a[i];
            a[i] = b[i];
            b[i] = c;
        }
    } else {
        uint32_t i;
        for (i = 0; i < NSTEP; i++) {
            step_t x = t->step[i];
            int8_t m = t->micro[i];
            t->step[i] = undo.st[i];
            undo.st[i] = x;
            t->micro[i] = undo.micro[i];
            undo.micro[i] = m;
        }
        for (i = 0; i < NSTEP / 4u; i++) {
            uint8_t f = t->fill[i];
            t->fill[i] = undo.fill[i];
            undo.fill[i] = f;
        }
    }
    if (undo.snd && !is_drum(t))                      /* (RESET VOICE) its sound too */
        undo_sound_swap(t);
    {
        uint32_t i;
        for (i = 0; i < NLOCK; i++) {                   /* (the locks in force follow at the next step: seq.c lock_step) */
            plock_t l = t->lock[i];
            t->lock[i] = undo.lock[i];
            undo.lock[i] = l;
        }
    }
    len = t->p[P_SLEN];
    t->p[P_SLEN] = undo.len;
    undo.len = len;
    undo.undone = (uint8_t)!redo;
    fm1_irq_on();
    sync_reload = 1;
    ui.force = 1;
    return 1;
}

/* (Ben, 28 Nov 2026, 20:51: "I'd rather undo anything that I fucked up, than constantly be double checked if I actually want to
 * do something") WHAT UNDO TAKES BACK HAPPENS AT ONCE, and the white bar says what was done and the way back, always the same
 * way: the thing done (15 letters at most), then ". UNDO: SAVE -" (29 in all: VOICE 1 CLEARED. UNDO: SAVE -). One undo: the
 * next thing done replaces it. The undo says what came back (VOICE 1 BACK), the redo what was done again (VOICE 1 REDONE) */
static const char *const UNDO_WHO[7] = {"VOICE 1", "VOICE 2", "VOICE 3", "DRUMS", "PADS", "MAPPING", "KIT"};
static void did_say(const char *who, const char *what, uint32_t k)   /* who + what: 15 letters at most; k its colour (OV_*) */
{
    work_say(who, what, k | OV_UNDO);
    str_cpy(ui.msg + str_len(ui.msg), ". UNDO: SAVE -", sizeof ui.msg - str_len(ui.msg));
    msg_scr |= 0x8000u;                               /* (it stays when EDIT, SEQ or SAVE is let go: read it after) */
}
static void undo_say(int redo, int ok)                /* SAVE + OCT- (redo: OCT+) done, or nothing there (ok 0) */
{
    uint32_t u = undo.trk;
    if (!ok)
        ui_message(redo ? "NOTHING TO REDO" : "NOTHING TO UNDO");
    else
    {
        uint32_t w = u == UNDO_KIT ? 6u : u > NTRK ? 5u : u;
        work_say(UNDO_WHO[w], redo ? " REDONE" : " BACK", (w == 6u ? 3u : w < 4u ? w : OV_MIX) | (redo ? OV_UNDO : OV_REDO));
    }
    msg_scr |= 0x8000u;
}
/* a synth voice's sound as it is, into the undo just marked for it (RESET VOICE, INIT, a preset loaded: undo_sound_swap) */
static void undo_snd_take(track_t *t)
{
    uint32_t ti = trk_index(t) % NPART;
    fm1_irq_off();
    locks_restore(t);                                 /* (a lock in force: its base) */
    memcpy(undo.so.p, t->p, sizeof undo.so.p);
    undo.so.mx = mxt[ti];
    undo.so.eng = t->eng_req, undo.so.preset = t->preset, undo.so.user = t->user;
    undo.snd = 1;
    fm1_irq_on();
}
/* what was done at once last (the undo still holds it while the latest UI session is the one marked): EDIT + OCT- (cleared,
 * nothing there, reset), SAVE > TOOLS INIT, PRESETS turned, SAVE > USER LOAD */
enum { NK_NONE, NK_CLR, NK_EMPTY, NK_RESET, NK_INIT, NK_BROWSE, NK_USER };
static uint8_t now_kind;
static int now_holds(uint32_t ti, uint32_t k)
{
    return now_kind == k && undo.valid && !undo.undone && undo.trk == ti && undo.sess == (undo_sess | 3u);
}
/* knob role r clicked: 1 if its last click was less than half a second ago (the same turn) */
#define TURN_GAP (500u * 1000u * FM1_TICKS_PER_US)
static int __attribute__((noinline)) same_turn(uint32_t r)
{
    uint32_t now = fm1_ticks(), dt = now - ui.enc_t[r];
    ui.enc_t[r] = now;
    return dt < TURN_GAP;
}
/* a sound about to be loaded on synth voice t (k: how): its undo. A browse's next sounds in the same turn (PRESETS, or
 * SAVE > PRESETS' knobs): the same undo, back to the sound before the turn; a pause, then a turn again: a new one */
static void snd_undo(track_t *t, uint32_t k)
{
    int turn = k == NK_BROWSE && same_turn(EN_PRESET);
    if (is_drum(t) || (turn && now_holds(trk_index(t), k) && undo.snd))
        return;
    undo_mark(t, (undo_sess += 4u) | 3u);
    undo_snd_take(t);
    now_kind = (uint8_t)k;
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
}

static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
}

static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

/* the sound chain (params.c, fam_stage): OSC > FILTER > ENV > FX > MOD, the pages the selected voice has, in order */
static int on_chain(void)
{
    return fam_stage(cur_page()->fam) >= 0;
}
static uint32_t stage_page(uint32_t st, uint32_t k)     /* stage st's k-th page shown, NPAGES = none */
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == STAGE_FAM[st] && page_shown(&PAGES[i]) && k-- == 0u)
            return i;
    return NPAGES;
}
static void page_go(uint32_t i)
{
    ui.page = (uint8_t)i;
    ui.fam_last[PAGES[i].fam] = ui.page;
    ui.kits_from = ui.arp_from = 0;
    page_entered();
}
static void dpg_go(uint32_t pg, uint32_t half);           /* (ui_drum.c) */
static int on_drum_page(void);                          /* (ui_studio.c) */
static void nav_go(uint32_t c, uint32_t k);             /* (ui_nav.c) */
static void drum_screen_open(void);
#define DPG_FX 5u                                       /* (ui_drum.c: the drum screen's FX tab) */
static int dpg_snd(void);                               /* (ui_drum.c: a page of the selected sound, its SENDS too) */
static int dpg_bus(void);                               /* (ui_drum.c: a kit's or the whole mix's page on the drum screen) */

/* the page shown is one the selected track has: after a track or engine change, from the previous page of the
 * family that it has (a hidden page is never the first one), once a frame. On the chain: the page of the same name
 * in the same stage (OSC 2 -> OSC 2), else the stage's first, else the nearest stage before it the voice has, else
 * after it */
static void page_fix(void)
{
    uint32_t i = ui.page, fam = PAGES[i].fam, k;
    int32_t st = fam_stage(fam), d;
    if (is_drum(TSEL) && drum_keys != DK_CHROM)
        ui.arp_from = 0;
    if (ui.arp_from && !is_drum(TSEL) && on_drum_page()) {   /* a synth voice again from the CHROMATIC its ARP led to: ARP */
        page_go(ui.arp_from - 1u);
        return;
    }
    if (is_drum(TSEL) && fam == FAM_ARP) {             /* (29 Nov 2026) the drum voice on ARP or ARP 2: the drums' ARP, CHROMATIC */
        nav_go(CT_CHROM, 0);
        ui.arp_from = (uint8_t)(i + 1u);
        return;
    }
    if (ui.kits_from && !is_drum(TSEL) && PAGES[i].cat == CT_KITS) {   /* (Ben, 26 Nov 2026, "Back to PRESETS on the
                                                         * synth") a synth voice again on the KITS the drums were taken to:
                                                         * the PRESETS or USER it was on */
        page_go(ui.kits_from - 1u);
        return;
    }
    if (page_shown(&PAGES[i]))
        return;
    if (is_drum(TSEL) && (PAGES[i].graph == GR_BROWSE || PAGES[i].graph == GR_USER)) {   /* (review 26 Nov) the drum voice
                                                         * selected on SAVE > PRESETS or USER (a synth voice's): KITS, the
                                                         * drums' place for whole kits under SAVE */
        for (k = 0; k < NPAGES && PAGES[k].cat != CT_KITS; k++)
            ;
        if (k < NPAGES) {
            page_go(k);
            ui.kits_from = (uint8_t)(i + 1u);           /* (after page_go, which forgets it) */
        }
        return;
    }
    if (st >= 0 && is_drum(TSEL)) {                   /* (wave 8) the drum voice on a voice's sound page: its drum screen,
                                                         * the same kind of page (ENV: AMP, MOD: LFO, FX: its FX tab) */
        drum_screen_open();
        dpg_go(fam == FAM_ENV ? 3u : fam == FAM_MOD ? 4u : fam == FAM_FX ? DPG_FX : 1u, 0);
        return;
    }
    if (st >= 0) {
        uint32_t to = NPAGES;
        for (k = 0; to >= NPAGES && (i = stage_page((uint32_t)st, k)) < NPAGES; k++)
            if (str_eq(PAGES[i].title, cur_page()->title))
                to = i;
        for (d = 0; to >= NPAGES && d < (int32_t)(2u * NSTAGE); d++) {   /* 0, -1, -2 .. then +1, +2 .. */
            int32_t s2 = d < (int32_t)NSTAGE ? st - d : st + d - (int32_t)NSTAGE + 1;
            if (s2 >= 0 && s2 < (int32_t)NSTAGE)
                to = stage_page((uint32_t)s2, 0);
        }
        if (to < NPAGES) {
            page_go(to);
            return;
        }
    }
    i = ui.page;
    while (i > 0u && PAGES[i - 1u].fam == fam && !page_shown(&PAGES[i - 1u]))
        i--;
    ui.page = (uint8_t)(i > 0u && PAGES[i - 1u].fam == fam ? i - 1u : page_first(fam));
    ui.fam_last[fam] = ui.page;
    page_entered();
}

static void go_home(void)
{
    ui.page = (uint8_t)page_first(FAM_TRK);
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    ui.force = 1;
}

/* ------------------------------------------------------- track setup --- */
/* LIVE: no factory sequence patterns. Loading a sound (factory or user preset) never
 * writes the sequencer: every pattern is the one the player records or enters. */

/* the voices' sounds at power-on and NEW (engine, preset), 28 Nov 2026: chords, bass, lead. INIT JUNO, INIT ACID, INIT
 * JUNO: plain saws, dry (trk_def_sound) */
static const uint8_t TRK_DEF[NPART][2] = {{ENGI_JUNO, JUNO_INIT}, {ENGI_ACID, ACID_INIT}, {ENGI_JUNO, JUNO_INIT}};
#define PAT_LEN_DEF 64u                                  /* (28 Nov 2026) a new pattern: 4 bars on every voice and the lane */


static void track_defaults_steps(track_t *t) { steps_clear(t); }

/* what loading a sound (factory or user preset) leaves alone: the mix (LEVEL, PAN, MUTE:
 * the TRACKS faders, and the track FILTER), the pattern parameters (LEN, DIV, SWING, GATE) and the key the part plays
 * in (ROOT, SCALE, QNT, CHORD: the song's; SEL + key sets the root of every part). The SLICER is
 * part of the sound: a factory preset turns it OFF (its defaults), a user preset brings its own */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_SLEN && i <= P_SGATE) ||
           (i >= P_ROOT && i <= P_QUANT) || i == P_CHORD || i == P_TFLT || i == P_STRUM || i == P_VLEAD;
}

/* a sound made dry: every FX slot OFF, no send (a voice's own start, an INIT preset) */
static void sound_dry(track_t *t)
{
    uint32_t k;
    for (k = 0; k < NXSLOT; k++)                       /* (wave 5) every FX slot OFF, no send */
        xs_defaults(t->p, k, XT_OFF);
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
}

/* (28 Nov 2026) an engine's INIT preset (INIT ACID, INIT JUNO, INIT ELEMNT, INIT PLAITS: its plain start), else its first */
static int preset_is_init(const char *n) { return n[0] == 'I' && n[1] == 'N' && n[2] == 'I' && n[3] == 'T' && n[4] == ' '; }
static uint32_t eng_init_preset(uint32_t ei)
{
    const engine_t *e = ENGINES[ei % NENGINES];
    uint32_t k;
    for (k = 0; k < e->npresets; k++)
        if (preset_is_init(e->presets[k].name))
            return k;
    return 0;
}

/* preset pi of the engine the track asked for: the whole sound (not the pattern parameters) */
static void apply_preset_to(track_t *t, uint32_t pi)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    uint32_t i;
    if (is_drum(t))
        return;
    sound_change(t);                                  /* (2.6: what sounds fades out with the old sound, no click) */
    panic_req |= (uint8_t)(1u << trk_index(t));       /* MONO/POLY may change: release what sounds */
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    if (!e->npresets)
        return;
    pi %= e->npresets;
    t->preset = (uint8_t)pi;
    for (i = 0; i < P_E0; i++)                        /* the rest of the sound to its defaults: a preset */
        if (!param_kept(i))
            t->p[i] = TP[i].def;                     /* sounds the same after any edit (not the pattern, not the mix) */
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)e->presets[pi].e[i];
    t->p[P_ATK] = e->presets[pi].env[0];
    t->p[P_DEC] = e->presets[pi].env[1];
    t->p[P_SUS] = e->presets[pi].env[2];
    t->p[P_REL] = e->presets[pi].env[3];
    t->p[P_ED_FLT] = e->presets[pi].fenv;
    t->p[P_ED_FX] = preset_trim(t->eng_req % NENGINES, pi);  /* level-matched (tools/level_presets.py) */
    t->p[P_VOICE] = e->presets[pi].mono ? V_LEGATO : V_POLY;   /* mono presets keep the legato feel */
    {   /* the rest of the patch: sends, arpeggiator (never a pattern: LIVE) */
        static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
        const preset_t *pr = &e->presets[pi];
        for (i = 0; i < 4u; i++) {
            t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
            t->p[P_AMODE + i] = (int16_t)(pr->arp[i] ? pr->arp[i] - 1 : TP[P_AMODE + i].def);
        }
        preset_extras(t->p, pr);                     /* glide, pitch / LFO modulation, voice mode */
    }
    voice_from_engine(t->p, t->eng_req % NENGINES, 0);   /* (wave 4) its filter values onto the voice filter */
    t->p[P_L2RATE] = TP[P_L2RATE].def;               /* (wave 5) LFO 2 and the matrix as a fresh sound has them; */
    t->p[P_L2WAVE] = TP[P_L2WAVE].def;
    mx_clear_sound(trk_index(t));
    fx_from_legacy(t->p, 0);                         /* its sends (and DIST) as FX slots; its LFO > SHP, ENV > SHP */
    mx_from_legacy(trk_index(t), t->p, t->eng_req % NENGINES);   /* as grid cells */
    if (preset_is_init(e->presets[pi].name))
        sound_dry(t);                                /* (28 Nov 2026) an INIT loads dry; the other factory presets wet */
}

static void set_engine_of(track_t *t, uint32_t ei);
/* (PHEBUS: no effects by default, plain saws) a voice's own start (power-on, NEW, RESET VOICE; TRK_DEF), dry: no FX slot,
 * no send, no arp, no chord (a factory preset loaded later still brings its own sends). 28 Nov 2026: voice 1 the chords and
 * voice 3 the lead, INIT JUNO polyphonic; voice 2 the bass, INIT ACID as a plain, full bass: MONO, an octave down, the
 * filter opened up (CUTOFF 100 of 127, about 1.5 kHz on the 303), RESO 0, no filter envelope, no drive */
static void trk_def_sound(track_t *t, uint32_t i)
{
    i %= NPART;
    set_engine_of(t, TRK_DEF[i][0]);
    apply_preset_to(t, TRK_DEF[i][1]);
    sound_dry(t);
    t->p[P_VOICE] = i == 1u ? V_MONO : V_POLY;
    t->p[P_TRANS] = i == 1u ? -12 : 0;
    t->p[P_CHORD] = 0;
    if (i == 1u) {
        t->p[P_FCUT] = 100;
        t->p[P_FRES] = 0;
        t->p[P_ED_FLT] = 0;
        t->p[P_FDRV] = 0;
    }
}

/* the engine's defaults and its first preset. With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
static void set_engine_of(track_t *t, uint32_t ei)
{
    const engine_t *e = ENGINES[ei % NENGINES];
    uint32_t i;
    if (is_drum(t))
        return;
    fm1_irq_off();
    locks_restore(t);                                 /* (a lock in force: its base first, then the new sound) */
    sound_change(t);                                  /* (2.6: the sound as it is, before anything new is written) */
    t->eng_req = (uint8_t)(ei % NENGINES);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    apply_preset_to(t, 0);
    fm1_irq_on();
}

static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)                     /* (wave 4: the ids after P_E7 too) */
        if (i < P_E0 || i > P_E7)
            t->p[i] = TP[i].def;
    t->p[P_SLEN] = PAT_LEN_DEF;                       /* (4 bars; TP's 16 stays what old formats' conversions fill in) */
    if (trk_index(t) < NPART) {                       /* (wave 5) no matrix cell, no SPICE */
        memset(kx[trk_index(t)], 0, sizeof kx[0]);      /* (29 Nov 2026) KEYS OPEN, FOLLOW OFF */
        mx_clear_sound(trk_index(t));
        mxt[trk_index(t)].spice = 0;
    } else {
        drum_spice = 0;
    }
    track_defaults_steps(t);
}

/* switch engine (its defaults + first preset) and say so */
static void select_engine(uint32_t e)
{
    if (is_drum(TSEL))
        return;
    set_engine(e);
    ui_say("ENGINE ", ENGINES[TSEL->eng_req]->name);
    ui.force = 1;
}

/* (PHEBUS wave 4) Type ty on track t (seq.c vtype_switch), and the screen told */
static void vtype_set(track_t *t, uint32_t ty)
{
    if (is_drum(t) || ty >= NVTYPE)
        return;
    vtype_switch(t, ty);
    if (t == TSEL)
        sync_reload = 1;
    ui.force = 1;
}

/* the factory presets as one list by kind (basses, keys, organs, pads, leads, plucks and bells, stabs,
 * the rest), then the used user presets: the PRESETS knob and the PRESETS page browse it. By name: an
 * engine's preset table may change order; tests/ui_pages_test.c checks every preset is here once */
enum { BK_BASS, BK_KEYS, BK_ORGAN, BK_PAD, BK_LEAD, BK_PLUCK, BK_STAB, BK_FX, BK_INIT };
static const char *const BANK_KIND[] = {"BASS", "KEYS", "ORGN", "PAD", "LEAD", "PLCK", "STAB", "FX", "INIT"};
static const struct { uint8_t kind, e; const char *name; } BANK[] = {   /* the PRESETS list: each track sees its engines' */
    /* ACID (track 1) */
    {BK_INIT, ENGI_ACID, "INIT ACID"}, {BK_BASS, ENGI_ACID, "TB ACID"}, {BK_BASS, ENGI_ACID, "TB SQUARE"}, {BK_BASS, ENGI_ACID, "TB DIRTY"},
    {BK_BASS, ENGI_ACID, "TB DEEP"}, {BK_BASS, ENGI_ACID, "TB SQUELCH"}, {BK_BASS, ENGI_ACID, "TB RUBBER"},
    /* JUNO (tracks 1 and 2) */
    {BK_INIT, ENGI_JUNO, "INIT JUNO"}, {BK_BASS, ENGI_JUNO, "JUNO BASS"}, {BK_BASS, ENGI_JUNO, "SUB 106"}, {BK_KEYS, ENGI_JUNO, "JUNO KEYS"},
    {BK_ORGAN, ENGI_JUNO, "JUNO ORGAN"}, {BK_PAD, ENGI_JUNO, "JUNO STRING"}, {BK_PAD, ENGI_JUNO, "JUNO PAD"},
    {BK_PAD, ENGI_JUNO, "JUNO SWEEP"}, {BK_LEAD, ENGI_JUNO, "JUNO LEAD"}, {BK_LEAD, ENGI_JUNO, "JUNO HOOVER"},
    {BK_STAB, ENGI_JUNO, "JUNO BRASS"}, {BK_STAB, ENGI_JUNO, "JUNO STAB"},
    /* ELEMENTS (track 2) */
    {BK_PAD, ENGI_ELEM, "BOW STRING"}, {BK_PAD, ENGI_ELEM, "BOW GLASS"}, {BK_BASS, ENGI_ELEM, "BOW BASS"},
    {BK_LEAD, ENGI_ELEM, "PIPE"}, {BK_LEAD, ENGI_ELEM, "BREATHY"}, {BK_LEAD, ENGI_ELEM, "BLOWN BELL"},
    {BK_FX, ENGI_ELEM, "BOUNCE BAR"}, {BK_FX, ENGI_ELEM, "MARBLES"}, {BK_PLUCK, ENGI_ELEM, "RATTLE BELL"},
    {BK_PLUCK, ENGI_ELEM, "PICKED BAR"}, {BK_PLUCK, ENGI_ELEM, "PICK CHIME"},
    {BK_PAD, ENGI_ELEM, "OMINOUS"}, {BK_PAD, ENGI_ELEM, "DARK DRONE"}, {BK_INIT, ENGI_ELEM, "INIT ELEMNT"},
    /* PLAITS (track 3) */
    {BK_INIT, ENGI_PRISM, "INIT PLAITS"}, {BK_LEAD, ENGI_PRISM, "FOLD LEAD"}, {BK_BASS, ENGI_PRISM, "FOLD BASS"}, {BK_PLUCK, ENGI_PRISM, "WEST PLUCK"},
    {BK_PAD, ENGI_PRISM, "GLASS FOLD"}, {BK_PLUCK, ENGI_PRISM, "BUCHLA BELL"}, {BK_PAD, ENGI_PRISM, "FOLD DRONE"},
    {BK_LEAD, ENGI_PRISM, "SUPER SWARM"}, {BK_PAD, ENGI_PRISM, "SWARM PAD"}, {BK_PAD, ENGI_PRISM, "GLISS CLOUD"},
    {BK_FX, ENGI_PRISM, "GRAIN RAIN"}, {BK_BASS, ENGI_PRISM, "SWARM BASS"}, {BK_PAD, ENGI_PRISM, "TABLE SWEEP"},
    {BK_BASS, ENGI_PRISM, "TABLE BASS"}, {BK_KEYS, ENGI_PRISM, "DIGI KEYS"}, {BK_PAD, ENGI_PRISM, "VOX TABLE"},
    {BK_LEAD, ENGI_PRISM, "TABLE LEAD"}, {BK_ORGAN, ENGI_PRISM, "GLASS ORGAN"}, {BK_PAD, ENGI_PRISM, "OVERTONES"},
    {BK_PAD, ENGI_PRISM, "SPECTRAL PD"}, {BK_PLUCK, ENGI_PRISM, "ADD BELL"}, {BK_PAD, ENGI_PRISM, "STRING MCH"},
    {BK_PAD, ENGI_PRISM, "SOLINA MIN"}, {BK_ORGAN, ENGI_PRISM, "ORGAN CHRD"}, {BK_STAB, ENGI_PRISM, "HOUSE STAB"},
    {BK_STAB, ENGI_PRISM, "RAVE 5TH"}, {BK_PAD, ENGI_PRISM, "DREAM 69"},
    {BK_LEAD, ENGI_PRISM, "VA SAW LEAD"}, {BK_PAD, ENGI_PRISM, "VA PULSE PAD"}, {BK_BASS, ENGI_PRISM, "VCF BASS"},
    {BK_PAD, ENGI_PRISM, "VCF SWEEP"}, {BK_KEYS, ENGI_PRISM, "PD KEYS"}, {BK_LEAD, ENGI_PRISM, "PD RESO"},
    {BK_PLUCK, ENGI_PRISM, "FM BELL"}, {BK_BASS, ENGI_PRISM, "FM BASS"}, {BK_KEYS, ENGI_PRISM, "DX BANK A"},
    {BK_KEYS, ENGI_PRISM, "DX BANK B"}, {BK_KEYS, ENGI_PRISM, "DX BANK C"}, {BK_PAD, ENGI_PRISM, "FORMANT VOX"},
    {BK_LEAD, ENGI_PRISM, "GRAIN BUZZ"}, {BK_LEAD, ENGI_PRISM, "TERRAIN"}, {BK_PAD, ENGI_PRISM, "TERRAIN PAD"},
    {BK_PAD, ENGI_PRISM, "STR MACHINE"}, {BK_PAD, ENGI_PRISM, "POLY STRING"}, {BK_LEAD, ENGI_PRISM, "CHIP LEAD"},
    {BK_PLUCK, ENGI_PRISM, "CHIP ARP"}, {BK_PLUCK, ENGI_PRISM, "KS GUITAR"}, {BK_PLUCK, ENGI_PRISM, "KS HARP"},
    {BK_PLUCK, ENGI_PRISM, "MODAL BELL"}, {BK_PLUCK, ENGI_PRISM, "MODAL WOOD"}, {BK_FX, ENGI_PRISM, "NOISE SWEEP"},
    {BK_FX, ENGI_PRISM, "NOISE TONE"}, {BK_FX, ENGI_PRISM, "SPEECH"}, {BK_FX, ENGI_PRISM, "ROBOT WORDS"},
    {BK_FX, ENGI_PRISM, "PARTICLES"}, {BK_FX, ENGI_PRISM, "DROPLETS"}, {BK_FX, ENGI_PRISM, "PL KICK"},
    {BK_FX, ENGI_PRISM, "PL SNARE"}, {BK_FX, ENGI_PRISM, "PL HIHAT"},
};
#define NBANK (sizeof BANK / sizeof BANK[0])
static uint8_t bank_pi[NBANK];                       /* the preset index of each entry in its engine */
static uint8_t bank_ready;
static void bank_resolve(void)
{
    uint32_t i, k;
    for (i = 0; i < NBANK; i++) {
        const engine_t *e = ENGINES[BANK[i].e % NENGINES];
        bank_pi[i] = 0xFF;
        for (k = 0; k < e->npresets; k++)
            if (str_eq(e->presets[k].name, BANK[i].name))
                bank_pi[i] = (uint8_t)k;
    }
    bank_ready = 1;
}
/* BANK entry i in track t's list: its engine allowed there, and (Ben, 26 Nov 2026, first install: "Droplets, particle, robot,
 * speech, KS harp, KS Guitar, DX bank" silent) a PLAITS sound whose model fits the track's arena: on the device voices 1 and
 * 2 have the smaller arena (engines.c PHEBUS_ARENA_T12), and STRING plays on voice 3 only. Its sounds are left out of voices 1
 * and 2's lists (the Type stays, the OSC page says NOT ON THIS VOICE). The models no longer built (6-OP A B C, SPEECH,
 * PARTICLE) fit no voice: their sounds are in no list */
static int bank_ok(const track_t *t, uint32_t i)
{
    uint32_t m;
    if (!eng_allowed(t, BANK[i].e) || bank_pi[i] == 0xFF)
        return 0;
    if (BANK[i].e != ENGI_PRISM)
        return 1;
    m = (uint32_t)clamp(ENGINES[ENGI_PRISM]->presets[bank_pi[i]].e[0], 0, PRM_COUNT - 1);
    return prism_fits(t, m);                            /* (vtype.c: the fit test SELECT's Type walk uses too) */
}
/* the list a track browses: the factory sounds of its engines (bank_ok), then its engines' user presets.
 * pl_* walk it: n-th entry -> BANK index (< NBANK) or NBANK + user slot */
static uint32_t pl_entry(const track_t *t, uint32_t n)
{
    uint32_t i, k, c = 0;
    if (!bank_ready)
        bank_resolve();
    for (i = 0; i < NBANK; i++)
        if (bank_ok(t, i) && c++ == n)
            return i;
    for (i = 0; i < up_count(); i++) {
        k = up_nth(i);
        if (eng_allowed(t, up_engine(k)) && c++ == n)
            return NBANK + k;
    }
    return 0xFFFFu;
}
static uint32_t pl_total(const track_t *t)
{
    uint32_t i, c = 0;
    if (!bank_ready)
        bank_resolve();
    for (i = 0; i < NBANK; i++)
        c += (uint32_t)bank_ok(t, i);
    for (i = 0; i < up_count(); i++)
        c += eng_allowed(t, up_engine(up_nth(i)));
    return c;
}
static uint32_t preset_pos(uint32_t *total)          /* list index of the selected track's preset */
{
    uint32_t n, tot = pl_total(TSEL), cur = 0;
    for (n = 0; n < tot; n++) {
        uint32_t x = pl_entry(TSEL, n);
        if (user_of(TSEL) < UP_SLOTS ? x == NBANK + user_of(TSEL)
                                     : x < NBANK && BANK[x].e == TSEL->eng_req && bank_pi[x] == TSEL->preset)
            cur = n;
    }
    *total = tot;
    return cur;
}

/* list index n (< total) of track t -> engine, *k its preset; NENGINES = user preset, *k its slot */
static uint32_t preset_at_of(const track_t *t, uint32_t n, uint32_t *k)
{
    uint32_t x = pl_entry(t, n);
    if (x == 0xFFFFu) {
        *k = 0;
        return eng_default(t);
    }
    if (x >= NBANK) {
        *k = x - NBANK;
        return NENGINES;
    }
    *k = bank_pi[x];
    return BANK[x].e;
}
static uint32_t preset_at(uint32_t n, uint32_t *k) { return preset_at_of(TSEL, n, k); }

/* list index n into track t (2.6: MIDI Program Change, any track); 0 done, 1 no such sound */
static int preset_go_to(track_t *t, uint32_t n)
{
    uint32_t k, e;
    if (is_drum(t) || n >= pl_total(t))
        return 1;
    e = preset_at_of(t, n, &k);
    if (e == NENGINES)
        return up_load_to(t, k);
    if (e != t->eng_req)
        set_engine_of(t, e);
    apply_preset_to(t, k);
    ui.force = 1;
    return 0;
}
/* MIDI Program Change (2.6, after Felucca 1.5.1, PR #179 by @renebohne): seq.c queues it per track (the track its
 * channel plays, GLO > MIDI); here, in the main loop (a flash read, a sound loaded): a synth track takes the n-th sound
 * of the PRESETS list (0 the first factory sound, the user presets after the 153), the drum track kit n. A number past
 * the end does nothing (no wrap) */
static void pc_poll(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {
        uint32_t r = pc_req[i], n;
        char b[20];
        if (!r)
            continue;
        pc_req[i] = 0;
        n = r - 1u;
        if (is_drum(&trk[i])) {                         /* (wave 12) the n-th kit of PRESETS' list, all 16 slots; over a
                                                         * changed kit it asks first, as PRESETS (HOLD SAVE TO LOAD ..) */
            if (kit_pc(n))
                continue;                               /* (no such kit: the program is ignored) */
            sync_reload = 1;
            ui.force = 1;
            continue;
        } else if (preset_go_to(&trk[i], n)) {
            continue;
        }
        str_cpy(b, " PROG ", sizeof b);                /* (voices in words: VOICE 1, review 21, V2) */
        fmt_int(b + 6, (int32_t)n);
        work_say(UNDO_WHO[i], b, i);
        ui.force = 1;
    }
}
static void preset_turn(int32_t s);                  /* (ui_big.c: PRESETS turned s on a synth voice, the big list) */
static void preset_go(uint32_t n)                    /* load list index n into the selected track */
{
    uint32_t k, e = preset_at(n, &k);
    if (is_drum(TSEL))
        return;                                      /* one GM kit: nothing to browse */
    snd_undo(TSEL, NK_BROWSE);                       /* (28 Nov 2026) SAVE + OCT-: the sound before the browse */
    if (e == NENGINES) {
        up_load(k);
        return;
    }
    if (e != TSEL->eng_req)
        select_engine(e);
    apply_preset(k);
    ui.force = 1;
}

/* select track i (ALGORITHM, MIDI): its sound, pages and pattern from now on */
static void track_select(uint32_t i)
{
    if (i >= NTRK || i == song.sel)
        return;
    song.sel = (uint8_t)i;                           /* (wave 14: FX's STUTTER lane stays on screen: it is no voice) */
    rec_follow(i);                                   /* LIVE: recording follows the selected track (the lane's own take
                                                      * stays the lane's: seq.c) */
    ui.entry_open = 0;
    ui.cursor = 0;
    ui.bank = 0;
    sync_reload = 1;
    ui.force = 1;
}

/* ------------------------------------------------------- MIDI LEARN --- */
/* MIDI LEARN (SLOOP 2.6, after Felucca 1.5 by Leo Kuroshita, Discussion #170; the map: seq.c ml_tab). GLO held +
 * the black key F#3 turns it on and off. On: a knob turned on a track's page (the sound's pages, HOME, TRACKS' LEVEL
 * and PAN) picks its parameter on the selected track as it edits it; the next CC that comes (any channel IN hears) is
 * set to it, and stays until something else is learned on it or HOME > SYSTEM > LEARN CLEAR. Then turn the next knob.
 * One CC sets one parameter, a parameter has one CC: learning one again replaces both. The settings keep the map */
static struct { uint8_t on, pick, trk, id; } mlu;
static uint32_t ml_code(uint32_t id) { return id >= P_E0 && id <= P_E7 ? ML_E0 + id - P_E0 : id + 1u; }
static void ml_put(uint32_t i, uint32_t e)       /* (the ISR reads the entry: never half of one) */
{
    fm1_irq_off();
    ml_tab[i % ML_N] = (uint16_t)e;
    fm1_irq_on();
}
static uint32_t ml_count(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < ML_N; i++)
        n += (ml_tab[i] >> 9) != 0u;
    return n;
}
/* cc -> parameter id of track k, in place of what either had; 0 = no room, 2 = a CC that is never learned */
static uint32_t ml_learn(uint32_t cc, uint32_t k, uint32_t id)
{
    uint32_t i, e;
    if (!ml_free_cc(cc) || k >= NTRK || id >= P_COUNT)
        return 2;
    for (i = 0; i < ML_N; i++)
        if ((e = ml_tab[i]) >> 9 && ((e & 127u) == cc || ((e >> 9) == ml_code(id) && ((e >> 7) & 3u) == k)))
            ml_put(i, 0);
    for (i = 0; i < ML_N; i++)
        if (!(ml_tab[i] >> 9)) {
            ml_put(i, cc | k << 7 | ml_code(id) << 9);
            return 1;
        }
    return 0;
}
static int ml_clear_all(void)                    /* HOME > SYSTEM > LEARN CLEAR; 1 = there were */
{
    uint32_t i, n = ml_count();
    for (i = 0; i < ML_N; i++)
        ml_put(i, 0);
    if (n)
        settings_later = 1;                      /* (saved when quiet) */
    return n != 0u;
}
static void ml_toggle(void)                      /* GLO + F#3 */
{
    mlu.on = (uint8_t)!mlu.on;
    learn_shown = mlu.on;
    mlu.pick = 0;
    ml_arm = 0;
    ml_heard = 0;
    ui_message(mlu.on ? "LEARN: TURN A KNOB" : "LEARN DONE");
    ui.force = 1;
}
/* a knob turned parameter id of track t: picked while learning (ui_input.c) */
static void ml_knob(const track_t *t, uint32_t id)
{
    char b[16];
    if (!mlu.on || id >= P_COUNT)
        return;
    if (!mlu.pick || mlu.id != id || mlu.trk != (uint8_t)trk_index(t)) {
        mlu.trk = (uint8_t)trk_index(t);
        mlu.id = (uint8_t)id;
        b[0] = 'T';
        b[1] = (char)('1' + mlu.trk);
        b[2] = ' ';
        str_cpy(b + 3, track_desc(t, id)->label, 9);
        ui_say(b, ": SEND A CC");
    }
    mlu.pick = 1;
    ml_heard = 0;
    ml_arm = 1;
}
/* each frame: a CC heard for the picked parameter is learned */
static void ml_poll(void)
{
    uint32_t cc = ml_heard, r;
    char a[16], b[16];
    if (!cc)
        return;
    ml_heard = 0;
    if (!mlu.on || !mlu.pick)
        return;
    cc--;
    r = ml_learn(cc, mlu.trk, mlu.id);
    if (r != 1u) {
        ui_message(r ? "CC NOT LEARNABLE" : "LEARN FULL");
        return;
    }
    str_cpy(a, "CC", 4);
    fmt_int(a + 2, (int32_t)cc);
    str_cpy(a + str_len(a), " = VOICE ", 10);
    b[0] = (char)('1' + mlu.trk);
    b[1] = ' ';
    str_cpy(b + 2, track_desc(&trk[mlu.trk % NTRK], mlu.id)->label, 9);
    ui_say(a, b);
    mlu.pick = 0;
    ml_arm = 0;
    settings_later = 1;                          /* (saved when quiet) */
}
