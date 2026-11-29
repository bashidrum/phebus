/* SPDX-License-Identifier: GPL-3.0-only */
/* THE PAIRS (PHEBUS wave 10). Ben, 23 Nov 2026, 09:08: "I feel the master knob is underused ... Would make sense if it was bound
 * to the other controls as a button press and twist master and it changes a broad / master like parameter that's related to
 * the button you're pressing"; picker "Yes, those pairs". Included by ui_layers.c.
 * (28 Nov 2026, Ben: "the master pot makes the level jump, maybe move all the current hold + master pot assigns to the presets
 * knob instead?") The pairs are on PRESETS now, an encoder: a turn moves the value from where it is, never a jump. MASTER, a
 * pot with end stops, is only ever the volume, a button held or not, and follows the pot.
 *
 *   a button held (or kept open: its layer) + PRESETS turned: its pair on the selected voice
 *       FX   FX MIX  the whole mix's effect return, 0..100 % (voice.c fx_wet)
 *       SEQ  SWING   the selected voice's swing (P_SSWING, its PATTERN page's)
 *       ARP  TRANSP  the selected synth voice's TRANS (ARP > KEY 2), -24..+24
 *       EDIT LEVEL   the selected voice's level (P_LEVEL; the drums G_DRLVL)
 *       ENV  LENGTH  the selected synth voice's amp envelope, every stage together (voice.c mac_env: a scale, nothing
 *                    stored changes); on the drums the selected sound's decay
 *       LFO  DEPTH   the selected synth voice's modulation depth (voice.c mac_dep: a scale of the matrix's modulator amounts,
 *                    nothing stored changes); on the drums the selected sound's LFO DEPTH
 *       GLO  TEMPO   the tempo (G_BPM, as GLO > GLOBAL's KNOB 1)
 * While one turns, the message bar says what and where ("FX MIX 64 %"); the held layer's header shows the pair (its chip). */
#define MP_NOISE 4                                      /* pot steps under this: the ADC's noise, not a turn */
static int16_t mp_pot = -1;                             /* the pot as last taken, -1 before the first reading */
static uint16_t mp_vol;                                 /* the volume's place, 0..65535 (the pot's 0..1023 as Q16 / 64) */
static uint8_t mp_used;                                 /* a pair turned: the held button is no tap (layers_input) */
/* the volume follows the pot by "value scaling" (the takeover the DAWs call scaling): the pot moved from a to b moves the
 * volume at p (0..1) the same share of the way to the end it is turning toward,
 *     turning up    p += (1 - p) (b - a) / (1023 - a)       turning down    p -= p (a - b) / a
 * so after a turn that only woke the screensaver (the level kept) it never jumps, and both meet at the end stops */
static uint32_t mp_scale(uint32_t p, int32_t a, int32_t b)
{
    if (b > a)
        return a >= 1023 ? p : p + (65535u - p) * (uint32_t)(b - a) / (uint32_t)(1023 - a);
    return a <= 0 ? p : p - p * (uint32_t)(a - b) / (uint32_t)a;
}

