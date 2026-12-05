/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVE screens, 240 x 240, in a teenage-engineering-like style: black, four colours (one per
 * track and per knob: blue, green, white, orange), white for what you touch, red for recording,
 * big numbers, lowercase labels, four dials at the bottom that show what KNOB 1..4 do.
 * Screens: TRACKS (the performance view), DRUMS (GRID / KIT, pads that flash on each hit), the
 * LAYERS (a function button held: what the 16 white keys and the knobs do now), HOLD (a hold to
 * confirm: clear, save), REC (armed). Every band is drawn into the canvas only when its
 * signature changed. */
static uint8_t drum_cursor;              /* the drum GRID's step anchor (its page of steps); drum_lane, the selected sound: drums.c */
static void trk_short_name(uint32_t c, char *b);
static void op_header(const char *tag, uint16_t tc, const char *title, uint32_t *cache);   /* ui_op.c */
static void op_trackbar(uint32_t *cache);
static void op_dials(const char *const lab[4], const char *const val[4], const int32_t ratio[4], uint32_t locked,
                     uint32_t dim, uint16_t col, uint32_t sig, uint32_t *cache);   /* (ui_drum.c) */
static const uint16_t *dial_tint;                       /* (ui_drum.c) */
static void dval_fit(char *b);                          /* (ui_drum.c) */
static void op_home_body(void);
static void drum_param_set(uint32_t id, int32_t v);    /* (ui_drum.c) */
static int32_t snd_val(uint32_t l, uint32_t id);        /* (ui_drum.c) */
static uint8_t op_bar_home;                            /* (ui_op.c op_trackbar: HOME's strip, five places) */
static void op_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c);
static uint16_t bk_drawn;                               /* (ui_op.c: the black keys drawn with a job, for the lights) */
static uint32_t bk_drawn_f;                             /* (.. the frame; wave 13: the STUTTER lane's too, ui_stut.c) */
static void op_badge(int32_t x, int32_t y, char ch, uint16_t bg);
static int on_drum_page(void) { return cur_page()->scope == SC_DRUM; }
static int stl_shown(void);                            /* (ui_stut.c) */

/* ---------------------------------------------------------------- style --- */
#define TE_G1 G_1                        /* tiles (gfx.c's one grey ramp) */
#define TE_G2 G_2                        /* empty steps, dial tracks (never text) */
#define TE_G3 G_3                        /* labels */
#define TE_G4 G_4                        /* secondary text */
#define TE_RED RGB(255, 44, 52)          /* recording, erasing */
#define TE_MUTE RGB(255, 196, 40)        /* a muted track: a yellow M, as Ableton (SPEC.md, 20 Nov 2026) */
#define TE_SOLO RGB(150, 215, 255)       /* a soloed track: an ice-blue S, as Ableton (review 15: never the alien's blue) */
/* Ben's palette (SPEC.md, 20 Nov 2026; wave 11, Ben 23 Nov 2026, 11:33: "That teal is meant to be drums ... Happy to keep it
 * with just swapping the surf green to drums"): voice 1 purple, 2 blue, 3 coral, 4 (drums) teal. The one place the voices'
 * colours are set: every screen, graph, head and light takes them from here */
static const uint16_t TE_COL[4] = {RGB(140, 118, 240), RGB(40, 160, 245), RGB(255, 128, 108), RGB(20, 196, 170)};
static const uint16_t TE_MID[4] = {RGB(92, 78, 158), RGB(26, 106, 162), RGB(168, 84, 71), RGB(13, 129, 112)};
static const uint16_t TE_DIM[4] = {RGB(48, 40, 82), RGB(14, 54, 83), RGB(87, 44, 37), RGB(7, 67, 58)};
/* (review of 1.0.15, Ben 4 Dec 2026: "unselected tabs easy to read") a voice's colour for text that is not the one shown or
 * touched (the unselected tabs, an unchosen name): 4.5:1 or more on black, where TE_MID (3:1 for the purple) is for fills */
static const uint16_t TE_TXT[4] = {RGB(120, 102, 210), RGB(30, 130, 200), RGB(200, 100, 85), RGB(14, 140, 122)};
#define TE_DRUM TE_COL[3]
/* Ben's rule (SPEC.md, 20 Nov 2026): a voice's colour means "this acts on that voice". A knob strip is tinted by what
 * each knob acts on: 0..3 a track, 4 neutral (general or global controls). knob_tint[] is set by the screen that draws
 * the strip, just before op_dials. */
