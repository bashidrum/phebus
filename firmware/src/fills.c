/* SPDX-License-Identifier: GPL-3.0-only */
/* FILLS (Ben, 4 Dec 2026: "It would be best if it just played a random fill from a small library of drum fills, bass line fills,
 * keys fills and lead fills that followed the key / chords"; pickers: an AUTO setting on by default, the Analog Rytm way (the
 * steps marked FILL / NOFL) when it is turned to STEPS; "Replace for the fill"; "Yours win if any are set"; "Last 1 or 2 beats of
 * the bar"). Included by seq.c, after SPICE.
 *
 *   FILL MODE   fill_mode (seq.c): AUTO (0, new and old projects) or STEPS (1, the steps' conditions only, as before). SEQ >
 *               PATTERN 2/2, KNOB 4; the project keeps it (project.c PROJ_FILLM)
 *   the window  while the fill is on (SEQ + PLAY held, latched with OCT+, or the bar SEQ + D#4 armed), AUTO: the last 1 or 2 beats
 *               of every bar (picked at random, 1 when the fill starts after beat 3 has begun) play a fill from the library in
 *               place of the pattern on each part; at the next bar's one the pattern is back
 *   the parts   the drums, and each synth voice by what its pattern is: chords (or KEYS PROG) KEYS, low single notes BASS, else
 *               LEAD (an empty pattern: voice 1 keys, 2 bass, 3 lead). A part with nothing in its pattern stays silent, and a
 *               part whose pattern has any FILL or NOFL step plays its own steps as in STEPS ("yours win")
 *   the notes   the drum fills name the kit's slots (every kit has the same 16 roles: kick, snare, toms, hats, clap, crash ..).
 *               The others are written as chord tones, scale steps from the chord's root, the next chord's tones and notes that
 *               lead into the next chord's root; they are made from the chord voice 1 plays at the window (its step there, else
 *               what it sounds, else the key's I) and the chord at the next bar's one (its step there, else the same), in the
 *               voice's own KEY (ROOT, SCALE; a borrowed chord: the parallel mode; CHR: the chord's own scale), in the part's
 *               register (around its pattern's notes), at its pattern's velocity. Keys play voice 1's own voicing (its step)
 *   random      a seeded generator picks each part's fill; never the same one twice in a row
 *   meanwhile   the pattern's steps in the window are skipped (no SPICE either: its variations ride on the steps); an ARP on the
 *               voice plays the fill's notes as it plays sequenced steps; FOLLOW keeps voice 1's chord as it was when the window
 *               began (the fill's notes are written over it already, so FOLLOW does not move them again); MUTE and solo as ever
 * The libraries are const (flash). Runs once a block, never per sample. */

#define FL_U64 (BEAT_U / 16u)                    /* a 64th note in clock units (exact) */
#define FL_NONE 0xFFFFFFFFu
#define FL_NN 6u                                 /* notes a part's fill holds at once */
enum { FR_KEYS, FR_BASS, FR_LEAD, FR_DRUM };

/* ---- the drum fills: hits on the kit's slots (drums.c LANE_NAME), at a time in 64ths from the window's start */
enum { FD_K = 0, FD_S = 2, FD_C = 3, FD_H = 4, FD_O = 5, FD_R = 7, FD_LT = 9, FD_HT = 10, FD_CR = 11 };
#define FD_NEV 10u
typedef struct { uint8_t t, lane, vel; } fdev_t;
typedef struct { uint8_t beats, crash; fdev_t e[FD_NEV]; } fdrum_t;   /* crash: a crash on the next one; vel 0 ends the list */
static const fdrum_t FL_DRUM[] = {
    {1, 0, {{0, FD_S, 70}, {4, FD_S, 82}, {8, FD_S, 96}, {12, FD_S, 115}}},                          /* snare 16ths, rising */
    {1, 1, {{0, FD_HT, 100}, {4, FD_HT, 94}, {8, FD_LT, 104}, {12, FD_LT, 116}}},                    /* down the toms */
    {1, 0, {{0, FD_S, 92}, {4, FD_S, 88}, {8, FD_HT, 102}, {12, FD_LT, 112}}},                       /* snare to toms */
    {1, 0, {{0, FD_S, 100}, {8, FD_S, 72}, {10, FD_S, 80}, {12, FD_S, 92}, {14, FD_S, 108}}},        /* a 32nd roll */
    {1, 0, {{0, FD_K, 110}, {4, FD_S, 100}, {8, FD_K, 110}, {12, FD_S, 120}}},                       /* kick push */
    {1, 0, {{0, FD_K, 100}, {0, FD_O, 100}, {8, FD_S, 108}, {12, FD_S, 118}}},                       /* open hat lift */
    {1, 0, {{0, FD_C, 88}, {4, FD_C, 94}, {8, FD_C, 102}, {10, FD_C, 108}, {12, FD_C, 114}, {14, FD_C, 120}}},   /* clap build */
    {1, 0, {{0, FD_S, 100}, {7, FD_S, 50}, {8, FD_S, 116}, {12, FD_LT, 112}, {12, FD_K, 100}}},     /* a flam */
    {2, 1, {{0, FD_S, 85}, {4, FD_S, 90}, {8, FD_S, 95}, {12, FD_S, 100}, {16, FD_HT, 104}, {20, FD_HT, 104},
            {24, FD_LT, 110}, {28, FD_LT, 118}}},                                                     /* round the kit */
    {2, 0, {{0, FD_K, 110}, {0, FD_S, 64}, {4, FD_S, 72}, {8, FD_S, 80}, {12, FD_S, 88}, {16, FD_K, 110}, {16, FD_S, 96},
            {20, FD_S, 104}, {24, FD_S, 112}, {28, FD_S, 122}}},                                      /* snare crescendo */
    {2, 0, {{0, FD_K, 110}, {4, FD_S, 96}, {12, FD_S, 102}, {16, FD_K, 108}, {20, FD_HT, 102}, {24, FD_LT, 108},
            {28, FD_S, 120}}},                                                                        /* syncopated toms */
    {2, 1, {{0, FD_S, 90}, {8, FD_S, 94}, {16, FD_S, 98}, {20, FD_S, 100}, {24, FD_S, 104}, {26, FD_S, 108}, {28, FD_S, 114},
            {30, FD_S, 122}}},                                                                        /* half-time roll */
    {2, 0, {{0, FD_K, 110}, {0, FD_O, 100}, {8, FD_O, 100}, {16, FD_K, 110}, {16, FD_O, 104}, {20, FD_S, 100},
            {24, FD_S, 110}, {28, FD_S, 120}}},                                                       /* disco lift */
    {2, 0, {{0, FD_K, 105}, {0, FD_S, 108}, {15, FD_S, 52}, {16, FD_S, 114}, {23, FD_HT, 52}, {24, FD_HT, 110},
            {27, FD_LT, 54}, {28, FD_LT, 118}}},                                                      /* flams down the toms */
    {2, 1, {{0, FD_K, 108}, {8, FD_K, 104}, {16, FD_K, 110}, {20, FD_K, 106}, {24, FD_K, 114}, {24, FD_C, 100},
            {28, FD_K, 120}, {28, FD_C, 116}}},                                                       /* kick build */
    {2, 0, {{0, FD_R, 96}, {6, FD_R, 90}, {12, FD_R, 96}, {16, FD_S, 106}, {20, FD_S, 100}, {24, FD_HT, 106},
            {28, FD_LT, 116}}},                                                                       /* rim call */
};
#define FL_NDRUM (sizeof FL_DRUM / sizeof FL_DRUM[0])