/* the pair of layer l on the selected voice: its value's place (lo..hi) and where it is; 0: none there */
typedef struct {
    const char *chip, *word;                            /* the header chip's word (six letters), the readout's */
    int16_t *vp;                                        /* a stored value, or 0: a drum sound's (did) */
    int32_t lo, hi, v;
    uint32_t did;                                       /* the drum sound's parameter id */
    uint16_t col;
} mpair_t;
static int16_t mp_tmp;                                  /* (the macros and the drum sound's value, as an int16 to scale) */
static int master_pair(uint32_t l, mpair_t *m)
{
    track_t *t = TSEL;
    int drum = is_drum(t);
    uint32_t v = song.sel & 3u;
    memset(m, 0, sizeof *m);
    m->col = TE_COL[v];
    switch (l) {
    case LY_FX:
        m->chip = "FX MIX", m->word = "FX MIX ", m->col = C_WHITE;
        mp_tmp = (int16_t)fx_wet, m->vp = &mp_tmp, m->lo = 0, m->hi = 100;
        break;
    case LY_SEQ:
        m->chip = "SWING", m->word = "SWING ", m->vp = &t->p[P_SSWING], m->lo = 0, m->hi = 100;
        break;
    case LY_ARP:
        if (drum)
            return 0;
        m->chip = "TRANSP", m->word = "TRANSPOSE ", m->vp = &t->p[P_TRANS], m->lo = -24, m->hi = 24;
        break;
    case LY_EDIT:
        m->chip = "LEVEL", m->word = "LEVEL ", m->vp = drum ? &song.g[G_DRLVL] : &t->p[P_LEVEL], m->lo = 0, m->hi = 127;
        break;
    case LY_ENV:
    case LY_LFO:
        m->chip = l == LY_ENV ? "LENGTH" : "DEPTH";
        m->word = l == LY_ENV ? "ENV LENGTH " : "MOD DEPTH ";
        if (drum) {                                     /* the selected sound's decay / LFO depth */
            const param_desc_t *d;
            m->did = l == LY_ENV ? home_ddec_id() : DSP_LDEP;
            if (!(d = dsp_desc(drum_model(), lane_snd(drum_lane & 15u), m->did)))
                return 0;
            m->word = l == LY_ENV ? "DECAY " : "LFO DEPTH ";
            mp_tmp = (int16_t)snd_val(drum_lane & 15u, m->did), m->vp = &mp_tmp, m->lo = d->min, m->hi = d->max;
        } else {
            mp_tmp = l == LY_ENV ? mac_env[v % NPART] : mac_dep[v % NPART];
            m->vp = &mp_tmp, m->lo = -64, m->hi = 63;
        }
        break;
    case LY_GLO:
        m->chip = "TEMPO", m->word = "TEMPO ", m->col = C_WHITE, m->vp = &song.g[G_BPM], m->lo = 40, m->hi = 240;
        break;
    default:
        return 0;
    }
    m->v = clamp(*m->vp, m->lo, m->hi);
    return 1;
}
/* the value of pair l as shown ("64 %", "+2", "x1.5" ...) */
static void master_val_str(uint32_t l, const mpair_t *m, char *b)
{
    int32_t v = m->v;
    if (l == LY_FX) {
        fmt_int(b, v);
        str_cpy(b + str_len(b), " %", 3);
    } else if (l == LY_ARP) {
        if (v > 0)
            b[0] = '+', fmt_int(b + 1, v);
        else
            fmt_int(b, v);
    } else if ((l == LY_ENV || l == LY_LFO) && !m->did) {   /* the scale, in % of the stored */
        fmt_int(b, l == LY_ENV ? (int32_t)((mac_env_q12(-v) * 100u + 2048u) >> 12) : (64 + v) * 100 / 64);
        str_cpy(b + str_len(b), " %", 3);
    } else {
        fmt_int(b, v);
    }
}
static void master_write(uint32_t l, const mpair_t *m, int32_t v)
{
    uint32_t sv = song.sel % NPART;
    if (m->did) {
        if (l == LY_ENV)                                /* (a CLASSIC sound: tone and noise together, as HOME's DECAY) */
            home_ddec_move(v - snd_val(drum_lane & 15u, m->did));
        else
            drum_param_set(m->did, v);
        return;
    }
    if (l == LY_FX)
        fx_wet = (uint8_t)v;
    else if ((l == LY_ENV || l == LY_LFO) && !is_drum(TSEL))
        (l == LY_ENV ? mac_env : mac_dep)[sv] = (int8_t)v;
    else
        *m->vp = (int16_t)v;
}
/* PRESETS turned s detents with layer l held (layers_input): its pair, from where it is */
static void pair_turn(uint32_t l, int32_t s)
{
    mpair_t m;
    int32_t v;
    char b[24], vs[10];
    if (l == LY_SAVE || l == LY_SEL)                    /* (no pair, and nothing to say: SAVE is the confirm) */
        return;
    mp_used = 1;                                        /* (a turn: the held button is no tap, its layer shows) */
    if (!master_pair(l, &m)) {
        ui_message("NOTHING ON PRESETS HERE");
        return;
    }
    v = clamp(m.v + accel(EN_PRESET, s, m.hi - m.lo), m.lo, m.hi);
    if (v != m.v)
        master_write(l, &m, v);
    m.v = v;
    master_val_str(l, &m, vs);
    str_cpy(b, m.word, sizeof b);
    ui_say(b, vs);
    master_t = 40;
    ui.force = 1;
}
/* the pot read (main.c every pass, filtered; the simulator's web_master; the host tests), 0..1023: the volume (the pot squared) */
static void master_in(int32_t pot)
{
    int32_t a = mp_pot;
    uint32_t k10;
    pot = clamp(pot, 0, 1023);
    if (a < 0) {                                        /* the first reading: the volume is where the pot is */
        mp_pot = (int16_t)pot;
        mp_vol = (uint16_t)(pot * 64);
        song.master_q12 = (uint32_t)(pot * pot) >> 8;
        return;
    }
    if (pot - a < MP_NOISE && a - pot < MP_NOISE)
        return;
    mp_pot = (int16_t)pot;
    ui.idle_t0 = fm1_ms;                                /* (Ben, 26 Nov 2026: a turn is a touch: the screensaver waits) */
    if (vis_on & VIS_AUTO) {                            /* (the automatic screensaver: the turn only wakes it, the level stays) */
        vis_on = 0;
        ui.force = 1;
        return;
    }
    mp_vol = (uint16_t)mp_scale(mp_vol, a, pot);
    k10 = (uint32_t)mp_vol >> 6;
    song.master_q12 = (k10 * k10) >> 8;
}