#define TINT_NEUTRAL 4u
static const uint16_t *const TE_TINTS[3] = {TE_COL, TE_MID, TE_DIM};
static uint8_t knob_tint[4] = {0, 1, 2, 3};
static uint16_t tint_col(uint32_t k, uint32_t shade)    /* shade 0 full, 1 mid, 2 dim */
{
    static const uint16_t NEU[3] = {G_4, G_3, G_2};
    uint32_t v = knob_tint[k & 3u];
    return v < 4u ? TE_TINTS[shade][v] : NEU[shade];
}
static void knob_tint_all(uint32_t v) { knob_tint[0] = knob_tint[1] = knob_tint[2] = knob_tint[3] = (uint8_t)v; }

static void te_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)     /* filled circle */
{
    int32_t y, x;
    for (y = -r; y <= r; y++)
        for (x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r)
                cv_pset(cx + x, cy + y, c);
}
/* a dial: a 270-degree ring (lit up to the value), a pointer; ratio 0..1000, -1 = a plain ring */
static void te_dial(int32_t cx, int32_t cy, int32_t r, int32_t ratio, uint16_t c, uint16_t dim)
{
    int32_t i, end = ratio < 0 ? 768 : ratio * 768 / 1000;
    for (i = 0; i <= 768; i += 8) {
        uint32_t a = (uint32_t)(384 + i) & 1023u;
        int32_t co = SINE[(a + 256u) & 1023u], si = SINE[a], k;
        uint16_t col = ratio < 0 || i <= end ? c : dim;
        for (k = r - 2; k <= r; k++)
            cv_pset(cx + ((co * k) >> 15), cy + ((si * k) >> 15), col);
    }
    if (ratio >= 0) {
        uint32_t a = (uint32_t)(384 + end) & 1023u;
        int32_t co = SINE[(a + 256u) & 1023u], si = SINE[a];
        cv_line(cx, cy, cx + ((co * (r - 4)) >> 15), cy + ((si * (r - 4)) >> 15), C_WHITE);
        te_disc(cx, cy, 2, C_WHITE);
    }
}
static uint32_t studio_hash(uint32_t h, const char *p)
{ while (*p) h = h * 31u + (uint8_t)*p++; return h; }
static void te_upper(char *d, const char *s, uint32_t n)   /* (d may be s) */
{
    uint32_t i;
    for (i = 0; i + 1u < n && s[i]; i++)
        d[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i];
    d[i] = 0;
}
/* (review V2) a name with a space (LFO 1, FX 1) set tight: the space 3 px, so a grid's column of 32 px keeps it whole and apart;
 * draw 0: only its width */
static int32_t cv_text_tight(int32_t x, int32_t y, const char *s, uint16_t c, int draw)
{
    int32_t x0 = x;
    char b[2] = {0, 0};
    for (; *s; s++) {
        if (*s == ' ') {
            x += 3;
            continue;
        }
        b[0] = *s;
        if (draw)
            cv_text(x, y, &FONT_S, b, c);
        x += text_w(&FONT_S, b);
    }
    return x - x0;
}
/* (review V5) a name set narrow, 7 px a letter and 3 a space, where a tile's room is short (the mixer's tiles with an M or S
 * tab); draw 0: its width only */
static int32_t cv_text_narrow(int32_t x, int32_t y, const char *s, uint16_t c, int draw)
{
    int32_t x0 = x;
    char b[2] = {0, 0};
    for (; *s; s++) {
        b[0] = *s;
        if (*s != ' ' && draw)
            cv_text(x, y, &FONT_S, b, c);
        x += *s == ' ' ? 3 : 7;
    }
    return x - x0 - (x > x0 ? 1 : 0);
}
static void te_text_c(int32_t cx, int32_t y, const char *s, uint16_t c)   /* centred on cx */
{
    cv_text(cx - text_w(&FONT_S, s) / 2, y, &FONT_S, s, c);
}
#include "ui_cue.c"                /* (5 Dec 2026) the screen's cues: header band, stage, knob cues */