/* ---- the bass, keys and lead fills: notes at a time and length in 64ths, each one of
 *   CT  chord tone v of the chord now (0 root, 1 third, 2 fifth, 3 seventh or octave; keys: note v of the voicing), o octaves up
 *   SC  v steps of the scale from the chord's root (o octaves up)
 *   NX  tone v of the next chord, near this one's root
 *   AP  a note into the next chord's root: v steps of the scale below (-) or above (+) it, FA_CB a semitone below, FA_CA above
 *   CH  (keys) the voicing, v inversions up (- down)
 *   NC  (keys) the next chord's voicing, v inversions up
 * at pct % of the part's velocity. FK_ADD: the notes before it ring on (a roll, a strum); else they end as it starts */
enum { FK_END, FK_CT, FK_SC, FK_NX, FK_AP, FK_CH, FK_NC };
#define FK_ADD 0x80u
#define FA_CB 10
#define FA_CA 11
#define FM_NEV 10u
typedef struct { uint8_t t, len, k; int8_t v, o; uint8_t pct; } fmev_t;
typedef struct { uint8_t beats; fmev_t e[FM_NEV]; } fmel_t;
static const fmel_t FL_BASS[] = {
    {1, {{0, 4, FK_CT, 0, 0, 100}, {4, 4, FK_CT, 0, 1, 90}, {8, 4, FK_CT, 0, 0, 100}, {12, 4, FK_CT, 0, 1, 105}}},   /* octaves */
    {1, {{0, 4, FK_CT, 0, 0, 100}, {4, 4, FK_AP, -3, 0, 92}, {8, 4, FK_AP, -2, 0, 96}, {12, 4, FK_AP, -1, 0, 104}}},  /* walk up */
    {1, {{0, 6, FK_CT, 0, 0, 100}, {8, 4, FK_CT, 2, 0, 94}, {12, 4, FK_AP, FA_CB, 0, 106}}},      /* fifth, a semitone below */
    {1, {{0, 4, FK_CT, 0, 0, 100}, {4, 4, FK_CT, 2, 0, 92}, {8, 4, FK_CT, 0, 1, 100}, {12, 4, FK_CT, 2, 0, 96}}},     /* 1 5 8 5 */
    {1, {{0, 3, FK_CT, 0, 0, 104}, {6, 3, FK_CT, 0, 0, 90}, {12, 6, FK_NX, 0, 0, 110}}},           /* push into the next root */
    {2, {{0, 6, FK_CT, 0, 0, 100}, {8, 6, FK_CT, 1, 0, 94}, {16, 4, FK_CT, 2, 0, 96}, {20, 4, FK_CT, 3, 0, 98},
         {24, 4, FK_AP, 1, 0, 100}, {28, 4, FK_AP, FA_CB, 0, 108}}},                               /* up the chord, round the next */
    {2, {{0, 4, FK_CT, 0, 0, 100}, {4, 4, FK_CT, 0, 1, 88}, {8, 4, FK_CT, 0, 0, 100}, {12, 4, FK_CT, 0, 1, 90},
         {16, 4, FK_CT, 0, 0, 100}, {20, 4, FK_CT, 0, 1, 92}, {24, 4, FK_AP, -2, 0, 98}, {28, 4, FK_AP, -1, 0, 106}}},   /* pump, walk */
    {2, {{0, 4, FK_CT, 0, 1, 104}, {4, 4, FK_SC, -1, 1, 94}, {8, 4, FK_SC, -2, 1, 96}, {12, 4, FK_CT, 2, 0, 98},
         {16, 8, FK_CT, 0, 0, 100}, {24, 4, FK_AP, -2, 0, 96}, {28, 4, FK_AP, -1, 0, 104}}},       /* down from the octave */
    {2, {{0, 3, FK_CT, 0, 0, 104}, {6, 2, FK_CT, 0, 0, 88}, {10, 4, FK_CT, 2, 0, 96}, {16, 3, FK_CT, 0, 0, 104},
         {22, 2, FK_CT, 0, 1, 92}, {28, 6, FK_NX, 0, 0, 110}}},                                    /* syncopated, a push */
    {2, {{16, 4, FK_CT, 2, -1, 96}, {20, 4, FK_CT, 0, 0, 100}, {24, 4, FK_AP, -1, 0, 100}, {28, 4, FK_AP, FA_CB, 0, 108}}},   /* late pickup */
};
static const fmel_t FL_KEYS[] = {
    {1, {{0, 2, FK_CH, 0, 0, 86}, {4, 2, FK_CH, 0, 0, 90}, {8, 2, FK_CH, 0, 0, 96}, {12, 3, FK_CH, 0, 0, 110}}},     /* stabs */
    {1, {{0, 16, FK_CT, 0, 0, 90}, {2, 14, FK_CT | FK_ADD, 1, 0, 92}, {4, 12, FK_CT | FK_ADD, 2, 0, 94},
         {6, 10, FK_CT | FK_ADD, 3, 0, 96}, {8, 8, FK_CT | FK_ADD, 4, 0, 100}}},                   /* a roll up */
    {1, {{0, 3, FK_CH, 0, 0, 100}, {12, 6, FK_NC, 0, 0, 110}}},                                    /* the next chord early */
    {1, {{0, 10, FK_CT, 3, 0, 96}, {1, 9, FK_CT | FK_ADD, 2, 0, 94}, {2, 8, FK_CT | FK_ADD, 1, 0, 92},
         {3, 7, FK_CT | FK_ADD, 0, 0, 90}, {12, 3, FK_CH, 0, 0, 108}}},                            /* a strum down, a stab */
    {1, {{0, 3, FK_CH, 0, 0, 92}, {4, 3, FK_CH, 1, 0, 96}, {8, 3, FK_CH, 2, 0, 100}, {12, 4, FK_CH, 3, 0, 110}}},     /* climbing */
    {2, {{0, 3, FK_CH, 0, 0, 96}, {6, 2, FK_CH, 0, 0, 88}, {12, 3, FK_CH, 0, 0, 100}, {20, 3, FK_CH, 1, 0, 100},
         {28, 4, FK_CH, 2, 0, 112}}},                                                              /* syncopated stabs */
    {2, {{0, 4, FK_CT, 0, 0, 90}, {4, 4, FK_CT, 1, 0, 90}, {8, 4, FK_CT, 2, 0, 92}, {12, 4, FK_CT, 3, 0, 94},
         {16, 4, FK_CT, 4, 0, 96}, {20, 4, FK_CT, 5, 0, 98}, {24, 4, FK_CT, 6, 0, 100}, {28, 4, FK_CT, 7, 0, 106}}},     /* arpeggio up */
    {2, {{0, 14, FK_CH, 0, 0, 96}, {24, 8, FK_NC, 0, 0, 110}}},                                    /* held, then the push */
    {2, {{0, 5, FK_CH, 2, 0, 104}, {8, 5, FK_CH, 1, 0, 98}, {16, 5, FK_CH, 0, 0, 96}, {24, 5, FK_CH, -1, 0, 104}}},   /* stepping down */
    {2, {{0, 2, FK_CH, 0, 0, 96}, {4, 2, FK_CH, 0, 0, 88}, {8, 6, FK_CH, 0, 0, 100}, {16, 2, FK_CH, 1, 0, 96},
         {20, 2, FK_CH, 1, 0, 88}, {24, 2, FK_CH, 2, 0, 100}, {28, 3, FK_CH, 2, 0, 110}}},          /* French stabs */
};
static const fmel_t FL_LEAD[] = {
    {1, {{0, 4, FK_CT, 2, 0, 96}, {4, 4, FK_AP, -3, 0, 96}, {8, 4, FK_AP, -2, 0, 100}, {12, 4, FK_AP, -1, 0, 106}}},  /* pickup run */
    {1, {{0, 2, FK_SC, 1, 0, 96}, {2, 2, FK_CT, 0, 0, 92}, {4, 2, FK_SC, -1, 0, 92}, {6, 4, FK_CT, 0, 0, 98},
         {12, 4, FK_CT, 2, 0, 104}}},                                                              /* a turn */
    {1, {{0, 2, FK_SC, 0, 1, 104}, {2, 2, FK_SC, -1, 1, 96}, {4, 2, FK_SC, -2, 1, 96}, {6, 2, FK_SC, -3, 1, 98},
         {8, 4, FK_SC, -4, 1, 100}, {12, 4, FK_AP, 1, 0, 106}}},                                   /* a run down */
    {1, {{0, 2, FK_CT, 2, 0, 100}, {4, 2, FK_CT, 2, 0, 90}, {8, 2, FK_CT, 0, 1, 106}, {12, 4, FK_CT, 1, 0, 100}}},    /* octave hop */
    {1, {{0, 6, FK_CT, 1, 0, 100}, {8, 4, FK_CT, 2, 0, 96}, {12, 4, FK_AP, FA_CB, 0, 106}}},       /* a semitone into it */
    {2, {{0, 4, FK_CT, 0, 0, 96}, {4, 4, FK_CT, 1, 0, 96}, {8, 4, FK_CT, 2, 0, 98}, {12, 4, FK_CT, 0, 1, 100},
         {16, 4, FK_CT, 1, 1, 102}, {20, 4, FK_CT, 2, 1, 104}, {24, 4, FK_CT, 1, 1, 100}, {28, 4, FK_AP, 1, 1, 108}}},   /* climb */
    {2, {{0, 6, FK_CT, 2, 0, 100}, {6, 2, FK_SC, 3, 0, 88}, {8, 4, FK_CT, 2, 0, 96}, {12, 4, FK_CT, 1, 0, 96},
         {16, 4, FK_SC, 1, 0, 94}, {20, 8, FK_CT, 0, 0, 100}, {28, 4, FK_AP, -1, 0, 104}}},        /* a lick */
    {2, {{0, 12, FK_CT, 0, 0, 98}, {16, 4, FK_CT, 1, 0, 96}, {20, 2, FK_AP, -4, 0, 92}, {22, 2, FK_AP, -3, 0, 94},
         {24, 2, FK_AP, -2, 0, 98}, {26, 2, FK_AP, -1, 0, 102}, {28, 4, FK_AP, 1, 0, 108}}},        /* held, a fast pickup */
    {2, {{0, 3, FK_CT, 1, 1, 100}, {4, 3, FK_CT, 0, 1, 96}, {8, 3, FK_CT, 2, 0, 96}, {12, 3, FK_CT, 1, 0, 94},
         {16, 6, FK_CT, 0, 0, 98}, {24, 3, FK_CT, 2, -1, 94}, {28, 4, FK_CT, 0, 0, 104}}},         /* down the chord */
    {2, {{0, 2, FK_SC, 2, 0, 96}, {2, 2, FK_SC, 3, 0, 88}, {4, 2, FK_SC, 2, 0, 96}, {6, 2, FK_SC, 3, 0, 88},
         {8, 2, FK_SC, 2, 0, 98}, {10, 2, FK_SC, 3, 0, 90}, {12, 4, FK_SC, 2, 0, 100}, {16, 4, FK_CT, 2, 0, 98},
         {20, 4, FK_CT, 1, 0, 96}, {24, 4, FK_AP, -1, 0, 100}}},                                   /* a trill */
};
#define FL_NBASS (sizeof FL_BASS / sizeof FL_BASS[0])
#define FL_NKEYS (sizeof FL_KEYS / sizeof FL_KEYS[0])
#define FL_NLEAD (sizeof FL_LEAD / sizeof FL_LEAD[0])
_Static_assert(FL_NDRUM <= 255u && FL_NBASS <= 255u && FL_NKEYS <= 255u && FL_NLEAD <= 255u, "a fill's number in a byte");

/* ---- the state (RAM: a few dozen bytes) */
static struct {
    uint32_t seen;                               /* the bar last seen (clk_beat / 4) */
    uint8_t planned, on, w0, own, crash;         /* this bar's fill is picked; it plays; its start (64ths into the bar); the
                                                  * tracks it plays (bits); a crash due on the next one */
    int8_t done;                                 /* the last 64th of the bar played */
    uint8_t pick[NTRK], last[NTRK], role[NPART]; /* each track's fill, the one before (0xFF: none), each voice's part */
    uint8_t root, nroot;                         /* the chord now and next: roots (pitch classes) and their tones */
    uint16_t tones, ntones;
    uint8_t vn[NPART], v[NPART][4], nvn[NPART], nv[NPART][4];   /* the keys' voicings now and next */
    uint8_t rn[NPART], lo[NPART], hi[NPART], vel[NPART];        /* each voice's root note, register, velocity */
    uint16_t sm[NPART];                          /* each voice's scale (mask from its tonic) .. */
    uint8_t stp[NPART];                          /* .. and its tonic */
} fl = {.seen = FL_NONE, .last = {0xFF, 0xFF, 0xFF, 0xFF}};
static struct { uint8_t n, note[FL_NN]; uint32_t left[FL_NN]; } fln[NPART];   /* the notes each voice's fill sounds */
static uint32_t fl_seed = 0x2545F491u;           /* the fills' own generator (the tests set it) */
static uint32_t fl_rnd(void)
{
    fl_seed ^= fl_seed << 13;
    fl_seed ^= fl_seed >> 17;
    fl_seed ^= fl_seed << 5;
    return fl_seed;
}