static void studio_open(uint32_t scope)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++) if (PAGES[i].scope == scope) {
        ui.page = (uint8_t)i; song.seq_mode = 0; ui.force = 1;
        ui.msg_t = 0; ui.entry_open = 0; return;
    }
}
/* LIVE: REC, on any page. One record arm, on the selected track (it follows ALGORITHM). No
 * click (seq.c): playing, recording starts at once; stopped, REC arms and the first note
 * starts the loop. REC again stops recording / cancels the arm (playback continues). */
static void rec_toggle(void)
{
    if (song.rec || rec_wait) {
        song.rec = 0;
        rec_wait = 0;
        ui_message("REC OFF");
        return;
    }
    rec_lane = (uint8_t)stl_shown();    /* (wave 14) on FX's STUTTER lane: its own take (the PERFORM pads, hold FX), no
                                         * voice armed by surprise */
    if (song.playing)
        rec_begin();                    /* playing: record now */
    else
        rec_wait = 1;                   /* stopped: the first note starts it */
}



/* --------------------------------------------------------------- TRACKS --- */
/* swing, MPC style: "62%" */
static void swing_str(char *b, int32_t v)            /* 0 straight .. 100 the most (params.c F_SWING) */
{
    fmt_int(b, clamp(v, 0, 100));
}

/* HOME's knobs (Ben, 29 Nov 2026, by picker: "KNOB 1 CUTOFF, KNOB 2 DECAY (fixed), KNOB 3 SLICER (left off, then depth 0 to
 * 100 %), KNOB 4 SPICE (LEVEL leaves HOME; it stays on the mixer and hold EDIT + PRESETS)"), for the voice ALGORITHM picks, 1, 2,
 * 3 or the drums; and a fifth position past DR, FX (home_fx: the drums stay selected under it): "KNOB 1 LANE (the FX sequence
 * on/off), FILTER (DJ sweep: centre clean, left low-pass, right high-pass), SPACE (delay + reverb throw)" and FOLLOW on / off for
 * voices 2 and 3 together; a tap of FX there opens the FX step sequencer (ui_nav.c). Turned: ui_input.c tracks_edit.
 *   CUTOFF  a synth voice's voice filter; the drums' track FILTER (P_TFLT)
 *   DECAY   a synth voice: the amp ENV's DECAY, and how long a note lasts: SUSTAIN at the top (the dial full, "SUS"), it only
 *           holds; turned down from there SUSTAIN goes to 0 and the note dies away over DECAY (until 29 Nov 2026 the knob moved
 *           DECAY alone, which the dry starting sounds, SUSTAIN full, never let be heard). The drums: the selected sound's
 *           decay, a HEX sound's DEC; a CLASSIC sound's tone DECAY and noise NS DEC together (its hats, clap, cymbals and
 *           shaker are noise: the tone's DECAY alone did nothing on them)
 *   SLICER  the voice's (the drums': the kit's) SLICER: fully left OFF; a turn right ON (as it was, else STUT) at DEPTH 0 %,
 *           then DEPTH up to 100 %
 *   SPICE   the voice's (the drums') SPICE, 0..100 % (spice.c) */
static uint8_t home_fx;                                 /* HOME's ALGORITHM at FX, the fifth position (song.sel stays DR) */
static uint8_t sl_last[NTRK];                           /* (KNOB 3) each voice's SLICER type while on, for switching it on again */
/* ALGORITHM turned on HOME: 1, 2, 3, DR, then FX (only here; elsewhere it stops at DR) */
static void home_algo(int32_t s)
{
    if (home_fx) {
        if (s < 0)
            home_fx = 0, ui.force = 1;
        return;
    }
    if (s > 0 && song.sel == TRK_DRUM) {
        home_fx = 1;
        ui.force = 1;
        return;
    }
    track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
}
#define HOME_SUS 128                                    /* (DECAY's place past DECAY 127: SUSTAIN on, the note held) */
static int32_t home_dec_pos(const track_t *t) { return t->p[P_SUS] ? HOME_SUS : t->p[P_DEC]; }
/* the drums: which of the selected CLASSIC sound's decays HOME's DECAY moves (bit 0 the tone's, bit 1 the noise's); a HEX
 * sound's DEC: 1 */