/* the step of t playing at a beat's start (its DIV, its length; swing never moves a beat) */
static uint32_t fl_step_at(const track_t *t, uint32_t beat)
{
    uint32_t d = trk_div(t);
    return (d < NDIV_SHORT ? beat * DIV_DEN[d] : beat / DIV_BEATS[(d - NDIV_SHORT) % 3u]) % trk_len(t);
}
/* the step with notes that sounds at step i of synth track t: i, or back over its ties and rests (dir -1), or on to the next
 * one with notes (dir 1); 0: none */
static const step_t *fl_note_step(const track_t *t, uint32_t i, int dir)
{
    uint32_t len = trk_len(t), k;
    for (k = 0; k < len && k < NSTEP; k++) {
        const step_t *s = &t->step[(i + (dir < 0 ? len - k : k)) % len % NSTEP];
        if (s->time == ST_NOTE && s->n)
            return s;
    }
    return 0;
}
/* the track has a trig or a note in its pattern; any step marked FILL or NOFL */
static int fl_content(const track_t *t)
{
    uint32_t i, len = trk_len(t);
    for (i = 0; i < len && i < NSTEP; i++)
        if (is_drum(t) ? dt_mask(i) != 0u : t->step[i].time == ST_NOTE && t->step[i].n)
            return 1;
    return 0;
}
static int fl_marked(const track_t *t)
{
    uint32_t i, len = trk_len(t);
    if (is_drum(t)) {
        for (i = 0; i < DT_NX; i++) {
            const dtx_t *x = &dpat.x[i];
            if (x->step != DT_FREE && x->step < len && x->lane < DRUM_LANES && dpat.vel[x->step % NSTEP][x->lane] &&
                (x->cond == FC_FILL || x->cond == FC_NOFILL))
                return 1;
        }
        return 0;
    }
    for (i = 0; i < len && i < NSTEP; i++)
        if (step_fill(t, i) == FC_FILL || step_fill(t, i) == FC_NOFILL)
            return 1;
    return 0;
}
/* the library fill plays on track ti in this block (seq_tick: its steps are skipped) */
static int fl_owns(uint32_t ti) { return fl.on && ((fl.own >> ti) & 1u); }
/* step nabs of t fires now (the grid at abs): the fill has it, unless it is the next bar's first nudged early into the window */
static int fl_skips(const track_t *t, uint32_t nabs, uint32_t abs)
{
    uint32_t d = trk_div(t);
    if (!fl_owns(trk_index(t)))
        return 0;
    if (abs == nabs)
        return 1;
    return d < NDIV_SHORT ? nabs % (4u * DIV_DEN[d]) != 0u : (nabs * DIV_BEATS[(d - NDIV_SHORT) % 3u]) % 4u != 0u;
}

/* ---- the harmony */
static int32_t fl_dn(uint32_t m, uint32_t tp, int32_t n, int32_t deg)   /* deg degrees of m below n */
{
    int32_t guard = 120;
    while (deg > 0 && guard--)
        if (hm_in(m, tp, --n))
            deg--;
    return n;
}
static int32_t fl_sc(uint32_t m, uint32_t tp, int32_t n, int32_t v) { return v > 0 ? hm_up(m, tp, n, v) : v < 0 ? fl_dn(m, tp, n, -v) : n; }
/* chord tone i (0 the root; past the last: the next octave's, below 0: the octave below) over root note rn, the chord's tones
 * (pitch classes) over root pitch class r */
static int32_t fl_ct(int32_t rn, uint32_t r, uint32_t tones, int32_t i)
{
    uint32_t iv = hm_rot(tones, r) | 1u, cnt = hm_pop(iv);
    int32_t o = 0;
    while (i < 0)
        i += (int32_t)cnt, o--;
    o += i / (int32_t)cnt;
    return rn + 12 * o + (int32_t)hm_nth(iv, (uint32_t)i % cnt);
}
/* note i of a voicing (low to high, n of them), the octaves above for past the top */
static int32_t fl_vt(const uint8_t *v, uint32_t n, int32_t i)
{
    int32_t o = 0;
    if (!n)
        return 60;
    while (i < 0)
        i += (int32_t)n, o--;
    return v[(uint32_t)i % n] + 12 * (o + i / (int32_t)n);
}
static void fl_sort(uint8_t *v, uint32_t n)
{
    uint32_t i, j;
    for (i = 1; i < n; i++)
        for (j = i; j > 0 && v[j - 1u] > v[j]; j--) {
            uint8_t x = v[j];
            v[j] = v[j - 1u], v[j - 1u] = x;
        }
}
/* a voicing of the chord (tones over root r) from note lo up, its first four tones from the root */
static uint32_t fl_build(uint32_t r, uint32_t tones, int32_t lo, uint8_t *out)
{
    uint32_t iv = hm_rot(tones, r) | 1u, k = 0, i;
    for (i = 0; i < 12u && k < 4u; i++)
        if ((iv >> i) & 1u) {
            int32_t n = lo + (((int32_t)(r + i) - lo) % 12 + 12) % 12;
            out[k++] = (uint8_t)clamp(n, 0, 127);
        }
    fl_sort(out, k);
    return k;
}
/* the scale voice t's fills move in: its KEY (a chord out of it that its parallel mode holds: that mode); a scale of more than 8
 * notes (CHR, the diminished ones): the chord's own, minor or major (with a minor seventh: mixolydian) from its root */
static uint32_t fl_scale(const track_t *t, uint32_t *tp)
{
    uint32_t R = (uint32_t)t->p[P_ROOT] % 12u, M = scale_mask(t), iv;
    *tp = R;
    if (hm_pop(M) > 8u) {
        iv = hm_rot(fl.tones, fl.root);
        *tp = fl.root;
        return (iv & 8u) && !(iv & 16u) ? HM_MIN : iv & 0x400u ? 0x6B5u : HM_MAJ;
    }
    if ((fl.tones & ~hm_rot(M, (12u - R) % 12u) & 0xFFFu) && hm_pop(M) == 7u &&
        !(fl.tones & ~hm_rot(hm_par(M), (12u - R) % 12u) & 0xFFFu))
        return hm_par(M);
    return M;
}
/* the chord voice 1 plays at the window (beat b) and at the next bar's one: from its steps, else what it sounds, else the key's I.
 * Voice 1's own voicings kept for the keys */