static uint32_t home_ddec(void)
{
    uint32_t l = drum_lane & 15u, m = 0;
    const uint8_t *sn = lane_snd(l);
    const dlfo_t *lf = lane_lfo(l);
    if (drum_model() != DM_SYN)
        return 1u;
    if (dsp_get(DM_SYN, sn, lf, l, DSP_S0 + DS_WAVE) && dsp_get(DM_SYN, sn, lf, l, DSP_S0 + DS_TONE))
        m |= 1u;
    if (dsp_get(DM_SYN, sn, lf, l, DSP_S0 + DS_NOISE) && dsp_get(DM_SYN, sn, lf, l, DSP_S0 + DS_NLVL))
        m |= 2u;
    return m ? m : 1u;
}
/* the drums' DECAY shown: the tone's while the sound has one, else the noise's */
static uint32_t home_ddec_id(void)
{
    return drum_model() != DM_SYN ? DSP_DEC : (home_ddec() & 1u) ? DSP_S0 + DS_DECAY : DSP_S0 + DS_NDEC;
}
/* the selected drum sound's decay moved by sk: a CLASSIC sound's tone DECAY and noise NS DEC together (each by its own range),
 * a HEX sound's DEC. HOME's KNOB 2 and hold ENV + PRESETS (envelope LENGTH) both turn it (30 Nov 2026) */
static void home_ddec_move(int32_t sk)
{
    uint32_t m = home_ddec(), l = drum_lane & 15u, model = drum_model(), b;
    for (b = 0; b < 2u; b++) {
        uint32_t id = model != DM_SYN ? DSP_DEC : b ? DSP_S0 + DS_NDEC : DSP_S0 + DS_DECAY;
        const param_desc_t *d = dsp_desc(model, lane_snd(l), id);
        if ((m >> b) & 1u && d)
            drum_param_set(id, clamp(snd_val(l, id) + sk, d->min, d->max));
    }
}
/* knob k's label, value, dial (0..1000; -1 none) on HOME as it stands; 0: nothing to turn (dim) */
static int home_dial(uint32_t k, const char **lab, char *v, int32_t *ratio)
{
    track_t *t = TSEL;
    const param_desc_t *d;
    const char *u;
    int32_t x;
    static const char *const LV[4] = {"CUTOFF", "DECAY", "SLICER", "SPICE"}, *const LF[4] = {"LANE", "FILTER", "SPACE", "FOLLOW"};
    *lab = home_fx ? LF[k & 3u] : LV[k & 3u];
    *ratio = 0;
    if (home_fx) {
        switch (k) {
        case 0:
            str_cpy(v, stl.act ? "ON" : "OFF", 8);
            *ratio = stl.act ? 1000 : 0;
            break;
        case 1:
            x = song.g[G_FILT];
            param_format(&GP[G_FILT], x, v, &u);
            *ratio = (x + 64) * 1000 / 127;
            break;
        case 2:
            fmt_int(v, fx_space);
            *ratio = fx_space * 10;
            break;
        default: {
            uint32_t f = (kx[1][KX_FOLLOW] ? 1u : 0u) | (kx[2][KX_FOLLOW] ? 2u : 0u);
            str_cpy(v, f == 3u ? "ON" : f == 1u ? "V2" : f == 2u ? "V3" : "OFF", 8);   /* (one of them on, from its KEY page) */
            *ratio = f == 3u ? 1000 : f ? 500 : 0;
            break;
        }
        }
        return 1;
    }
    if (k == 0u) {
        x = is_drum(t) ? t->p[P_TFLT] : t->p[P_FCUT];
        d = is_drum(t) ? &TP[P_TFLT] : &TP[P_FCUT];
    } else if (k == 1u && is_drum(t)) {
        uint32_t id = home_ddec_id();
        if (!(d = dsp_desc(drum_model(), lane_snd(drum_lane), id))) {
            str_cpy(v, "--", 8);
            return 0;
        }
        x = dsp_get(drum_model(), lane_snd(drum_lane), lane_lfo(drum_lane), drum_lane, id);
    } else if (k == 1u) {
        x = home_dec_pos(t);
        if (x == HOME_SUS) {
            str_cpy(v, "SUS", 8);   /* (Ben, 5 Dec: the HOME value reads SUS) */
            *ratio = 1000;
            return 1;
        }
        d = track_desc(t, P_DEC);
        param_format(d, x, v, &u);
        dval_fit(v);
        *ratio = x * 1000 / HOME_SUS;
        return 1;
    } else if (k == 2u) {
        if (t->p[P_SLCR] == SL_OFF) {
            str_cpy(v, "OFF", 8);
            return 1;
        }
        fmt_int(v, (t->p[P_SLDEPTH] * 100 + 63) / 127);
        *ratio = t->p[P_SLDEPTH] * 1000 / 127;
        return 1;
    } else {
        x = (int32_t)spice_pct(t);
        fmt_int(v, x);
        *ratio = x * 10;
        return 1;
    }
    param_format(d, x, v, &u);
    dval_fit(v);
    *ratio = (x - d->min) * 1000 / (d->max > d->min ? d->max - d->min : 1);
    return 1;
}
static void studio_tracks_draw(void)
{
    static uint32_t head, footer, bar, strip;
    {   /* (PHEBUS wave 2: the header's title was empty since the song cut) the pattern playing, A..D, as the Rytm names
         * its pattern; none stored or picked yet: the instrument's name */
        char ti[2] = {(char)('A' + (live_sec & 3)), 0};
        cue_chip_state();
        cue_band("HOME", C_BLACK, 0, 0, 0, live_sec >= 0 && live_sec <= 3 ? ti : 0, &head);   /* (the screen's cues: the pattern's
                                                         * letter at the right, HOME only) */
        cue_chip = 0;
        cue_strip(home_fx ? G_4 : TE_COL[song.sel & 3u], &strip);
    }
    op_home_body();                                    /* the deck, the selected track, the four lanes (ui_op.c) */
    {   /* the four knobs as home_dial has them. (wave 7) the pages' dials: one tall face in fixed 40 px columns, no units (as
         * the ENV page shows a decay), so all four values are one size; a voice's in its colour, the FX position's white-grey
         * (the whole mix) */
        static char v[4][12];
        static uint16_t tint[4];
        const char *lab[4], *val[4] = {v[0], v[1], v[2], v[3]};
        int32_t ratio[4];
        uint32_t k, dim = 0, sig = song.sel * 31u + 0x40E5u + home_fx * 977u;
        uint16_t col = home_fx ? TE_G4 : TE_COL[song.sel & 3u];
        for (k = 0; k < 4u; k++) {
            if (!home_dial(k, &lab[k], v[k], &ratio[k]))
                dim |= 1u << k;
            tint[k] = col;
        }
        dial_tint = tint;
        op_dials(lab, val, ratio, 0, dim, col, sig, &footer);
        dial_tint = 0;
    }
    op_bar_home = 1;                                   /* (the strip with HOME's fifth position, FX) */
    op_trackbar(&bar);
    op_bar_home = 0;
}