static uint8_t fl_v1[4], fl_v1n, fl_nv1[4], fl_nv1n;
static void fl_harmony(uint32_t b)
{
    const track_t *t = &trk[0];
    const step_t *s = fl_content(t) ? fl_note_step(t, fl_step_at(t, b), -1) : 0, *ns;
    uint32_t r, p, i;
    fl_v1n = fl_nv1n = 0;
    if (s) {
        hc_chord(t, s->note, s->n < 4u ? s->n : 4u, &r, &p);
        for (i = 0; i < s->n && i < 4u; i++)
            fl_v1[i] = s->note[i];
        fl_v1n = (uint8_t)i;
        fl_sort(fl_v1, fl_v1n);
    } else {
        if (hc.dirty)
            hc_resolve();
        if (hc.valid) {
            r = hc.root, p = hc.tones;
        } else {
            r = (uint32_t)t->p[P_ROOT] % 12u;
            p = hc_triad(t, r);
        }
    }
    fl.root = (uint8_t)r, fl.tones = (uint16_t)p;
    fl.nroot = fl.root, fl.ntones = fl.tones;
    if (s) {                                       /* the next one: its step there (a TIE: the chord goes on; a REST: the next) */
        uint32_t ni = fl_step_at(t, (b & ~3u) + 4u);
        const step_t *at = &t->step[ni % NSTEP];
        ns = at->time == ST_REST ? fl_note_step(t, ni, 1) : fl_note_step(t, ni, -1);
        if (ns) {
            hc_chord(t, ns->note, ns->n < 4u ? ns->n : 4u, &r, &p);
            fl.nroot = (uint8_t)r, fl.ntones = (uint16_t)p;
            for (i = 0; i < ns->n && i < 4u; i++)
                fl_nv1[i] = ns->note[i];
            fl_nv1n = (uint8_t)i;
            fl_sort(fl_nv1, fl_nv1n);
        }
    }
}
/* voice ti's part, register and velocity from its pattern */
static void fl_voice(uint32_t ti)
{
    const track_t *t = &trk[ti];
    uint32_t i, j, len = trk_len(t), notes = 0, chords = 0, sum = 0, vs = 0, lo = 127, hi = 0, clo = 0, nc = 0, tp, m;
    for (i = 0; i < len && i < NSTEP; i++) {
        const step_t *s = &t->step[i];
        uint32_t sl = 127;
        if (s->time != ST_NOTE || !s->n)
            continue;
        notes++;
        chords += s->n >= 2u;
        vs += (s->flags & SF_ACCENT) ? 127u : s->vel ? s->vel : 96u;
        for (j = 0; j < s->n && j < 4u; j++) {
            sum += s->note[j];
            lo = s->note[j] < lo ? s->note[j] : lo;
            hi = s->note[j] > hi ? s->note[j] : hi;
            sl = s->note[j] < sl ? s->note[j] : sl;
        }
        if (s->n >= 2u)
            clo += sl, nc++;
    }
    if (!notes) {                                  /* (nothing written: the voice's place, from its transpose) */
        lo = hi = (uint32_t)clamp((ti == 1u ? 48 : ti == 2u ? 72 : 60) + t->p[P_TRANS], 24, 96);
        vs = 96u, notes = 1u, sum = lo;
    }
    {
        uint32_t avg, ns = 0;
        for (i = 0; i < len && i < NSTEP; i++)
            if (t->step[i].time == ST_NOTE)
                ns += t->step[i].n < 4u ? t->step[i].n : 4u;
        avg = ns ? sum / ns : sum;
        fl.role[ti] = (uint8_t)(kx[ti][KX_KEYS] || (chords && chords * 2u >= notes) ? FR_KEYS
                                : !fl_content(t) ? (ti == 0u ? FR_KEYS : ti == 1u ? FR_BASS : FR_LEAD)
                                : avg < 52u || (ti == 1u && avg < 60u) ? FR_BASS : FR_LEAD);
        fl.lo[ti] = (uint8_t)lo, fl.hi[ti] = (uint8_t)hi;
        fl.vel[ti] = (uint8_t)clamp((int32_t)(vs / notes), 40, 127);
        m = fl_scale(t, &tp);
        fl.sm[ti] = (uint16_t)m, fl.stp[ti] = (uint8_t)tp;
        if (fl.role[ti] == FR_BASS)
            fl.rn[ti] = (uint8_t)clamp(hm_near((int32_t)lo + 2, fl.root), 12, 115);
        else if (fl.role[ti] == FR_LEAD)
            fl.rn[ti] = (uint8_t)clamp(hm_near((int32_t)avg - 3, fl.root), 12, 115);
        else
            fl.rn[ti] = (uint8_t)clamp(hm_near((int32_t)(nc ? clo / nc : lo), fl.root), 12, 115);
    }
    if (fl.role[ti] == FR_KEYS) {                  /* the voicings: voice 1's own steps, else built over its lowest chord note */
        int32_t base = nc ? (int32_t)(clo / nc) : (int32_t)lo;
        if (ti == 0u && fl_v1n >= 2u) {
            memcpy(fl.v[ti], fl_v1, 4), fl.vn[ti] = fl_v1n;
        } else {
            fl.vn[ti] = (uint8_t)fl_build(fl.root, fl.tones, base, fl.v[ti]);
        }
        if (ti == 0u && fl_nv1n >= 2u)
            memcpy(fl.nv[ti], fl_nv1, 4), fl.nvn[ti] = fl_nv1n;
        else
            fl.nvn[ti] = (uint8_t)fl_build(fl.nroot, fl.ntones, fl.vn[ti] ? fl.v[ti][0] - 2 : base, fl.nv[ti]);
    }
}
/* a voicing (v, n) v inversions up (- down), o octaves: into out; the count */
static uint32_t fl_inv(const uint8_t *v, uint32_t n, int32_t inv, int32_t o, uint8_t *out)
{
    uint32_t i;
    int32_t w[4];
    for (i = 0; i < n && i < 4u; i++)
        w[i] = v[i] + 12 * o;
    n = i;
    for (; n && inv > 0; inv--) {                  /* the lowest an octave up */
        int32_t x = w[0] + 12;
        for (i = 1; i < n; i++)
            w[i - 1u] = w[i];
        w[n - 1u] = x;
    }
    for (; n && inv < 0; inv++) {                  /* the highest an octave down */
        int32_t x = w[n - 1u] - 12;
        for (i = n - 1u; i > 0; i--)
            w[i] = w[i - 1u];
        w[0] = x;
    }
    for (i = 0; i < n; i++)
        out[i] = (uint8_t)clamp(w[i], 0, 127);
    return n;
}
/* the notes of event e on voice ti (a chord for CH / NC) into out; the count. Then into the voice's register */
static uint32_t fl_notes(uint32_t ti, const fmev_t *e, uint8_t *out)
{
    uint32_t k = e->k & 0x7Fu, n = 1, i, m = fl.sm[ti], tp = fl.stp[ti];
    int32_t rn = (int32_t)fl.rn[ti] + 12 * e->o, nrn = hm_near((int32_t)fl.rn[ti], fl.nroot) + 12 * e->o, x = rn, lo, hi;
    switch (k) {
    case FK_CT:
        x = fl.role[ti] == FR_KEYS ? fl_vt(fl.v[ti], fl.vn[ti], e->v) + 12 * e->o : fl_ct(rn, fl.root, fl.tones, e->v);
        break;
    case FK_SC:
        x = fl_sc(m, tp, rn, e->v);
        break;
    case FK_NX:
        x = fl_ct(nrn, fl.nroot, fl.ntones, e->v);
        break;
    case FK_AP:
        x = e->v == FA_CB ? nrn - 1 : e->v == FA_CA ? nrn + 1 : fl_sc(m, tp, nrn, e->v);
        break;
    case FK_CH:
    case FK_NC:
        n = k == FK_CH ? fl_inv(fl.v[ti], fl.vn[ti], e->v, e->o, out) : fl_inv(fl.nv[ti], fl.nvn[ti], e->v, e->o, out);
        break;
    default:
        return 0;
    }
    if (k != FK_CH && k != FK_NC)
        out[0] = (uint8_t)clamp(x, 0, 127);
    /* the register: about the pattern's notes (an octave of room over its top, a bass's a fifth, for its octave jumps) */
    lo = (int32_t)fl.lo[ti] - 7;
    hi = ((int32_t)fl.hi[ti] > (int32_t)fl.lo[ti] + 12 ? (int32_t)fl.hi[ti] : (int32_t)fl.lo[ti] + 12) +
         (fl.role[ti] == FR_BASS ? 7 : 12);
    if (n) {
        int32_t a = out[0], b = out[0], sh = 0;
        for (i = 1; i < n; i++)
            a = out[i] < a ? out[i] : a, b = out[i] > b ? out[i] : b;
        while (a + sh < lo)
            sh += 12;
        while (b + sh > hi && a + sh - 12 >= lo)
            sh -= 12;
        for (i = 0; i < n; i++)
            out[i] = (uint8_t)clamp((int32_t)out[i] + sh, 0, 127);
    }
    return n;
}