/* ---------------------------------------------------------------- DRUMS --- */
static const char *const LV_NAME[4] = {"norm", "ghost", "soft", "hard"};
/* the level order of the knobs: ghost < soft < norm < hard */
static const uint8_t LV_UP[4] = {LV_GHOST, LV_SOFT, LV_NORM, LV_HARD};
static uint16_t lvl_col(uint32_t lvl)                   /* a hit's colour by its level */
{
    return lvl == LV_GHOST ? TE_DIM[3] : lvl == LV_SOFT ? TE_MID[3] : lvl == LV_HARD ? C_WHITE : TE_DRUM;
}
static uint16_t vel_col(uint32_t vel) { return lvl_col(vel_lvl(vel)); }   /* .. a drum trig's by its velocity's band */
static uint16_t pad_lit[DRUM_LANES];                   /* pads and key LEDs: frames left lit */
static uint8_t key_lit[27];                             /* menu NOTES, a synth track: frames its key stays lit */
static uint8_t key_lit_trk = 0xFF;                      /* (the track key_lit is for) */
static uint8_t op_note = 60, op_hit;                    /* the selected synth track: its last note, frames since (8 .. 0) */

static void pads_tick(void)                             /* once a frame: the hits since the last one */
{
    uint32_t i, hits, n[NPART][4], k, w;
    fm1_irq_off();
    hits = drums.hits;
    drums.hits = 0;
    for (i = 0; i < NPART; i++)
        for (w = 0; w < 4u; w++) {
            n[i][w] = note_hits[i][w];
            note_hits[i][w] = 0;
        }
    fm1_irq_on();
    for (i = 0; i < DRUM_LANES; i++) {
        if ((hits >> i) & 1u) pad_lit[i] = 6;
        else if (pad_lit[i]) pad_lit[i]--;
    }
    /* a synth track: each note it started lights its key 6 frames (~0.1 s), so a short sequencer note
     * (a 1/16 at GATE 50 %: 60..80 ms) is seen even when it ends between two frames */
    if (song.sel != key_lit_trk) {
        memset(key_lit, 0, sizeof key_lit);
        key_lit_trk = song.sel;
    }
    for (k = 0; k < 27u; k++)
        if (key_lit[k])
            key_lit[k]--;
    if (op_hit)
        op_hit--;
    if (song.sel < NPART)                               /* the track's scene answers its notes (ui_op.c) */
        for (k = 0; k < 128u; k++)
            if ((n[song.sel][k >> 5] >> (k & 31u)) & 1u) {
                op_note = (uint8_t)k;
                op_hit = 8;
            }
    if (song.sel < NPART && (n[song.sel][0] | n[song.sel][1] | n[song.sel][2] | n[song.sel][3]))
        for (k = 0; k < 27u; k++) {
            uint32_t note = kb_map(TSEL, k);
            if (note < 128u && (n[song.sel][note >> 5] >> (note & 31u)) & 1u)
                key_lit[k] = 6;
        }
}

#include "ui_grid.c"               /* the step GRID on every track (Elektron style) */
#include "ui_stut.c"               /* (PHEBUS) the STUTTER lane (wave 14: FX's STUT, after MIX) */
#include "ui_drum.c"               /* (PHEBUS wave 3) the drum screen, the Rytm's way */
#include "ui_kit.c"                /* (wave 12) changing a drum sound, a whole kit; SAVE > KITS */


/* the DRUMS screen (the SC_DRUM page): the STUTTER lane (ui_stut.c, FX's STUT on any voice), a synth track's GRID
 * (ui_grid.c), the drum screen or its MUTE mode (ui_drum.c) */
static __attribute__((noinline)) void drum_screen_draw(void)
{
    uint32_t len = trk_len(TDRUM);
    if (stl_shown()) {                                  /* (wave 14: FX's STUT, whichever voice is selected) */
        stl_draw();
        return;
    }
    if (song.sel != TRK_DRUM) {
        sg_draw();
        return;
    }
    if (drum_cursor >= len)
        drum_cursor = (uint8_t)(len - 1u);
    if (drum_keys == DK_MUTE)
        drum_mute_draw();
    else
        drum_main_draw();
}

static void drum_screen_input(uint32_t pressed, uint32_t home)
{
    uint32_t k, b;
    int32_t s;
    if (home == 1u) {
        go_home();
        return;
    }
    for (k = 0; k < NB; k++) if ((pressed >> panel.btn[k]) & 1u) {
        b = k;
        if (b == B_PLAY) {
            transport_req = song.playing ? 2 : 1;
        }
    }
    if (!sg_held && !stl_held && (s = panel_enc(EN_ALGO)) != 0)   /* the voice: the GRID stays, on the voice chosen (wave 14:
                                                         * 1, 2, 3, DRUM only; on the STUTTER lane the lane stays) */
        track_select((uint32_t)clamp((int32_t)song.sel + s, 0, 3));
    if (stl_shown()) {
        stl_input(pressed);
        return;
    }
    sg_follow();                                        /* (playing: the page the playhead goes onto) */
    if (song.sel != TRK_DRUM) {                         /* a synth track's GRID (ui_grid.c) */
        sg_synth_input(pressed);
        return;
    }
    drum_grid_input(pressed);                           /* (PHEBUS wave 3: ui_drum.c) */
}