/* ---- the notes as they sound */
static void fl_off(track_t *t, uint32_t ti, uint32_t i)
{
    trk_note_off(t, fln[ti].note[i]);
    seq_out_off(t, fln[ti].note[i]);
    fln[ti].n--;
    fln[ti].note[i] = fln[ti].note[fln[ti].n], fln[ti].left[i] = fln[ti].left[fln[ti].n];
}
static void fl_all_off(uint32_t ti)
{
    while (fln[ti].n)
        fl_off(&trk[ti], ti, fln[ti].n - 1u);
}
static void fl_gates(uint32_t adv)                 /* once a block: the notes whose length is over end */
{
    uint32_t ti, i;
    for (ti = 0; ti < NPART; ti++)
        for (i = 0; i < fln[ti].n;) {
            if (fln[ti].left[i] <= adv) {
                fl_off(&trk[ti], ti, i);
                continue;
            }
            fln[ti].left[i] -= adv;
            i++;
        }
}
static void fl_play(uint32_t ti, const fmev_t *e)
{
    track_t *t = &trk[ti];
    uint8_t nt[4];
    uint32_t n = fl_notes(ti, e, nt), i, j, vel = clamp((int32_t)(fl.vel[ti] * (uint32_t)e->pct / 100u), 1, 127);
    uint32_t len = (uint32_t)e->len * FL_U64;
    if (!n)
        return;
    if (t->p[P_AMODE]) {                           /* ARP on: the notes are the arp's, as a sequenced step's (30 Nov 2026) */
        step_t s;
        memset(&s, 0, sizeof s);
        for (i = 0; i < n; i++)
            s.note[i] = nt[i];
        s.n = (uint8_t)n, s.time = ST_NOTE, s.vel = (uint8_t)vel;
        fl_in_step = 1;
        seq_step(t, &s, len, 0);
        fl_in_step = 0;
        return;
    }
    if (!(e->k & FK_ADD))
        fl_all_off(ti);
    len = len / 8u * 7u;                           /* (a little short of its length: the next one is a new attack) */
    for (i = 0; i < n; i++) {
        for (j = 0; j < fln[ti].n && fln[ti].note[j] != nt[i]; j++)
            ;
        if (j < fln[ti].n)
            fl_off(t, ti, j);                      /* (the same note again: struck again) */
        if (fln[ti].n >= FL_NN)
            fl_off(t, ti, 0);
        trk_note_on_(t, nt[i], vel);               /* (not FOLLOW's: written over the chord already) */
        seq_out_on(t, nt[i], vel);
        fln[ti].note[fln[ti].n] = nt[i];
        fln[ti].left[fln[ti].n++] = len;
    }
}