/* ---------------------------------------------------------------- REC --- */
/* a big seven-segment digit, TE style: w x h, segments t thick */
static void te_digit(int32_t x, int32_t y, int32_t w, int32_t h, int32_t t, uint32_t d, uint16_t c)
{
    static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   /* gfedcba */
    uint32_t m = SEG[d % 10u];
    int32_t hh = h / 2;
    if (d % 10u == 1u) {                                /* a real 1 (review 14): a centred stem, a two-step flag, a foot */
        int32_t sx = x + (w - t) / 2;
        cv_rect(sx, y, t, h, c);
        cv_rect(sx - t, y + t, t, t, c);
        cv_rect(sx - 2 * t, y + 2 * t, t, t, c);
        cv_rect(x + w / 6, y + h - t, w - w / 3, t, c);
        return;
    }
    if (m & 0x01) cv_rect(x + t, y, w - 2 * t, t, c);                       /* a */
    if (m & 0x02) cv_rect(x + w - t, y + t, t, hh - t, c);                  /* b */
    if (m & 0x04) cv_rect(x + w - t, y + hh, t, hh - t, c);                 /* c */
    if (m & 0x08) cv_rect(x + t, y + h - t, w - 2 * t, t, c);               /* d */
    if (m & 0x10) cv_rect(x, y + hh, t, hh - t, c);                         /* e */
    if (m & 0x20) cv_rect(x, y + t, t, hh - t, c);                          /* f */
    if (m & 0x40) cv_rect(x + t, y + hh - t / 2, w - 2 * t, t, c);          /* g */
}

static uint8_t rec_shown;
/* the four tracks, compact, from y0: the one that records is framed in red */
static void rec_rows(uint32_t rt, uint32_t y0, uint32_t *cache)
{
    uint32_t sig = rt * 3u + rec_wait + pkit_gen * 977u + y0, i, j;
    for (i = 0; i < NTRK; i++) {
        char b[16];
        if (i == TRK_DRUM) drum_kit_name(b, sizeof b);
        else trk_short_name(i, b);
        sig = studio_hash(sig, b) + (uint32_t)trk[i].p[P_SLEN] * 31u;
        for (j = 0; j < NSTEP; j++) sig = sig * 3u + (uint32_t)trk_step_on(&trk[i], j);
    }
    if (!ui.force && sig == *cache)
        return;
    *cache = sig;
    cv_begin(240, 76, C_BLACK);
    for (i = 0; i < NTRK; i++) {
        const track_t *t = &trk[i];
        uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, 64), armed = i == rt;
        int32_t y = (int32_t)i * 19;
        char b[16];
        if (armed) cv_rect(0, y, 240, 18, TE_RED), cv_rect(1, y + 1, 238, 16, C_BLACK);
        cv_rect(4, y + 3, 12, 12, armed ? TE_COL[i] : TE_DIM[i]);
        if (i == TRK_DRUM) drum_kit_name(b, sizeof b);
        else trk_short_name(i, b);
        b[10] = 0;
        cv_text(22, y + 1, &FONT_S, b, armed ? C_WHITE : TE_G3);
        for (j = 0; j < 16u; j++) {
            uint32_t a = j * len / 16u, z = (j + 1u) * len / 16u, k, on = 0;
            if (z == a) z = a + 1u;
            for (k = a; k < z && k < NSTEP; k++) if (trk_step_on(t, k)) on = 1;
            cv_rect(106 + (int32_t)j * 8, y + 5, 6, 8, on ? (armed ? TE_COL[i] : TE_DIM[i]) : TE_G1);
        }
    }
    cv_blit(0, y0);
}

/* REC armed (stopped: waiting for the first note, or PLAY) or its count-in (seq.c). Armed, the dials say how it
 * records: KNOB 2 LENGTH (1, 2 or 4 bars), KNOB 3 START note / count, KNOB 4 QUANT 0 .. 100 % on a synth voice (5 Dec
 * 2026: how far a played note is pulled onto its step; ui_input.c rec_knobs). The four tracks stay in view; the REC LED
 * blinks while armed */
static void rec_screen_draw(void)
{
    static uint32_t head, body, rows, dials, bar;
    static char lu[4][8], vu[4][8];
    const char *lab2[4];
    uint32_t sig, rt = rec_lane ? NTRK : song.sel;     /* (wave 14: the lane's take frames no voice) */
    uint32_t blink = (fm1_ms / 250u) & 1u, count = ci_on;
    if (!rec_shown) {
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui.force = 1;
    }
    rec_shown = 1;
    /* (the screen's cues) the band: REC, red; the stage: the count-in's 4 3 2 1 in the 4x face, or the blinking disc and what
     * starts the take, large, then how to go or cancel */
    cue_band(count ? "COUNT-IN" : "REC", TE_RED, 0, 0, 0, 0, &head);
    {
        static uint32_t strip;
        cue_strip(TE_RED, &strip);
    }
    (void)rows;
    sig = 2000003u + rec_count * 13u + count * 17u + ci_beat * 19u + blink * 31u + rec_lane * 37u;
    if (ui.force || sig != body) {
        static const char *const L1[3] = {"PLAY A NOTE", "PRESS PLAY", "HOLD FX: PADS"};
        static const char *const L3[3] = {"PLAY: GO  REC: CANCEL", "REC: CANCEL", "PLAY: GO  REC: CANCEL"};
        uint32_t m = rec_count ? 1u : rec_lane ? 2u : 0u;   /* (wave 14: the lane's take, NOTE: no note starts it) */
        body = sig;
        cv_begin(240, CUE_STAGE_H, C_BLACK);
        if (count) {                                    /* the count-in: 4, 3, 2, 1 */
            char d[2] = {(char)('0' + 4u - (ci_beat > 3u ? 3u : ci_beat)), 0};
            te_disc(60, 40, 16, TE_RED);
            cv_text(120, 6, &FONT_XL, d, C_WHITE);
            cue_text_c(66, "REC: CANCEL", TE_G3, 0);
        } else {
            te_disc(30, 30, 24, blink ? TE_RED : TE_G2);
            te_disc(30, 30, 9, C_BLACK);
            if (text_w(&FONT_L, L1[m]) <= 176)
                cv_text(62, 14, &FONT_L, L1[m], C_WHITE);
            else
                cv_text_tall(62, 14, L1[m], C_WHITE);
            cue_text_c(66, L3[m], TE_G4, 0);
        }
        cv_blit(0, CUE_STAGE_Y);
    }
    {   /* the dials: how it records */
        static char v[4][10];
        static const char *const LAB_N[4] = {"", "", "start", "quant"};   /* (wave 8: the length is hold SEQ's STEPS only;
                                                         * 5 Dec 2026: KNOB 4 QUANT, how far a played note is pulled onto
                                                         * its step) */
        static const char *const LAB_L[4] = {"", "", "start", ""};   /* (the lane's take records pads: no QUANT) */
        static const char *const LAB_0[4] = {"", "", "", ""};
        const char *val[4] = {v[0], v[1], v[2], v[3]};
        int32_t ratio[4] = {0, 0, 0, 0};
        uint32_t len = (uint32_t)clamp(TSEL->p[P_SLEN], 1, 64);
        v[0][0] = 0;
        if (len % 16u == 0u) {
            fmt_int(v[1], (int32_t)(len / 16u));
            str_cpy(v[1] + str_len(v[1]), len == 16u ? "BAR" : "BARS", 6);   /* (wave 7: five letters: 1BAR 4BARS) */
        } else {
            fmt_int(v[1], (int32_t)len);
        }
        str_cpy(v[2], rec_count ? "count" : "note", sizeof v[2]);
        ratio[1] = (int32_t)(len - 1u) * 1000 / 63;
        ratio[2] = rec_count ? 1000 : 0;
        fmt_int(v[3], (int32_t)rec_quant);
        str_cpy(v[3] + str_len(v[3]), "%", 2);
        ratio[3] = (int32_t)rec_quant * 10;
        {
            const char *const *lab = count ? LAB_0 : rec_lane || rt == TRK_DRUM ? LAB_L : LAB_N;
            uint32_t k;
            for (k = 0; k < 4u; k++)
                if (!lab[k][0])
                    val[k] = "";                        /* (a dial not shown: no value either) */
            for (k = 0; k < 4u; k++) {                  /* (wave 7: the pages' dials, five letters, upper case) */
                te_upper(lu[k], lab[k], sizeof lu[k]);
                te_upper(vu[k], val[k], sizeof vu[k]);
                dval_fit(vu[k]);
                lab2[k] = lu[k];
                val[k] = vu[k];
            }
            op_dials(lab2, val, ratio, 0, 0, rec_lane ? TE_G4 : TE_COL[song.sel & 3u], rt * 7u + count * 3u + rec_quant * 11u,
                     &dials);
        }
    }
    op_trackbar(&bar);
}