/* ---- the window */
static uint32_t fl_pick(uint32_t ti, uint32_t beats)   /* a fill of that length, not the last one */
{
    uint32_t n = ti == TRK_DRUM ? FL_NDRUM : fl.role[ti] == FR_BASS ? FL_NBASS : fl.role[ti] == FR_KEYS ? FL_NKEYS : FL_NLEAD, i, c = 0, k;
    uint8_t ok[24];
    for (i = 0; i < n && c < sizeof ok; i++) {
        uint32_t b = ti == TRK_DRUM ? FL_DRUM[i].beats : fl.role[ti] == FR_BASS ? FL_BASS[i].beats
                     : fl.role[ti] == FR_KEYS ? FL_KEYS[i].beats : FL_LEAD[i].beats;
        if (b == beats && i != fl.last[ti])
            ok[c++] = (uint8_t)i;
    }
    k = c ? ok[fl_rnd() % c] : 0u;
    fl.last[ti] = (uint8_t)k;
    return k;
}
static const fmel_t *fl_mel(uint32_t ti)
{
    return fl.role[ti] == FR_BASS ? &FL_BASS[fl.pick[ti] % FL_NBASS] : fl.role[ti] == FR_KEYS ? &FL_KEYS[fl.pick[ti] % FL_NKEYS]
                                                                       : &FL_LEAD[fl.pick[ti] % FL_NLEAD];
}
/* this bar's fill (p64: where in the bar it starts): its length, the parts it plays, each one's fill, the harmony */
static void fl_plan(uint32_t p64)
{
    uint32_t ti, beats = p64 <= 32u ? 1u + (fl_rnd() & 1u) : 1u;   /* (started after beat 3 began: the last beat) */
    fl.planned = 1;
    fl.w0 = (uint8_t)(64u - 16u * beats);
    fl.own = 0;
    for (ti = 0; ti < NTRK; ti++)
        if (fl_content(&trk[ti]) && !fl_marked(&trk[ti]))   /* ("yours win if any are set"; an empty part stays silent) */
            fl.own |= (uint8_t)(1u << ti);
    if (!fl.own)
        return;
    fl_harmony((clk_beat & ~3u) + fl.w0 / 16u);
    for (ti = 0; ti < NPART; ti++)
        fl_voice(ti);
    for (ti = 0; ti < NTRK; ti++)
        if ((fl.own >> ti) & 1u)
            fl.pick[ti] = (uint8_t)fl_pick(ti, beats);
}
static void fl_begin(uint32_t p64)                 /* the window opens: what the patterns sound ends */
{
    uint32_t ti, l;
    fl.on = 1;
    fl.done = (int8_t)((p64 > fl.w0 ? p64 : fl.w0) - 1u);
    hc_frozen = 1;                                 /* (FOLLOW: voice 1's chord as it was) */
    for (ti = 0; ti < NTRK; ti++) {
        track_t *t = &trk[ti];
        if (!((fl.own >> ti) & 1u))
            continue;
        t->seq_skip = 1;                           /* (no ratchet of the step before) */
        if (is_drum(t)) {
            for (l = 0; l < DRUM_LANES; l++)
                drt[l].on = 0;                     /* (no retrig runs on, no nudged hit waits) */
            dq_n = 0;
            seq_out_track_off(t);
            fl.crash = FL_DRUM[fl.pick[ti] % FL_NDRUM].crash;
        } else {
            seq_release(t);
            sp_on[ti] = 0, sp_gate[ti] = 128;
        }
    }
}
static void fl_end(int bar_end)                    /* it closes (the bar is over, or the fill was let go) */
{
    uint32_t ti;
    for (ti = 0; ti < NPART; ti++) {
        fl_all_off(ti);
        if (((fl.own >> ti) & 1u) && trk[ti].seq_arp)
            seq_release(&trk[ti]);
    }
    if (!bar_end)
        fl.crash = 0;
    fl.on = 0;
    hc_frozen = 0;
    hc.dirty = 1;
}
static void fl_stop(void)                          /* STOP, PLAY, a jump: nothing of a fill is left */
{
    if (fl.on)
        fl_end(0);
    fl.crash = 0;
    fl.planned = 0;
    fl.seen = FL_NONE;
}
/* once a block, before the steps (events_block): the window opens and closes with the bar and the fill, its notes play */
static void fl_block(uint32_t adv)
{
    uint32_t bar, p64, ti, i;
    fl_gates(adv);
    if (!song.playing) {
        if (fl.on || fl.planned)
            fl_stop();
        return;
    }
    bar = clk_beat >> 2;
    p64 = (clk_beat & 3u) * 16u + clk_pos / FL_U64;
    if (bar != fl.seen) {                          /* a new bar: the last one's fill is over; its crash on the one */
        if (fl.on)
            fl_end(1);
        if (fl.crash && !fill_mode && !drum_silenced(FD_CR) && !dpat.vel[fl_step_at(TDRUM, clk_beat & ~3u) % NSTEP][FD_CR])
            dhit(TDRUM, 0xFFFFu, FD_CR, 112);
        fl.crash = 0;
        fl.planned = 0;
        fl.seen = bar;
    }
    if (fill_mode || !fill_now || p64 < 32u) {
        if (fl.on)
            fl_end(0);
        return;
    }
    if (!fl.planned)
        fl_plan(p64);
    if (!fl.own || p64 < fl.w0)
        return;
    if (!fl.on)
        fl_begin(p64);
    for (ti = 0; ti < NTRK; ti++) {
        if (!((fl.own >> ti) & 1u))
            continue;
        if (ti == TRK_DRUM) {
            const fdrum_t *d = &FL_DRUM[fl.pick[ti] % FL_NDRUM];
            for (i = 0; i < FD_NEV && d->e[i].vel; i++) {
                int32_t at = (int32_t)fl.w0 + d->e[i].t;
                if (at > fl.done && at <= (int32_t)p64)
                    dhit(TDRUM, 0xFFFFu, d->e[i].lane, d->e[i].vel);
            }
        } else {
            const fmel_t *f = fl_mel(ti);
            for (i = 0; i < FM_NEV && f->e[i].k; i++) {
                int32_t at = (int32_t)fl.w0 + f->e[i].t;
                if (at > fl.done && at <= (int32_t)p64)
                    fl_play(ti, &f->e[i]);
            }
        }
    }
    fl.done = (int8_t)p64;
}
