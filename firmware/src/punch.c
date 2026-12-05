/* SPDX-License-Identifier: GPL-3.0-only */
/* PERFORM (PHEBUS wave 6, rebuilt in wave 13). Built on KARMA's PUNCH-IN FX (pocket-operator style: hold FX, press a key and
 * the whole mix goes through that effect while the key is held; release it and the mix comes back), now the MPC's way (Ben,
 * 21 Nov 2026: "Then I want the MPC's feel for pad like fx play and stuttering"). The keys are pads (PF_*): momentary while
 * held, latched with OCT+, several at once (one time effect, every colour effect, the throws and the mutes together), four
 * knobs on the last pad pressed. Played pads record into the STUTTER lane while the sequencer records (Ben: "Keep, and record
 * played FX into it"): stl.ev below, saved with each pattern (project.c, format 8's 124 bytes).
 * (wave 13, Ben 23 Nov 2026, 14:13: "If you could play all those mutes and fx in one place that would be a power house for
 * keeping beats varied in daft punk style drops") THE PERFORM SET: effects on the white keys, four rows of four,
 *     1/1   1/2   1/4    1/8          the stutters ("Most of the fx I'll use are broad stutters")
 *     1/16  HALF  ECHO   VERB         half time ("I like 1/2 time"), the throws
 *     ISO LO ISO MID ISO HI MOTION    isolate ("I want to hear this band": 220 Hz and 1.1 kHz), a tempo-synced band-pass sweep
 *     CRUSH PHASER JET   VOWEL        a subtle crusher ("thin and papery / gritty"), phaser, jet, a formant filter
 * and the mutes and four extras on the black keys, F#3 .. F#5:
 *     V1 V2 V3 | KICKS TOPS SH+CL HT+SN | REV STOP SW DN SW UP
 * The engine: a mono ring of the mix (PUNCH_N samples, 0.74 s, 16 bits linear) feeds the TIME effects (one at a time, the
 * last pressed: the loops, reverse, half speed, tape stop, the jet); the COLOUR effects (crush, the isolator, motion, vowel,
 * phaser, the two sweeps) run after them in stereo, each with its own state; the THROWS raise every voice's send to the
 * shared delay and reverb (fx.c) and ring out after; the MUTES fade voices (perf_kill) and drum slots (perf_dmute) out as a
 * mute does, their notes still playing unheard. Every change crossfades. Runs in the audio ISR (mix_block, fx.c). */
#define PUNCH_N 32768u                    /* power of two */
/* the transport clock (core.h clk_pos) places the loops on the grid */
static uint32_t clk_samples(void) { return clk_pos / (uint32_t)song.g[G_BPM]; }   /* samples into the beat */
/* the TIME effects on the ring (codes 0..3: the STUTTER lane's lengths, stl_code) */
enum { PX_LOOP4, PX_LOOP8, PX_LOOP16, PX_LOOP32, PX_LOOP8T, PX_LOOP16T, PX_LOOP4T, PX_LOOP8D, PX_LOOP16D, PX_REV, PX_HALF,
       PX_STOP, PX_FLANGE };
/* the pads: the 16 white keys (rows of four), the 11 black keys in key order, then the lane's own repeats (its black keys'
 * 1/32, triplets and dotted lengths: one pad, its length a knob) */
enum { PF_S1, PF_S2, PF_S4, PF_S8,
       PF_S16, PF_HALF, PF_ECHO, PF_VERB,
       PF_ISOL, PF_ISOM, PF_ISOH, PF_MOTION,
       PF_CRUSH, PF_PHASER, PF_JET, PF_VOWEL,
       PF_MV1, PF_MV2, PF_MV3,                            /* F#3 G#3 A#3: mute voice 1, 2, 3 */
       PF_MKICK, PF_MTOPS, PF_MSHCL, PF_MHTSN,           /* C#4 D#4 F#4 G#4: the drum mutes */
       PF_REV, PF_STOP, PF_SWDN, PF_SWUP,                /* A#4 C#5 D#5 F#5 */
       PF_LSTUT, PF_NPAD };
#define PF_NKEY 27u                       /* the pads on keys (PF_LSTUT is the lane's) */
#define PUNCH_NFX PF_NPAD
#define PFB(p) (1u << (p))
#define PF_SEQ (PFB(PF_S1) | PFB(PF_S2))                       /* the sequencer replays (punch.c rep_*) */
#define PF_TIME (PF_SEQ | PFB(PF_S4) | PFB(PF_S8) | PFB(PF_S16) | PFB(PF_HALF) | PFB(PF_REV) | PFB(PF_STOP) | PFB(PF_JET) | \
                 PFB(PF_LSTUT))                                  /* one at a time: the last pressed */
#define PF_ISO (PFB(PF_ISOL) | PFB(PF_ISOM) | PFB(PF_ISOH))
#define PF_MUTES (PFB(PF_MV1) | PFB(PF_MV2) | PFB(PF_MV3) | PFB(PF_MKICK) | PFB(PF_MTOPS) | PFB(PF_MSHCL) | PFB(PF_MHTSN))
static const int8_t PF_RING[PF_NPAD] = {-1, -1, PX_LOOP4, PX_LOOP8, PX_LOOP16, PX_HALF, -1, -1, -1, -1, -1, -1,
                                        -1, -1, PX_FLANGE, -1, -1, -1, -1, -1, -1, -1, -1, PX_REV, PX_STOP, -1, -1, -1};
/* (wave 13, Ben: "The black keys on the stutter sequencer should just do stutters / beat repeat fx") the lane's repeats past
 * 1/16: its length code (KNOB 1 of PF_LSTUT, recorded with its span) -> the loop, the label; in the lane's key order */
#define LST_N 6u
static const uint8_t LST_PX[LST_N] = {PX_LOOP4T, PX_LOOP8T, PX_LOOP16T, PX_LOOP8D, PX_LOOP16D, PX_LOOP32};
static const char *const LST_NAME[LST_N] = {"1/4T", "1/8T", "1/16T", "1/8D", "1/16D", "1/32"};
/* the drum mutes (Ben's words, 14:13) by the 16 slots (drums.c: KICK KICK2 SNARE CLAP HAT OPHAT PEDAL RIM SNARE2 LOTOM HITOM
 * CRASH RIDE SHAKER CONGA COWBELL). Snare is SNARE and SNARE 2 (RIM is not); hats HAT, OPEN HAT, PEDAL. Held together: what
 * each mutes adds up, so what is heard is what all of them allow */
#define DS_(l) (1u << (l))
#define DM_KICKS (DS_(0) | DS_(1) | DS_(9))                                           /* "Mute kicks and low tom" */
#define DM_TOPS (0xFFFFu & ~(DS_(2) | DS_(8) | DS_(3) | DS_(4) | DS_(5) | DS_(6) | DS_(13)))   /* "all drums but tops - snare,
                                                                                     * clap and hats, shaker" */
#define DM_SHCL (0xFFFFu & ~(DS_(13) | DS_(3)))                                       /* "all drums but shaker and clap" */
#define DM_HTSN (0xFFFFu & ~(DS_(4) | DS_(5) | DS_(6) | DS_(2) | DS_(8)))             /* "all drums but hats and snare" */
static const uint16_t PF_DMASK[4] = {DM_KICKS, DM_TOPS, DM_SHCL, DM_HTSN};
enum { PP_CRUSH, PP_ISO, PP_MOTION, PP_VOWEL, PP_PHASER, PP_SWDN, PP_SWUP, PP_N };   /* the COLOUR effects, in the order they run */
static const uint8_t PP_PAD[PP_N] = {PF_CRUSH, PF_ISOL, PF_MOTION, PF_VOWEL, PF_PHASER, PF_SWDN, PF_SWUP};
/* the knobs (KNOB 1..4 on the last pad pressed; perf.par): a value lo..hi, shown by its kind */
enum { KK_NONE, KK_PCT, KK_SEMI, KK_LIST, KK_CUT, KK_INT, KK_X, KK_GLO, KK_VOW };
typedef struct {
    const char *lab;
    const char *const *names;             /* KK_LIST: the names, lo..hi */
    uint8_t kind, gid;                    /* KK_GLO: the global it turns (shared with GLO's page: G_*) */
    int8_t lo, hi, def;
} pk_t;
static const char *const PL_LEN[4] = {"1/16", "1/8", "1/4", "1/2"};       /* 16ths: 1 2 4 8 */
static const char *const PL_TIME[4] = {"1/8", "1/4", "1/2", "1/1"};       /* 16ths: 2 4 8 16 */
static const char *const PL_FRATE[4] = {"1/2", "1/1", "2/1", "4/1"};      /* a sweep: 8 16 32 64 16ths */
static const char *const PL_MRATE[4] = {"1/4", "1/2", "1/1", "2/1"};      /* 16ths: 4 8 16 32 */
static const char *const PL_SWLEN[5] = {"1/4", "1/2", "1/1", "2/1", "4/1"};   /* a beat, two, a bar, two bars, four */
static const char *const PL_PRATE[5] = {"1/4", "1/2", "1/1", "2/1", "4/1"};
static const char *const PL_VRATE[5] = {"OFF", "1/4", "1/2", "1/1", "2/1"};
static const char *const PL_SLOPE[2] = {"12DB", "24DB"};
/* the isolator's crossovers (Ben: "Daft punk values of 220hz bass 1.1khz mids, high 1.1khz +": the starts) */
static const char *const PL_X1[12] = {"80 HZ", "100 HZ", "120 HZ", "150 HZ", "180 HZ", "200 HZ", "220 HZ", "250 HZ", "300 HZ",
                                      "350 HZ", "400 HZ", "500 HZ"};   /* (5 Dec 2026: in Hz, said so) */
static const char *const PL_X2[12] = {"600 HZ", "700 HZ", "800 HZ", "900 HZ", "1K", "1.1K", "1.2K", "1.5K", "2K", "2.5K", "3K", "4K"};
static const uint16_t PL_X1HZ[12] = {80, 100, 120, 150, 180, 200, 220, 250, 300, 350, 400, 500};
static const uint16_t PL_X2HZ[12] = {600, 700, 800, 900, 1000, 1100, 1200, 1500, 2000, 2500, 3000, 4000};
static const uint8_t PL_LEN16[4] = {1, 2, 4, 8}, PL_TIME16[4] = {2, 4, 8, 16}, PL_FRATE16[4] = {8, 16, 32, 64},
                     PL_MRATE16[4] = {4, 8, 16, 32}, PL_SW16[5] = {4, 8, 16, 32, 64}, PL_VRATE16[5] = {0, 4, 8, 16, 32};
#define K_NONE {"", 0, KK_NONE, 0, 0, 0, 0}
#define K_AMT {"AMOUNT", 0, KK_PCT, 0, 0, 100, 100}
#define K_STUT {"PITCH", 0, KK_SEMI, 0, -12, 12, 0}, {"DECAY", 0, KK_PCT, 0, 0, 100, 0}, {"GATE", 0, KK_PCT, 0, 10, 100, 100}, K_AMT
#define K_ISO {"LOW X", PL_X1, KK_LIST, 0, 0, 11, 6}, {"HIGH X", PL_X2, KK_LIST, 0, 0, 11, 5}, K_NONE, K_AMT
#define K_MUTE {K_NONE, K_NONE, K_NONE, K_NONE}
static const struct {
    const char *pad, *name;               /* the pad's label (seven letters at most; the mutes' five), the caption */
    pk_t k[4];
} PFD[PF_NPAD] = {
    {"1/1", "1/1 REPLAY", {K_NONE, K_NONE, K_NONE, K_NONE}},
    {"1/2", "1/2 REPLAY", {K_NONE, K_NONE, K_NONE, K_NONE}},
    {"1/4", "1/4 REPEAT", {K_STUT}},
    {"1/8", "1/8 REPEAT", {K_STUT}},
    {"1/16", "1/16 REPEAT", {K_STUT}},
    {"HALF", "HALF TIME", {{"LENGTH", PL_LEN, KK_LIST, 0, 0, 3, 2}, K_NONE, K_NONE, K_AMT}},
    /* (wave 8) the throws' knobs are their own: the delay's TIME and the reverb's SIZE and DAMP are the FX button's pages */
    {"ECHO", "ECHO THROW", {K_NONE, {"FDBK", 0, KK_PCT, 0, 0, 95, 70}, K_NONE, K_AMT}},
    {"VERB", "REVERB THROW", {K_NONE, K_NONE, K_NONE, K_AMT}},
    {"ISO LO", "ISOLATE LOW", {K_ISO}},
    {"ISO MID", "ISOLATE MID", {K_ISO}},
    {"ISO HI", "ISOLATE HIGH", {K_ISO}},
    {"MOTION", "MOTION FILTER", {{"RATE", PL_MRATE, KK_LIST, 0, 0, 3, 2}, {"DEPTH", 0, KK_PCT, 0, 0, 100, 70},
                                 {"RESO", 0, KK_PCT, 0, 0, 100, 50}, K_AMT}},
    {"CRUSH", "BIT CRUSH", {{"BITS", 0, KK_INT, 0, 2, 12, 9}, {"RATE", 0, KK_X, 0, 1, 16, 2}, {"THIN", 0, KK_PCT, 0, 0, 100, 20},
                            K_AMT}},
    {"PHASER", "PHASER", {{"RATE", PL_PRATE, KK_LIST, 0, 0, 4, 2}, {"DEPTH", 0, KK_PCT, 0, 0, 100, 70},
                          {"FDBK", 0, KK_PCT, 0, 0, 90, 50}, K_AMT}},
    {"JET", "JET FLANGER", {{"RATE", PL_FRATE, KK_LIST, 0, 0, 3, 2}, {"FDBK", 0, KK_PCT, 0, 0, 90, 80}, K_NONE, K_AMT}},
    {"VOWEL", "VOWEL FILTER", {{"VOWEL", 0, KK_VOW, 0, 0, 40, 20}, {"RATE", PL_VRATE, KK_LIST, 0, 0, 4, 0},
                               {"RESO", 0, KK_PCT, 0, 0, 100, 60}, K_AMT}},
    {"V1", "MUTE VOICE 1", K_MUTE},
    {"V2", "MUTE VOICE 2", K_MUTE},
    {"V3", "MUTE VOICE 3", K_MUTE},
    {"KICKS", "MUTE KICKS + LO TOM", K_MUTE},
    {"TOPS", "MUTE ALL BUT TOPS", K_MUTE},
    {"SH+CL", "ALL BUT SHAKER+CLAP", K_MUTE},
    {"HT+SN", "ALL BUT HATS+SNARE", K_MUTE},
    {"REVERSE", "REVERSE", {{"LENGTH", PL_LEN, KK_LIST, 0, 0, 3, 2}, K_NONE, K_NONE, K_AMT}},
    {"STOP", "TAPE STOP", {{"TIME", PL_TIME, KK_LIST, 0, 0, 3, 1}, K_NONE, K_NONE, K_AMT}},
    {"SWP DN", "SWEEP DOWN", {{"LENGTH", PL_SWLEN, KK_LIST, 0, 0, 4, 2}, {"RESO", 0, KK_PCT, 0, 0, 100, 30},
                             {"RANGE", 0, KK_CUT, 0, 0, 100, 30}, {"SLOPE", PL_SLOPE, KK_LIST, 0, 0, 1, 1}}},
    {"SWP UP", "SWEEP UP", {{"LENGTH", PL_SWLEN, KK_LIST, 0, 0, 4, 2}, {"RESO", 0, KK_PCT, 0, 0, 100, 30},
                           {"RANGE", 0, KK_CUT, 0, 40, 127, 95}, {"SLOPE", PL_SLOPE, KK_LIST, 0, 0, 1, 1}}},
    {"1/32", "LANE REPEAT", {{"LENGTH", LST_NAME, KK_LIST, 0, 0, 5, 5}, K_NONE, K_NONE, K_NONE}},
};
#undef K_STUT
#undef K_ISO
#undef K_MUTE
/* the ring keeps the mono mix >> PUNCH_SH, 16 bits linear (0 = silence): PUNCH_SH bits of headroom over the 16-bit
 * scale for a hot mix (clamped beyond; Ben, after wave 1: "Keep 12 dB"); reads give it back at the mix's scale */
#define PUNCH_SH 2
static int16_t punch_ring[PUNCH_N] __attribute__((section(".pool")));
#define PUNCH_PUT(i, v) (punch_ring[(i) & (PUNCH_N - 1u)] = (int16_t)(v))
/* (wave 13) the COLOUR effects' states, float (the AC79's FPU, as the voice filter). (29 Nov 2026) Each side's on cache lines of
 * its own (pxc_t): the right side may be worked out on CPU1 while CPU0 works out the left (punch_colour) */
typedef struct {
    float iso[7][2];              /* the isolator: seven SVFs (Linkwitz-Riley 24 dB/oct at both crossovers) */
    float mo[2], vo[2][2], ph[4], pfb;   /* motion's SVF, vowel's two formants, the phaser's four stages and its feedback */
    float sw[2][2][2];            /* the sweeps (down, up): two SVFs */
    float isl[3][2];              /* (30 Nov 2026) the isolator thinned (px_iso): three SVFs, 12 dB/oct at both crossovers */
} __attribute__((aligned(32))) pxc_t;
typedef struct {
    pxc_t c[2];                   /* left, right */
    float ig[3];                  /* the isolator's bands' gains (0..1) */
    float swp[2];                 /* the sweeps: where each is in its LENGTH, 0..1 */
    float xf[2];                  /* (30 Nov 2026) ISO's and PHASER's way to their thinner form (perf_shed): 0 whole .. 1 thin */
} pxs_t;
static pxs_t pxs;
static struct {
    int8_t cur;                   /* TIME effect playing (fading out when the one asked for differs), -1 none */
    uint8_t pad;                  /* .. the pad it is (0xFF: the STUTTER lane's step: the knobs' defaults) */
    int32_t g;                    /* wet gain Q15 */
    uint32_t w;                   /* ring write index */
    uint32_t start, t, len;       /* loop / reverse: start index, samples since, length */
    uint32_t pre;                 /* loops: samples of dry still to go to the next division */
    uint32_t k, sub;              /* position in the loop; HALF: odd / even sample */
    uint32_t dspd;                /* tape stop: speed step per sample */
    uint32_t rp;                  /* tape stop: read position Q16 */
    uint32_t spd;                 /* tape stop speed Q16 */
    uint32_t lfo;                 /* jet phase */
    uint32_t pq, pspd;            /* loops: read position in the loop Q16 and its speed (PITCH; 65536: as recorded) */
    int32_t rg, dec;              /* loops: this repeat's gain and the gain from one repeat to the next (DECAY), Q15 */
    uint32_t gl;                  /* loops: the part of each repeat that sounds (GATE; len: all) */
    int32_t held_l, held_r, hn;   /* crush: the sample held, how long more */
    int32_t thl, thr;             /* crush: THIN's low-pass a side */
    int32_t pg[PP_N];             /* the colour effects' wet gains, Q15 */
    uint8_t iso_t;                /* the isolator's bands asked for (kept as they were while it fades out) */
    uint32_t pfree;               /* the colour LFOs' own clock when stopped (samples) */
} punch = {.cur = -1, .pad = 0xFF, .pspd = 65536, .rg = 32767, .dec = 32767};

/* (PHEBUS, 21 Nov 2026, Ben: "a stutter sequencer ... where you could set the length of the stutter pattern and then
 * turn stutter on by step"; picker: length "Per step", repeats "The whole mix") The STUTTER lane (ui_stut.c draws and
 * edits it): steps of 1/16 on the transport's grid, its own length, each step off or on with a length 1/4 1/8 1/16 1/32
 * (code 0..3 = PX_LOOP4 .. PX_LOOP32). A lit step under the playhead asks for that loop (stl_want, set a block at a
 * time by seq.c events_block: the block its drum hits start in); punch_process plays it as the punch key would, but
 * on the span played just before the run of lit steps began (punch_seq_align). Steps in a row with the same length are
 * one loop. A pad takes over while it plays. Saved with the project (project.c stl_put / stl_get).
 * (wave 6, Ben: "Keep, and record played FX into it") ev: the pads played while the sequencer recorded, each a span of
 * the lane's steps that plays the pad again (format 8's 124 bytes beside the lane: 31 of them) */
#define PEV_N 31u
typedef struct {
    uint8_t fx;                   /* the pad + 1 (0: empty) | the knob turned while it played << 5 | 0x80: kv holds it */
    uint8_t st, len;              /* its first step (0..63) and how many (1..64) */
    int8_t kv;                    /* that knob's value */
} pev_t;
static struct {
    uint8_t on[8];                /* bit per step */
    uint8_t lc[16];               /* 2 bits a step: the length code */
    uint8_t len;                  /* 1..64 steps */
    uint8_t act;                  /* the lane on (else it keeps its steps and plays nothing, the recorded pads neither) */
    uint8_t lx[8];                /* (PHEBUS, 21 Nov 2026) bit per step: + 4 to its code: 4 = 1/2, 5 = 1/1 (lc 0 / 1) */
    pev_t ev[PEV_N];              /* (wave 6) the pads recorded */
} stl = {.len = 16, .act = 1};
_Static_assert(sizeof(pev_t) * PEV_N == 124u, "the recorded pads fill format 8's room beside the lane");
_Static_assert(PF_NPAD < 31, "a pad + 1 fits pev_t.fx's five bits");
/* (wave 13) the pads' numbering in a saved lane (project.c perf.rsv[0]): 0 = waves 6 to 12's 22 pads, PEV_V13 = these */
#define PEV_V13 13u
static volatile uint8_t pev_drop_n;     /* old spans a load dropped (no pad now): the UI says how many (ui_input.c) */
/* (PHEBUS, Ben 21 Nov 2026: "1/2 would even be nice to play with ... we may as well go the full 1/1"; picker "Replay the
 * steps": "1/2 and 1/1 loop the sequencer's last steps; shorter ones stay as audio stutter") A run of 1/2 or 1/1 steps is
 * too long for the 0.74 s ring: the SEQUENCER replays instead. From the run's first 1/16 (rep_g0, counted from PLAY) every
 * track and the drums play the steps of the half bar / bar just before it, in a loop, notes and locks as they were, for
 * as long as the run lasts (seq.c seq_src); the song position counts on underneath, so afterwards each track plays the
 * step it would have played. rep_l16: the span in 1/16s (8, 16), 0 = none. Set a block at a time (stl_seq). The 1/1 and
 * 1/2 pads do the same (wave 6) */
static uint32_t rep_g0;
static uint8_t rep_l16;
static volatile int8_t stl_want = -1;   /* the loop the lane asks for now, -1 none (audio ISR) */
static int8_t stl_was = -1;             /* .. in the block before (punch_process: a run of lit steps starts) */
static uint32_t stl_t;                  /* samples since that run began */
static uint8_t stl_pos;                 /* the lane's step under the playhead (the screen) */
static uint8_t stl_view;                /* the lane is on screen: FX's STUT (wave 14, ui_stut.c stl_open; any voice) */
static int stl_lit(uint32_t s) { return (stl.on[(s >> 3) & 7u] >> (s & 7u)) & 1u; }
static uint32_t stl_code(uint32_t s)    /* 0..3: 1/4 1/8 1/16 1/32 (the ring's loops); 4: 1/2, 5: 1/1 (the sequencer's) */
{
    return ((uint32_t)stl.lc[(s >> 2) & 15u] >> (2u * (s & 3u)) & 3u) | ((uint32_t)stl.lx[(s >> 3) & 7u] >> (s & 7u) & 1u) << 2;
}

/* ---- the pads (wave 6) ---- */
static struct {
    volatile uint32_t held, lat;  /* the pads held on the keys (keyboard ISR), latched (OCT+) */
    uint32_t lane, act;           /* the recorded pads playing now, everything playing (perf_block) */
    uint32_t rprev, ropen;        /* recording: the pads played in the block before, those with a span open */
    volatile uint32_t rsplit;     /* (wave 13) a held pad that became another (the lane's repeat, another length): its span
                                   * ends and a new one starts */
    uint16_t stamp[PF_NPAD], ctr;    /* the order they started in (the last TIME pad wins) */
    uint16_t rg0[PF_NPAD];           /* recording: the 16th its span started (low bits) .. */
    uint8_t rst[PF_NPAD];            /* .. and its step on the lane */
    int8_t par[PF_NPAD][4];          /* the knobs' values */
    uint8_t kn[PF_NPAD];             /* the knob turned while it played (k + 1, 0 none), for the recording .. */
    int8_t knv[PF_NPAD];             /* .. and its value */
    uint8_t ovk[PF_NPAD];            /* the lane plays it: its recorded knob (k + 1, 0 none) .. */
    int8_t ovv[PF_NPAD];             /* .. and value */
    uint8_t last;                 /* the pad the knobs turn (the last pressed that has knobs: not a mute) */
    uint8_t cap;                  /* (wave 13) the last pad pressed (the caption names it) */
    int8_t ring;                  /* the TIME effect on the ring now (PX_*), -1 none, -2 a replay (the ring stays dry) */
    uint8_t seq16;                /* a 1/2 or 1/1 pad: the replay's span in 1/16s */
    volatile uint8_t full;        /* a recorded pad found the lane full (the UI says so once) */
    uint8_t rmark;                /* a recording pass began: its first span marks the lane's undo */
    volatile uint8_t pchg;        /* (28 Nov 2026) other steps came in (CHAIN, a pattern picked or loaded: project.c proj_apply,
                                   * chain_go): the UI ends its holds on steps (ui_stut.c pat_hold_end). (The byte the lane's
                                   * old black keys had) */
    uint8_t lso;                  /* .. recording: the length its open span plays */
    int32_t thr[2];               /* the throws: the reverb's and the delay's send asked for, Q15 */
    int32_t fb;                   /* ECHO: the delay's feedback at least (fx.c), G_DFDBK * 230 scale */
} perf = {.last = PF_S4, .cap = PF_S4, .ring = -1};
static void perf_undo_mark(void);       /* seq.c: the lane before a recording pass writes into it */
static void perf_init(void)             /* the knobs at their start (power-on) */
{
    uint32_t p, k;
    for (p = 0; p < PF_NPAD; p++)
        for (k = 0; k < 4u; k++)
            perf.par[p][k] = PFD[p].k[k].def;
}
static int32_t pf_val(uint32_t p, uint32_t k)   /* a knob's value now: the recorded one while the lane plays the pad */
{
    if ((perf.lane >> p) & 1u && !(((perf.held | perf.lat) >> p) & 1u) && perf.ovk[p] == k + 1u)
        return perf.ovv[p];
    return perf.par[p][k];
}
static int32_t pf_amt(uint32_t p)       /* AMOUNT, Q15 (100 %: 32767, as the old punch-in's full wet) */
{
    int32_t a = pf_val(p, 3);
    return a >= 100 ? 32767 : a * 32767 / 100;
}
/* a pad pressed (seq.c key_down, keyboard ISR). OCT+ held: latch it (a latched one: off). A latched pad pressed: off
 * (the MPC's) */
static void perf_press(uint32_t p, uint32_t latch)
{
    uint32_t b = PFB(p);
    if (p >= PF_NPAD)
        return;
    if (p != PF_LSTUT && !((PF_MUTES >> p) & 1u))   /* (a mute and the lane's repeats have no knobs here: the knobs stay) */
        perf.last = (uint8_t)p;
    if (p != PF_LSTUT)
        perf.cap = (uint8_t)p;
    perf.kn[p] = 0;
    if (latch || (perf.lat & b)) {
        perf.lat ^= b;
        perf.held &= ~b;
        return;
    }
    perf.held |= b;
}
static void perf_release(uint32_t p)
{
    if (p < PF_NPAD)
        perf.held &= ~PFB(p);
}
static void perf_latch_held(void) { perf.lat |= perf.held; }   /* OCT+ with pads held (UI) */
static void perf_unlatch(void) { perf.lat = 0; }                /* OCT-: every latch off (UI); STOP */
static uint32_t pf_count(uint32_t m)
{
    uint32_t n = 0;
    for (; m; m &= m - 1u)
        n++;
    return n;
}
/* a span recorded: the pad's spans it overlaps go, then it takes a free place (none: perf.full) */
static void perf_rec_put(uint32_t p, uint32_t st, uint32_t len, uint32_t L)
{
    uint32_t i, fr = PEV_N, kn = perf.kn[p];
    int8_t kv = perf.knv[p];
    if (p == PF_LSTUT)                              /* (wave 13: the lane's repeat keeps the length it played) */
        kn = 1, kv = (int8_t)perf.lso;
    if (perf.rmark) {                               /* (the first span of this take: the lane before it, for EDIT + OCT-) */
        perf.rmark = 0;
        perf_undo_mark();
    }
    for (i = 0; i < PEV_N; i++) {
        pev_t *e = &stl.ev[i];
        if (!e->fx) {
            if (fr == PEV_N)
                fr = i;
            continue;
        }
        if ((e->fx & 31u) == p + 1u && e->st < L && (p != PF_LSTUT || e->kv == kv) &&
            ((e->st + L - st) % L < len || (st + L - e->st) % L < (e->len < L ? e->len : L))) {
            e->fx = 0;                              /* (bytes: the ISR's own; the UI edits with it off) */
            if (fr == PEV_N || i < fr)
                fr = i;
        }
    }
    if (fr == PEV_N) {
        perf.full = 1;
        return;
    }
    stl.ev[fr].st = (uint8_t)st;
    stl.ev[fr].len = (uint8_t)len;
    stl.ev[fr].kv = kv;
    stl.ev[fr].fx = (uint8_t)((p + 1u) | (kn ? ((kn - 1u) << 5 | 0x80u) : 0u));
}
static void perf_rec_drop(void) { perf.rprev = perf.ropen = 0; }   /* a pattern or a project loaded: the spans open go */
/* once a block, before the tracks (seq.c events_block, stl_seq): what plays, recorded, chosen */
static void perf_block(void)
{
    uint32_t L = stl.len ? stl.len : 16u, q = BEAT_U / 4u, g16 = clk_beat * 4u + clk_pos / q, s = g16 % L;
    uint32_t live = perf.held | perf.lat, lane = 0, act, rise, i, best = PF_NPAD, dm = 0;
    uint32_t qn = g16 + (clk_pos % q >= q / 2u);   /* (the nearest 16th: a span's ends are quantised) */
    uint16_t age = 0xFFFF;
    if (song.playing && stl.act)                    /* the lane's recorded pads at this step */
        for (i = 0; i < PEV_N; i++) {
            const pev_t *e = &stl.ev[i];
            uint32_t p = (e->fx & 31u) - 1u, ln = e->len < L ? e->len : L;
            if (!e->fx || p >= PF_NPAD || e->st >= L || (s + L - e->st) % L >= ln)
                continue;
            lane |= PFB(p);
            perf.ovk[p] = e->fx & 0x80u ? (uint8_t)(((e->fx >> 5) & 3u) + 1u) : 0u;
            perf.ovv[p] = e->kv;
        }
    {   /* recording (the sequencer recording, playing): a pad's span from its press (or latch) to its release */
        static uint8_t rec_was;
        uint32_t rec = song.rec && song.playing, cur = rec ? live : 0u, split = perf.rsplit & cur & perf.ropen;
        uint32_t up = (cur & ~perf.rprev) | split, dn = (perf.ropen & ~cur) | split;
        perf.rsplit = 0;
        if (rec && !rec_was)
            perf.rmark = 1;
        rec_was = (uint8_t)rec;
        for (i = 0; dn >> i; i++)
            if ((dn >> i) & 1u) {
                uint32_t len = (uint16_t)((uint16_t)qn - perf.rg0[i]);
                if (!len && ((split >> i) & 1u))
                    continue;                       /* (another length within the same 16th: the new one only) */
                perf_rec_put(i, perf.rst[i] % L, len < 1u ? 1u : len > L ? L : len, L);
            }
        perf.ropen &= ~dn;
        for (i = 0; up >> i; i++)
            if ((up >> i) & 1u) {
                perf.rg0[i] = (uint16_t)qn;
                perf.rst[i] = (uint8_t)(qn % L);
            }
        if ((up >> PF_LSTUT) & 1u)
            perf.lso = (uint8_t)perf.par[PF_LSTUT][0];
        perf.ropen |= up;
        perf.rprev = cur;
    }
    act = live | lane;
    rise = act & ~perf.act;
    for (i = 0; rise >> i; i++)
        if ((rise >> i) & 1u)
            perf.stamp[i] = ++perf.ctr;
    perf.act = act;
    perf.lane = lane;
    for (i = 0; i < PF_NPAD; i++)                      /* the TIME pad: the last started */
        if ((act & PF_TIME) >> i & 1u && (uint16_t)(perf.ctr - perf.stamp[i]) < age) {
            age = (uint16_t)(perf.ctr - perf.stamp[i]);
            best = i;
        }
    perf.seq16 = 0;
    perf.ring = -1;
    if (best < PF_NPAD) {
        perf.ring = best == PF_LSTUT ? (int8_t)LST_PX[clamp(pf_val(PF_LSTUT, 0), 0, (int32_t)LST_N - 1)]
                    : PF_RING[best] >= 0 ? PF_RING[best] : -2;
        if (best == PF_S1 || best == PF_S2)
            perf.seq16 = best == PF_S1 ? 16u : 8u;
        punch.pad = (uint8_t)best;
    }
    /* (wave 13) the mutes: the voices' (as wave 6's kills: faded, playing on unheard) and the drum slots' */
    perf_kill = (uint8_t)((act >> PF_MV1) & 7u);
    for (i = 0; i < 4u; i++)
        if ((act >> (PF_MKICK + i)) & 1u)
            dm |= PF_DMASK[i];
    perf_dmute = (uint16_t)dm;
    perf.thr[0] = (act >> PF_VERB) & 1u ? pf_amt(PF_VERB) : 0;
    perf.thr[1] = (act >> PF_ECHO) & 1u ? pf_amt(PF_ECHO) : 0;
    perf.fb = pf_val(PF_ECHO, 1) * 127 / 100 * 230;
}
static void stl_tick(void)              /* seq.c events_block, before the clock moves on: the step this block is in */
{
    int32_t w = -1;
    uint32_t s = (clk_beat * 4u + clk_pos / (BEAT_U / 4u)) % (stl.len ? stl.len : 16u);
    stl_pos = (uint8_t)s;
    if (song.playing && stl.act && stl_lit(s) && stl_code(s) < 4u)
        w = (int32_t)stl_code(s);       /* (1/2, 1/1: the sequencer's, stl_seq) */
    stl_want = (int8_t)w;
}
static void stl_seq(void)               /* seq.c events_block, before the tracks' steps: a 1/2 or 1/1 run (rep_*) */
{
    uint32_t g, s, c, l16;
    perf_block();                       /* (wave 6: the pads first; a 1/1 or 1/2 pad comes before the lane) */
    g = clk_beat * 4u + clk_pos / (BEAT_U / 4u), s = g % (stl.len ? stl.len : 16u), c = stl_code(s);
    l16 = song.playing && stl.act && stl_lit(s) && c >= 4u ? (c == 4u ? 8u : 16u) : 0u;
    if (perf.ring != -1)                /* a pad's TIME effect plays: the lane's steps wait */
        l16 = 0;
    if (perf.seq16 && song.playing)
        l16 = perf.seq16;
    if (l16 != rep_l16)                 /* a run begins here (lit steps in a row with the same length: one run) */
        rep_g0 = g;
    rep_l16 = (uint8_t)l16;
}

static int px_loop(int32_t fx) { return fx <= PX_LOOP16D; }   /* on the grid */
static int px_replay(int32_t fx) { return fx <= PX_HALF; }    /* replays a span of the ring */

static uint32_t beat_samples(void) { return (uint32_t)FS * 60u / (uint32_t)song.g[G_BPM]; }

static int32_t ring_raw(uint32_t i) { return punch_ring[i & (PUNCH_N - 1u)]; }   /* the sample kept (mix >> PUNCH_SH) */
static int32_t ring_at(uint32_t i) { return ring_raw(i) << PUNCH_SH; }
static int32_t ring_q16(uint32_t p)                 /* read at Q16 position, linear (on the stored values: no overflow) */
{
    int32_t a = ring_raw(p >> 16), b = ring_raw((p >> 16) + 1u);
    return (a + (((b - a) * (int32_t)((p >> 1) & 0x7FFFu)) >> 15)) << PUNCH_SH;
}
static int32_t ring_raw_q16(uint32_t p)             /* ring_q16 at the stored scale */
{
    int32_t a = ring_raw(p >> 16), b = ring_raw((p >> 16) + 1u);
    return a + (((b - a) * (int32_t)((p >> 1) & 0x7FFFu)) >> 15);
}

/* the length of a TIME effect's span, samples */
static uint32_t punch_len(int32_t fx, uint32_t beat)
{
    /* the loops: beat x NUM / DEN (1/4 .. 1/32, 1/8T, 1/16T; wave 13: 1/4T, 1/8D, 1/16D) */
    static const uint8_t NUM[9] = {1, 1, 1, 1, 1, 1, 2, 3, 3}, DEN[9] = {1, 2, 4, 8, 3, 6, 3, 4, 8};
    uint32_t p = punch.pad, len;
    if (fx <= PX_LOOP16D)
        len = beat * NUM[fx] / DEN[fx];
    else if (fx == PX_REV)                              /* REVERSE: LENGTH (1/4: a beat, as the old one) */
        len = p < PF_NPAD ? beat * PL_LEN16[clamp(pf_val(p, 0), 0, 3)] / 4u : beat;
    else if (fx == PX_HALF)                             /* HALF: LENGTH heard, half of it played (1/4: beat / 2) */
        len = p < PF_NPAD ? beat * PL_LEN16[clamp(pf_val(p, 0), 0, 3)] / 8u : beat / 2u;
    else
        len = beat;
    if (len > PUNCH_N - 1024u)
        len = PUNCH_N - 1024u;
    if (len < 64u)
        len = 64u;
    return len;
}
/* the loops' PITCH, DECAY and GATE (a pad's; the STUTTER lane's steps and its repeats past 1/16: none), a block at a time */
static void punch_loop_knobs(void)
{
    uint32_t p = punch.pad;
    if (p >= PF_NPAD || PF_RING[p] < 0 || PF_RING[p] > PX_LOOP16D) {
        punch.pspd = 65536u, punch.dec = 32767, punch.gl = punch.len;
        return;
    }
    punch.pspd = (uint32_t)pr_ratio(pf_val(p, 0) << 8);
    punch.dec = (100 - pf_val(p, 1)) * 32767 / 100;
    punch.gl = pf_val(p, 2) >= 100 ? punch.len : punch.len * (uint32_t)pf_val(p, 2) / 100u;
}

/* (wave 7) where a loop's read starts: (k * pspd) mod (len << 16), in 32 bits (the device has no 64-bit divide or modulo:
 * __umoddi3). len <= PUNCH_N - 1024 (< 2^15), k < len, pspd < 2^18 (PITCH +12: 2^17). pspd = ph 2^16 + pl: the ph part
 * is ((k ph) mod len) 2^16, exact; k pl < 2^31; their sum < 2^32. Equal to the 64-bit form over every k, len, pspd
 * (tests/punch_test.c punch_pq0 against it) */
static uint32_t punch_pq0(uint32_t k, uint32_t pspd, uint32_t len)
{
    uint32_t m = len << 16, hi = ((k * (pspd >> 16)) % len) << 16, lo = k * (pspd & 0xFFFFu);
    return (hi + lo) % m;
}
static void punch_start(int32_t fx)
{
    uint32_t beat = beat_samples(), len, ph = clk_samples();
    punch.cur = (int8_t)fx;
    punch.t = 0;
    len = punch_len(fx, beat);
    punch.len = len;
    punch.pre = 0;
    punch.start = punch.w;
    if (px_loop(fx) && song.playing) {                /* on the grid: */
        uint32_t back;
        if (fx >= PX_LOOP4T)                            /* (wave 13: a length that is not a beat's share: on the bar's grid) */
            ph += (clk_beat & 3u) * beat;
        back = ph % len;
        if (len - back <= 1536u) {                      /* just before a division: from that one */
            punch.pre = len - back;
        } else {                                        /* else from the last division start */
            punch.start = punch.w - back;
            punch.t = back;
        }
    }
    punch.rp = punch.w << 16;
    punch.spd = 65536u;
    punch.dspd = 65536u / len + 1u;
    if (fx == PX_STOP && punch.pad < PF_NPAD)             /* TAPE STOP: TIME (1/4: to a stop in a beat, as the old one) */
        punch.dspd = 65536u / (beat * PL_TIME16[clamp(pf_val(punch.pad, 0), 0, 3)] / 4u) + 1u;
    punch.sub = 0;
    punch.k = punch.t % len;
    punch.lfo = 0;
    punch.rg = 32767;
    punch_loop_knobs();
    punch.pq = punch_pq0(punch.k, punch.pspd, len);
    if (fx == PX_FLANGE)                                /* JET: the sweep starts at its shortest delay */
        punch.lfo = 0xC0000000u;
}

/* the wet sample for the mono ring effects (after the ring got this sample); no divide per
 * sample: k is the position in the loop, counted up and wrapped */
static int32_t punch_ring_fx(int32_t fx)
{
    uint32_t len = punch.len, k = punch.k;
    int32_t y;
    switch (fx) {
    case PX_REV:
        y = ring_at(punch.start - k);
        break;
    case PX_STOP:
        y = ring_q16(punch.rp);
        punch.rp += punch.spd;
        punch.spd = punch.spd > punch.dspd ? punch.spd - punch.dspd : 0u;   /* to a stop in its TIME */
        return ((y >> PUNCH_SH) * (int32_t)(punch.spd >> 4)) >> (12 - PUNCH_SH);
    default:                                        /* loops, HALF */
        if (punch.pspd != 65536u) {                 /* (PITCH: the repeat read faster or slower, from its start) */
            y = ring_q16((punch.start << 16) + punch.pq);
            punch.pq += punch.pspd;
            if ((punch.pq >> 16) >= len)
                punch.pq -= len << 16;
        } else {
            y = ring_at(punch.start + k);
        }
        break;
    }
    if (fx != PX_HALF || (punch.sub ^= 1u) == 0u) {     /* HALF: every other sample */
        if (k + 1u >= len) {
            punch.k = 0;
            punch.pq = 0;
            if (punch.dec < 32767)
                punch.rg = (punch.rg * punch.dec) >> 15;   /* DECAY: each repeat quieter */
        } else {
            punch.k = k + 1u;
        }
    }
    if (punch.rg != 32767)
        y = ((y >> 3) * (punch.rg >> 3)) >> 9;
    if (k >= punch.gl)                                  /* GATE: the rest of the repeat silent (64 samples down) */
        y = k - punch.gl >= 64u ? 0 : (y * (int32_t)(64u - (k - punch.gl))) >> 6;
    /* declick at the seams */
    return k < 64u ? (y * (int32_t)k) >> 6 : len - k < 64u ? (y * (int32_t)(len - k)) >> 6 : y;
}

/* the loops, HALF and REVERSE replay ring samples [start, start + len) (REVERSE: up to start,
 * backwards). The ring keeps recording the mix, and after PUNCH_N samples (0.74 s) the writer comes
 * round into that span: it skips those slots once the loop is captured, so a held loop plays for as
 * long as the key is held. The rest of the ring keeps recording (the next effect has its past). */
static int punch_owns(int32_t fx, uint32_t w)
{
    uint32_t d = w - punch.start, len = punch.len;
    if (fx < 0 || !px_replay(fx) || punch.pre)
        return 0;
    if (fx == PX_REV)
        return d >= 1u && ((d + len - 1u) & (PUNCH_N - 1u)) < len;
    return d >= len && (d & (PUNCH_N - 1u)) < len;
}

static int32_t px_ramp(int32_t g, int32_t target)   /* a wet gain a sample nearer its target (64 samples end to end) */
{
    return g < target ? (g + 512 > target ? target : g + 512) : g > target ? (g - 512 < target ? target : g - 512) : g;
}
#define PX_WET(X, W, G) ((X) + (((((W) - (X)) >> 3) * ((G) >> 3)) >> 9))   /* (no 32-bit overflow) */

/* ---- (wave 13) the colour effects' filters, float: the trapezoidal SVF (A. Simper; dsp.c tsvf_lp's, at float precision so
 * the isolator's bands add back up to the mix) */
#define PX_PI 3.14159265f
#define PX_IN (1.0f / 131072.0f)                          /* the mix (int, about +-2^17 at full scale) <-> +-1 */
typedef struct { float k, a1, a2, a3; } fsvf_t;
static float px_tan(float x)                              /* tan x (Pade; 0.3 % at 1.28, about 18 kHz) */
{
    x = x > 1.28f ? 1.28f : x;
    return x * (15.0f - x * x) / (15.0f - 6.0f * x * x);
}
static void fsvf_set(fsvf_t *c, float hz, float k)        /* k: the damping (1.414: Butterworth; small: resonant) */
{
    float g = px_tan(PX_PI * hz * (1.0f / (float)FS));
    c->k = k;
    c->a1 = 1.0f / (1.0f + g * (g + k));
    c->a2 = g * c->a1;
    c->a3 = g * c->a2;
}
static inline float fsvf(const fsvf_t *c, float *s, float x, float *bp)   /* -> the low-pass; *bp the band-pass */
{
    float v3 = x - s[1], v1 = c->a1 * s[0] + c->a2 * v3, v2 = s[1] + c->a2 * s[0] + c->a3 * v3;
    s[0] = 2.0f * v1 - s[0];
    s[1] = 2.0f * v2 - s[1];
    *bp = v1;
    return v2;
}
#define FSVF_HP(c, x, lp, bp) ((x) - (c)->k * (bp) - (lp))
static float px_hz(float idx) { return 30.0f * fm_exp2f(idx * (9.0589f / 127.0f)); }   /* CUTOFF_HZ's scale: 0 30 Hz .. 127 16 kHz */
#define PX_BW 1.41421356f
static int32_t px_out(float y)                            /* back to the mix's scale (bounded: a resonance never runs away) */
{
    y *= 131072.0f;
    return (int32_t)(y > 1048576.0f ? 1048576.0f : y < -1048576.0f ? -1048576.0f : y);
}
/* the colour effects' LFO phase, 0..1, over span16 16ths: on the song's grid while playing, else their own clock */
static float px_phase(uint32_t span16, uint32_t beat)
{
    uint32_t q, u;
    if (!span16)
        return 0.0f;
    if (song.playing) {
        q = BEAT_U / 4u;
        u = (clk_beat * 4u + clk_pos / q) % span16;
        return ((float)u + (float)(clk_pos % q) * (1.0f / (float)q)) / (float)span16;
    }
    u = beat / 4u * span16;
    return (float)(punch.pfree % (u ? u : 1u)) / (float)(u ? u : 1u);
}
static float px_cos01(float ph)                           /* (1 - cos 2 pi ph) / 2: 0 at the start, 1 half way */
{
    return 0.5f - 0.5f * (float)sine_i((uint32_t)(ph * 4294967040.0f) + 0x40000000u) * (1.0f / 32768.0f);
}
/* the vowels, U O A E I (the knob's order: the second formant climbing), F1 and F2 in CUTOFF_HZ's scale */
static const float VOW_F1[5] = {46.6f, 59.6f, 64.6f, 58.1f, 44.4f},    /* 300 570 730 530 270 Hz */
                   VOW_F2[5] = {68.1f, 67.4f, 72.7f, 83.3f, 87.7f};    /* 870 840 1090 1840 2290 Hz */

/* the COLOUR effects (after the TIME effect), in place */
/* (29 Nov 2026, Ben's pick: "under overload, thin/ease the PERFORM colour effects FIRST, before any drum tail or note") the
 * overload guard's first stage (voice.c shed_voice). (30 Nov 2026, Ben on 1.0.10: "the iso fx and phaser don't work at all")
 * It took an effect's wet share down to dry, and with the four parts alone near the guard's 85 % the next request took ISO
 * the moment it was pressed, then PHASER: a held pad never heard. Now a pad played is always heard: the guard thins the two
 * heaviest instead, never further. ISO goes to its thinner form, 12 dB/oct at both crossovers (three filters at most, not
 * seven: about half the work), PHASER to two all-passes (one notch, not two: half the work); each crossfades there over
 * 256 samples (~6 ms), its pad lit. One a request, ISO first; while one is on its way a light request (85 %) waits, a hard
 * one (95 % or a late half) takes the next. With both thin (or not played) the guard goes on to its later stages (MODAL's
 * modes, the drums' tails, quiet tails, then notes, as before). ~1 s with no half over 85 % gives one back whole, PHASER
 * first. A pad let go and pressed again starts whole */
static const uint8_t PX_THIN_ORDER[2] = {PP_ISO, PP_PHASER};
#define PX_THIN_STEP 0.00390625f                        /* a sample: 256 samples from whole to thin (a power of 2: lands
                                                         * exactly) */
#define PX_THIN_CALM 172u                               /* halves (~1 s) */
static uint8_t px_thin;                                 /* bit 0 ISO, bit 1 PHASER: thinned by the guard */
static uint32_t px_thin_n;                              /* (the LOAD screen) effects thinned since power-on */
static uint32_t pp_on(uint32_t j)                       /* colour effect j is played (its pad held, latched or on the lane) */
{
    return j == PP_ISO ? (perf.act & PF_ISO) != 0u : (perf.act >> PP_PAD[j]) & 1u;
}
static int perf_shed(int hard)                          /* the guard (voice.c shed_voice): 1 = an effect thinned (or one on
                                                         * its way: a light request waits for it) */
{
    uint32_t k, moving = 0;
    for (k = 0; k < 2u; k++)
        moving |= pxs.xf[k] != (float)((px_thin >> k) & 1u) && pp_on(PX_THIN_ORDER[k]);
    if (moving && !hard)
        return 1;
    for (k = 0; k < 2u; k++)
        if (pp_on(PX_THIN_ORDER[k]) && !((px_thin >> k) & 1u)) {
            px_thin |= (uint8_t)(1u << k);
            px_thin_n++;
            return 1;
        }
    return 0;
}
static void perf_calm_half(int over)                    /* audio.c, each half: calm for ~1 s, one effect back whole */
{
    static uint16_t calm;
    if (over || !px_thin) {
        calm = 0;
        return;
    }
    if (++calm < PX_THIN_CALM)
        return;
    calm = 0;
    px_thin &= (uint8_t)(px_thin & 2u ? ~2u : ~1u);    /* (PHASER, the lighter, first) */
}
/* (29 Nov 2026) the float colour effects of one block, one side: c 0 left, 1 right, in place in buf. The gains' runs (each
 * effect's wet gain, the isolator's bands) start from the block's values in B and go as they went with both sides together:
 * each side works them out alike, the left's are kept (pg, ig). Everything a side writes is its own (pxs.c[c], buf) */
typedef struct {
    uint32_t n, run, iso_use;
    int32_t tg[PP_N], pg0[PP_N];
    float ib[3], ig0[5], pa[2], vk, swg[2], fb, xt[2];  /* (ig0[3], [4]: ISO's and PHASER's thinning, xt where it goes) */
    fsvf_t ci1, ci2, cmo, cv1, cv2, csw[2][2], cl1, cl2;   /* (cl1, cl2: the thin isolator's crossovers) */
    int32_t *r;                                         /* (the right side, for CPU1) */
} pxb_t;
/* (30 Nov 2026) Each effect runs over the whole block in turn (ISO, MOTION, VOWEL, PHASER, the sweeps), its filters' states
 * held in locals for the block: the same arithmetic in the same order for every sample as one sample through all of them
 * (each effect reads only its input and its own state), the output bit for bit as before, at about half the work */
static float px_thin_to(float x, float to)              /* (the thinning's crossfade, a sample on) */
{
    float d = to - x;
    return x + (d > PX_THIN_STEP ? PX_THIN_STEP : d < -PX_THIN_STEP ? -PX_THIN_STEP : d);
}
/* ig: the bands' gains [0..2], then ISO's thinning [3] (and PHASER's [4]: px_phaser). Whole: LR4 crossovers (as before, bit for
 * bit). Thin (the guard, perf_shed): LR2, critically damped SVFs (k 2), LOW = LP2 at X1 then the all-pass of X2, MID = LP2 at
 * X2 of -HP2 at X1, HIGH = HP2 at X2 of HP2 at X1 (the bands add up to two all-passes, as the whole one's); in between, both
 * and a crossfade of the bands' sum */
#define PX_BANDS()                                       /* (a band in or out: 64 samples end to end) */                 \
    if (bands) {                                                                                                           \
        float dl = b0 - g0;                                                                                                \
        g0 += dl > 0.0156f ? 0.0156f : dl < -0.0156f ? -0.0156f : dl;                                                      \
        dl = b1 - g1;                                                                                                      \
        g1 += dl > 0.0156f ? 0.0156f : dl < -0.0156f ? -0.0156f : dl;                                                      \
        dl = b2 - g2;                                                                                                      \
        g2 += dl > 0.0156f ? 0.0156f : dl < -0.0156f ? -0.0156f : dl;                                                      \
    }                                                                                                                      \
    if (pg != tg) {                                                                                                        \
        pg = px_ramp(pg, tg);                                                                                              \
        w = (float)pg * (1.0f / 32767.0f);                                                                                 \
    }
/* LOW = LP4 at X1 (then the all-pass of X2, so the bands add up); MID = LP4 at X2 of HP4 at X1; HIGH = HP4 at X2 of HP4 at X1
 * (only the bands in use: iso_use) */
#define PX_ISO_WHOLE()                                                                                                     \
    lpa = fsvf(&c1, s[0], x0, &bp);                                                                                        \
    hpa = FSVF_HP(&c1, x0, lpa, bp);                                                                                       \
    if (use & 1u) {                                                                                                        \
        low = fsvf(&c1, s[1], lpa, &bp);                                                                                   \
        (void)fsvf(&c2, s[6], low, &b2v);                                                                                  \
        low -= 2.0f * c2.k * b2v;                       /* (the all-pass of X2: LOW in step with MID and HIGH) */          \
    }                                                                                                                      \
    if (use & 6u) {                                                                                                        \
        lp = fsvf(&c1, s[2], hpa, &bp);                                                                                    \
        hi1 = FSVF_HP(&c1, hpa, lp, bp);                                                                                   \
        lpb = fsvf(&c2, s[3], hi1, &bp);                                                                                   \
        hpb = FSVF_HP(&c2, hi1, lpb, bp);                                                                                  \
        if (use & 2u)                                                                                                      \
            mid = fsvf(&c2, s[4], lpb, &bp);                                                                               \
        if (use & 4u) {                                                                                                    \
            lp = fsvf(&c2, s[5], hpb, &bp);                                                                                \
            high = FSVF_HP(&c2, hpb, lp, bp);                                                                              \
        }                                                                                                                  \
    }
/* thin: LR2 (k 2), LOW = LP2 at X1 then the all-pass of X2, MID = LP2 at X2 of -HP2 at X1, HIGH = HP2 at X2 of HP2 at X1 */
#define PX_ISO_THIN()                                                                                                      \
    lp1 = fsvf(&l1, t[0], x0, &bp);                                                                                        \
    hp1 = -FSVF_HP(&l1, x0, lp1, bp);                   /* (LR2: the high side inverted, so the two add up to an all-pass) */ \
    if (use & 1u) {                                                                                                        \
        lp = fsvf(&l2, t[2], lp1, &bp);                                                                                    \
        lo2 = lp - FSVF_HP(&l2, lp1, lp, bp);           /* (the all-pass of X2) */                                         \
    }                                                                                                                      \
    if (use & 6u) {                                                                                                        \
        lp = fsvf(&l2, t[1], hp1, &bp);                                                                                    \
        mi2 = lp;                                                                                                          \
        hi2 = -FSVF_HP(&l2, hp1, lp, bp);                                                                                  \
    }
/* ig: the bands' gains [0..2], then ISO's thinning [3] (and PHASER's [4]: px_phaser). Whole: LR4 crossovers (as before, bit for
 * bit). Thin (the guard, perf_shed): LR2, critically damped SVFs (k 2), the bands adding up to two all-passes as the whole
 * one's. On the way between, both, and a crossfade of the bands' sum. Each case its own loop */
static void px_iso(const pxb_t *B, pxc_t *S, float *fo, uint32_t m, int32_t *pgp, float *ig)
{
    const fsvf_t c1 = B->ci1, c2 = B->ci2, l1 = B->cl1, l2 = B->cl2;
    float s[7][2], t[3][2], g0 = ig[0], g1 = ig[1], g2 = ig[2], w, xf = ig[3];
    const float b0 = B->ib[0], b1 = B->ib[1], b2 = B->ib[2], xt = B->xt[0], xf0 = ig[3];
    int32_t pg = *pgp, tg = B->tg[PP_ISO];
    uint32_t i, use = B->iso_use, bands = g0 != b0 || g1 != b1 || g2 != b2;
    w = (float)pg * (1.0f / 32767.0f);
    if (xf == 0.0f && xt == 0.0f) {                     /* whole */
        memcpy(s, S->iso, sizeof s);
        for (i = 0; i < m; i++) {
            float x0 = fo[i], lpa, hpa, low = 0.0f, hi1, lpb, hpb, mid = 0.0f, high = 0.0f, bp, b2v, lp;
            PX_BANDS()
            PX_ISO_WHOLE()
            fo[i] = x0 + (g0 * low + g1 * mid + g2 * high - x0) * w;
        }
        memcpy(S->iso, s, sizeof s);
    } else if (xf == 1.0f && xt == 1.0f) {              /* thin */
        memcpy(t, S->isl, sizeof t);
        for (i = 0; i < m; i++) {
            float x0 = fo[i], lo2 = 0.0f, mi2 = 0.0f, hi2 = 0.0f, lp1, hp1, bp, lp;
            PX_BANDS()
            PX_ISO_THIN()
            fo[i] = x0 + (g0 * lo2 + g1 * mi2 + g2 * hi2 - x0) * w;
        }
        memcpy(S->isl, t, sizeof t);
    } else {                                            /* on the way: both */
        memcpy(s, S->iso, sizeof s);
        memcpy(t, S->isl, sizeof t);
        for (i = 0; i < m; i++) {
            float x0 = fo[i], lpa, hpa, low = 0.0f, hi1, lpb, hpb, mid = 0.0f, high = 0.0f, bp, b2v, lp, yw, y;
            float lo2 = 0.0f, mi2 = 0.0f, hi2 = 0.0f, lp1, hp1;
            PX_BANDS()
            PX_ISO_WHOLE()
            PX_ISO_THIN()
            xf = px_thin_to(xf, xt);
            yw = g0 * low + g1 * mid + g2 * high;
            y = yw + (g0 * lo2 + g1 * mi2 + g2 * hi2 - yw) * xf;
            fo[i] = x0 + (y - x0) * w;
        }
        if (xf != xf0 && xf == 1.0f)                    /* (thin now: the whole one's filters at rest, for its way back) */
            memset(s, 0, sizeof s);
        if (xf != xf0 && xf == 0.0f)                    /* (whole again: the thin one's at rest) */
            memset(t, 0, sizeof t);
        memcpy(S->iso, s, sizeof s);
        memcpy(S->isl, t, sizeof t);
    }
    ig[0] = g0, ig[1] = g1, ig[2] = g2, ig[3] = xf;
    *pgp = pg;
}
#undef PX_ISO_THIN
#undef PX_ISO_WHOLE
#undef PX_BANDS
static void px_motion(const pxb_t *B, pxc_t *S, float *fo, uint32_t m, int32_t *pgp)
{
    const fsvf_t c = B->cmo;
    float s[2] = {S->mo[0], S->mo[1]}, w, bp;
    int32_t pg = *pgp, tg = B->tg[PP_MOTION];
    uint32_t i;
    w = (float)pg * (1.0f / 32767.0f);
    for (i = 0; i < m; i++) {
        float o = fo[i];
        if (pg != tg) {
            pg = px_ramp(pg, tg);
            w = (float)pg * (1.0f / 32767.0f);
        }
        (void)fsvf(&c, s, o, &bp);
        fo[i] = o + (bp * c.k * 1.4f - o) * w;
    }
    S->mo[0] = s[0], S->mo[1] = s[1];
    *pgp = pg;
}
static void px_vowel(const pxb_t *B, pxc_t *S, float *fo, uint32_t m, int32_t *pgp)
{
    const fsvf_t c1 = B->cv1, c2 = B->cv2;
    float s1[2] = {S->vo[0][0], S->vo[0][1]}, s2[2] = {S->vo[1][0], S->vo[1][1]}, w, bp, b2, vk = B->vk;
    int32_t pg = *pgp, tg = B->tg[PP_VOWEL];
    uint32_t i;
    w = (float)pg * (1.0f / 32767.0f);
    for (i = 0; i < m; i++) {
        float o = fo[i];
        if (pg != tg) {
            pg = px_ramp(pg, tg);
            w = (float)pg * (1.0f / 32767.0f);
        }
        (void)fsvf(&c1, s1, o, &bp);
        (void)fsvf(&c2, s2, o, &b2);
        fo[i] = o + ((bp + 0.6f * b2) * vk * 1.2f - o) * w;
    }
    S->vo[0][0] = s1[0], S->vo[0][1] = s1[1], S->vo[1][0] = s2[0], S->vo[1][1] = s2[1];
    *pgp = pg;
}
/* PHASER whole: four all-passes; thin (the guard, perf_shed): the first two (one notch), its feedback from the second;
 * on the way between, both and a crossfade (ig[4]) */
static void px_phaser(const pxb_t *B, uint32_t c, pxc_t *S, float *fo, uint32_t m, int32_t *pgp, float *ig)
{
    const float a = B->pa[c], fb = B->fb, xt = B->xt[1], xf0 = ig[4];
    float p0 = S->ph[0], p1 = S->ph[1], p2 = S->ph[2], p3 = S->ph[3], pfb = S->pfb, w, xf = ig[4];
    int32_t pg = *pgp, tg = B->tg[PP_PHASER];
    uint32_t i, mode = xf == 0.0f && xt == 0.0f ? 0u : xf == 1.0f && xt == 1.0f ? 1u : 2u;   /* whole, thin, between */
    w = (float)pg * (1.0f / 32767.0f);
    for (i = 0; i < m; i++) {                           /* (a first-order all-pass, one state: y = a x + s; s = x - a y) */
        float o = fo[i], v = o + fb * pfb, q, v2;
        if (pg != tg) {
            pg = px_ramp(pg, tg);
            w = (float)pg * (1.0f / 32767.0f);
        }
        q = a * v + p0;
        p0 = v - a * q;
        v = q;
        q = a * v + p1;
        p1 = v - a * q;
        v = q;
        if (mode != 1u) {
            v2 = v;
            q = a * v + p2;
            p2 = v - a * q;
            v = q;
            q = a * v + p3;
            p3 = v - a * q;
            v = q;
            if (mode) {
                xf = px_thin_to(xf, xt);
                v = v + (v2 - v) * xf;
            }
        }
        pfb = v;
        fo[i] = o + ((o + v) * 0.5f - o) * w;
    }
    if (xf != xf0 && xf == 1.0f)                        /* (thin now: the last two at rest, for the way back) */
        p2 = p3 = 0.0f;
    S->ph[0] = p0, S->ph[1] = p1, S->ph[2] = p2, S->ph[3] = p3, S->pfb = pfb;
    ig[4] = xf;
    *pgp = pg;
}
static void px_sweep(const pxb_t *B, uint32_t d, pxc_t *S, float *fo, uint32_t m, int32_t *pgp)
{
    const fsvf_t c0 = B->csw[d][0], c1 = B->csw[d][1];
    float s0[2] = {S->sw[d][0][0], S->sw[d][0][1]}, s1[2] = {S->sw[d][1][0], S->sw[d][1][1]}, w, bp, lp, hp;
    int32_t pg = *pgp, tg = B->tg[PP_SWDN + d];
    uint32_t i, two = B->swg[d] != 0.0f;
    for (i = 0; i < m; i++) {
        float o = fo[i], v = o;
        pg += pg < tg ? (pg + 16 > tg ? tg - pg : 16) : (pg - 16 < tg ? tg - pg : -16);   /* (let go: back in about 46 ms, a
                                                         * smooth return) */
        w = (float)pg * (1.0f / 32767.0f);
        if (two) {
            lp = fsvf(&c0, s0, v, &bp);
            v = d ? FSVF_HP(&c0, v, lp, bp) : lp;
        }
        lp = fsvf(&c1, s1, v, &bp);
        hp = d ? FSVF_HP(&c1, v, lp, bp) : lp;
        fo[i] = o + (hp - o) * w;
    }
    S->sw[d][0][0] = s0[0], S->sw[d][0][1] = s0[1], S->sw[d][1][0] = s1[0], S->sw[d][1][1] = s1[1];
    *pgp = pg;
}
static void px_side(const pxb_t *B, uint32_t c, const int32_t *in, int32_t *out, int32_t *pg, float *ig)
{
    pxc_t *S = &pxs.c[c];
    float fo[CTL];
    uint32_t i, j, k, run = B->run, n = B->n, at, m;
    for (j = 0; j < PP_N; j++)
        pg[j] = B->pg0[j];
    for (k = 0; k < 5u; k++)
        ig[k] = B->ig0[k];
    for (at = 0; at < n; at += m) {
        m = n - at > CTL ? CTL : n - at;
        for (i = 0; i < m; i++)
            fo[i] = (float)in[at + i] * PX_IN;
        if (run & 1u << PP_ISO)
            px_iso(B, S, fo, m, &pg[PP_ISO], ig);
        if (run & 1u << PP_MOTION)
            px_motion(B, S, fo, m, &pg[PP_MOTION]);
        if (run & 1u << PP_VOWEL)
            px_vowel(B, S, fo, m, &pg[PP_VOWEL]);
        if (run & 1u << PP_PHASER)
            px_phaser(B, c, S, fo, m, &pg[PP_PHASER], ig);
        for (j = PP_SWDN; j <= PP_SWUP; j++)
            if (run & 1u << j)
                px_sweep(B, j - PP_SWDN, S, fo, m, &pg[j]);
        for (i = 0; i < m; i++)
            out[at + i] = px_out(fo[i]);
    }
}
#if KARMA_DUAL_CORE && KARMA_CPU1_PX
static void px_right_job(void *ctx)                     /* CPU1: the right side into w_l (fx.c: free after the parts' join) */
{
    const pxb_t *B = (const pxb_t *)ctx;
    int32_t pg[PP_N];
    float ig[5];
    uint32_t t0 = fm1_ticks();
    if (B->n <= CTL)                                    /* (CTL at most, as submitted: never past w_l) */
        px_side(B, 1u, B->r, w_l, pg, ig);
    cpu1_busy += fm1_ticks() - t0;
}
#endif
/* both sides: the right one on CPU1 while CPU0 works out the left (one core, or CPU1 retired: one after the other, as
 * before). pg, ig: the gains' runs at the block's end */
static void px_sides(const pxb_t *B, int32_t *l, int32_t *r, int32_t *pg, float *ig)
{
    int32_t pgr[PP_N];
    float igr[5];
#if KARMA_DUAL_CORE && KARMA_CPU1_PX
    if (B->n <= CTL && audio_worker_online && audio_worker_submit(px_right_job, (void *)B)) {
        uint32_t i;
        px_side(B, 0u, l, l, pg, ig);
#if KARMA_BAL_MEAS
        i = fm1_ticks();
        int joined = audio_worker_join();
        cpu0_wait += fm1_ticks() - i;                   /* (30 Nov 2026) CPU0's wait for CPU1 (the LOAD screen) */
        if (joined) {
#else
        if (audio_worker_join()) {
#endif
            for (i = 0; i < B->n; i++)
                r[i] = w_l[i];
            return;
        }                                               /* (CPU1 gave up: retired for the session; the right here) */
    } else
#endif
        px_side(B, 0u, l, l, pg, ig);
    px_side(B, 1u, r, r, pgr, igr);
}
static void punch_colour(int32_t *l, int32_t *r, uint32_t n, uint32_t beat)
{
    uint32_t i, j, on = 0, run = 0, bits = 0, hold = 1, c, iso_use = 0;
    int32_t tg[PP_N], thin = 0;
    fsvf_t ci1, ci2, cmo, cv1, cv2, csw[2][2], cl1 = {0, 0, 0, 0}, cl2 = {0, 0, 0, 0};
    float ib[3] = {0, 0, 0}, pa[2] = {0, 0}, vk = 1.0f, swg[2] = {0, 0}, fb = 0.0f;
    for (c = 0; c < 2u; c++)                            /* (a thinned effect let go and faded out: whole for the next press) */
        if (!pp_on(PX_THIN_ORDER[c]) && !punch.pg[PX_THIN_ORDER[c]])
            px_thin &= (uint8_t)~(1u << c), pxs.xf[c] = 0.0f;
    for (j = 0; j < PP_N; j++) {
        uint32_t p = PP_PAD[j];
        tg[j] = (j == PP_ISO ? (perf.act & PF_ISO) != 0u : (perf.act >> p) & 1u) ? pf_amt(p) : 0;
        if (j >= PP_SWDN)                               /* (the sweeps: no AMOUNT, all of it) */
            tg[j] = (perf.act >> p) & 1u ? 32767 : 0;
        on |= (uint32_t)(tg[j] != 0) << j;
        if (tg[j] || punch.pg[j])
            run |= 1u << j;
    }
    if (!run)
        return;
    if (!song.playing)
        punch.pfree += n;
    if (run & 1u << PP_CRUSH) {                         /* CRUSH: BITS, RATE, THIN (a low shelf down, at about 300 Hz) */
        bits = 18u - (uint32_t)clamp(pf_val(PF_CRUSH, 0), 2, 12);
        hold = (uint32_t)clamp(pf_val(PF_CRUSH, 1), 1, 16);
        thin = clamp(pf_val(PF_CRUSH, 2), 0, 100) * 32767 / 100;
    }
    if (run & 1u << PP_ISO) {                           /* the isolator: LOW X, HIGH X; the bands held */
        if (on & 1u << PP_ISO) {
            uint32_t bt = (perf.act >> PF_ISOL) & 7u;
            if (!punch.pg[PP_ISO])                      /* (from dry: the bands at once, the wet gain fades) */
                for (c = 0; c < 3u; c++)
                    pxs.ig[c] = (float)((bt >> c) & 1u);
            punch.iso_t = (uint8_t)bt;
        }
        fsvf_set(&ci1, (float)PL_X1HZ[clamp(pf_val(PF_ISOL, 0), 0, 11)], PX_BW);
        fsvf_set(&ci2, (float)PL_X2HZ[clamp(pf_val(PF_ISOL, 1), 0, 11)], PX_BW);
        if ((px_thin & 1u) || pxs.xf[0] != 0.0f) {      /* (thinned by the guard: the 12 dB/oct crossovers, px_iso) */
            fsvf_set(&cl1, (float)PL_X1HZ[clamp(pf_val(PF_ISOL, 0), 0, 11)], 2.0f);
            fsvf_set(&cl2, (float)PL_X2HZ[clamp(pf_val(PF_ISOL, 1), 0, 11)], 2.0f);
        }
        for (c = 0; c < 3u; c++)
            ib[c] = (float)((punch.iso_t >> c) & 1u);
        /* (29 Nov 2026, Ben's pick) only the bands held or still fading are worked out (a band is 2 or 3 of the 7 filters);
         * a band left out has its filters cleared, so one pressed later starts from rest as it fades in */
        for (c = 0; c < 3u; c++)
            if (ib[c] != 0.0f || pxs.ig[c] != 0.0f)
                iso_use |= 1u << c;
        if (!(iso_use & 1u))
            memset(pxs.c[0].iso[1], 0, sizeof pxs.c[0].iso[1]), memset(pxs.c[1].iso[1], 0, sizeof pxs.c[1].iso[1]),
            memset(pxs.c[0].iso[6], 0, sizeof pxs.c[0].iso[6]), memset(pxs.c[1].iso[6], 0, sizeof pxs.c[1].iso[6]);
        if (!(iso_use & 6u))
            memset(pxs.c[0].iso[2], 0, sizeof pxs.c[0].iso[2]), memset(pxs.c[1].iso[2], 0, sizeof pxs.c[1].iso[2]),
            memset(pxs.c[0].iso[3], 0, sizeof pxs.c[0].iso[3]), memset(pxs.c[1].iso[3], 0, sizeof pxs.c[1].iso[3]);
        if (!(iso_use & 2u))
            memset(pxs.c[0].iso[4], 0, sizeof pxs.c[0].iso[4]), memset(pxs.c[1].iso[4], 0, sizeof pxs.c[1].iso[4]);
        if (!(iso_use & 4u))
            memset(pxs.c[0].iso[5], 0, sizeof pxs.c[0].iso[5]), memset(pxs.c[1].iso[5], 0, sizeof pxs.c[1].iso[5]);
    }
    if (run & 1u << PP_MOTION) {                        /* MOTION: a band-pass up and down once in RATE, DEPTH octaves */
        float ph = px_phase(PL_MRATE16[clamp(pf_val(PF_MOTION, 0), 0, 3)], beat);
        float oct = (float)clamp(pf_val(PF_MOTION, 1), 0, 100) * 0.06f * px_cos01(ph);
        fsvf_set(&cmo, 150.0f * fm_exp2f(oct), 2.0f - (float)clamp(pf_val(PF_MOTION, 2), 0, 100) * 0.018f);
    }
    if (run & 1u << PP_VOWEL) {                         /* VOWEL: two formants; RATE sweeps them U to I and back */
        uint32_t sp = PL_VRATE16[clamp(pf_val(PF_VOWEL, 1), 0, 4)];
        float pos = (float)clamp(pf_val(PF_VOWEL, 0), 0, 40) * 0.1f, f1, f2, fr;
        int32_t a;
        if (sp) {
            float t = px_phase(sp, beat) + pos * 0.125f;
            t -= (float)(int32_t)t;
            pos = (t < 0.5f ? t : 1.0f - t) * 8.0f;
        }
        a = (int32_t)pos;
        a = a > 3 ? 3 : a;
        fr = pos - (float)a;
        f1 = VOW_F1[a] + (VOW_F1[a + 1] - VOW_F1[a]) * fr;
        f2 = VOW_F2[a] + (VOW_F2[a + 1] - VOW_F2[a]) * fr;
        vk = 0.5f - (float)clamp(pf_val(PF_VOWEL, 2), 0, 100) * 0.0042f;
        fsvf_set(&cv1, px_hz(f1), vk);
        fsvf_set(&cv2, px_hz(f2), vk);
    }
    if (run & 1u << PP_PHASER) {                        /* PHASER: four all-passes swept over RATE, DEPTH, right a quarter on */
        uint32_t sp = PL_SW16[clamp(pf_val(PF_PHASER, 0), 0, 4)];
        float ph = px_phase(sp, beat), dep = (float)clamp(pf_val(PF_PHASER, 1), 0, 100) * 0.05f;
        for (c = 0; c < 2u; c++) {
            float t = px_tan(PX_PI * 200.0f * fm_exp2f(dep * px_cos01(ph + 0.25f * (float)c)) * (1.0f / (float)FS));
            pa[c] = (t - 1.0f) / (t + 1.0f);            /* (the all-passes' coefficient a side) */
        }
        fb = (float)clamp(pf_val(PF_PHASER, 2), 0, 90) * 0.0085f;   /* (FDBK: once a block, not a sample) */
    }
    for (j = PP_SWDN; j <= PP_SWUP; j++)                /* the SWEEPS: from open (down) / the bottom (up) to RANGE in LENGTH,
                                                         * then held */
        if (run & 1u << j) {
            uint32_t p = PP_PAD[j], d = j - PP_SWDN, len = beat * PL_SW16[clamp(pf_val(p, 0), 0, 4)] / 4u;
            float to = (float)clamp(pf_val(p, 2), 0, 127), idx, k2 = 1.6f - (float)clamp(pf_val(p, 1), 0, 100) * 0.0145f;
            if ((on >> j) & 1u && pxs.swp[d] < 1.0f)
                pxs.swp[d] += (float)n / (float)(len ? len : 1u);
            if (pxs.swp[d] > 1.0f)
                pxs.swp[d] = 1.0f;
            idx = d ? to * pxs.swp[d] : 127.0f + (to - 127.0f) * pxs.swp[d];
            fsvf_set(&csw[d][0], px_hz(idx), PX_BW);
            fsvf_set(&csw[d][1], px_hz(idx), k2);       /* (the resonance on the last stage) */
            swg[d] = pf_val(p, 3) ? 1.0f : 0.0f;        /* (24 dB: both stages; 12 dB: the last only) */
        }
    if (run & 1u << PP_CRUSH)                           /* CRUSH first, both sides together (its RATE's count is shared) */
        for (i = 0; i < n; i++) {
            int32_t x = l[i], y = r[i], tx = x, ty = y;
            if (thin) {                                 /* THIN: the lows a step down (a one-pole low-pass taken away) */
                punch.thl += ((x - punch.thl) >> 5) - ((x - punch.thl) >> 8);
                punch.thr += ((y - punch.thr) >> 5) - ((y - punch.thr) >> 8);
                tx = x - (((punch.thl >> 3) * (thin >> 3)) >> 9);
                ty = y - (((punch.thr >> 3) * (thin >> 3)) >> 9);
            }
            if (--punch.hn <= 0) {                      /* RATE: one sample in RATE held */
                punch.hn = (int32_t)hold;
                punch.held_l = tx >= 0 ? tx & ~((1 << bits) - 1) : -((-tx) & ~((1 << bits) - 1));   /* towards zero */
                punch.held_r = ty >= 0 ? ty & ~((1 << bits) - 1) : -((-ty) & ~((1 << bits) - 1));
            }
            punch.pg[PP_CRUSH] = px_ramp(punch.pg[PP_CRUSH], tg[PP_CRUSH]);
            l[i] = PX_WET(x, punch.held_l, punch.pg[PP_CRUSH]), r[i] = PX_WET(y, punch.held_r, punch.pg[PP_CRUSH]);
        }
    if (run & ~1u) {                                    /* the float ones: each side by itself (px_side) */
        pxb_t B;
        int32_t pg1[PP_N];
        float ig1[5];
        B.n = n, B.run = run, B.iso_use = iso_use;
        for (j = 0; j < PP_N; j++)
            B.tg[j] = tg[j], B.pg0[j] = punch.pg[j];
        for (c = 0; c < 3u; c++)
            B.ib[c] = ib[c], B.ig0[c] = pxs.ig[c];
        for (c = 0; c < 2u; c++)                        /* (ISO's and PHASER's thinning: perf_shed) */
            B.ig0[3u + c] = pxs.xf[c], B.xt[c] = (float)((px_thin >> c) & 1u);
        B.ci1 = ci1, B.ci2 = ci2, B.cmo = cmo, B.cv1 = cv1, B.cv2 = cv2, B.cl1 = cl1, B.cl2 = cl2;
        B.csw[0][0] = csw[0][0], B.csw[0][1] = csw[0][1], B.csw[1][0] = csw[1][0], B.csw[1][1] = csw[1][1];
        B.pa[0] = pa[0], B.pa[1] = pa[1], B.vk = vk, B.swg[0] = swg[0], B.swg[1] = swg[1], B.fb = fb;
        B.r = r;
        px_sides(&B, l, r, pg1, ig1);
        for (j = PP_ISO; j < PP_N; j++)                 /* (the left side's run of the gains: the right's the same) */
            punch.pg[j] = pg1[j];
        for (c = 0; c < 3u; c++)
            pxs.ig[c] = ig1[c];
        if (run & 1u << PP_ISO)
            pxs.xf[0] = ig1[3];
        if (run & 1u << PP_PHASER)
            pxs.xf[1] = ig1[4];
    }
    for (j = 0; j < PP_N; j++)                          /* faded out: its state cleared, the next press starts clean */
        if ((run >> j) & 1u && !tg[j] && !punch.pg[j]) {
            if (j == PP_CRUSH)
                punch.hn = 0, punch.thl = punch.thr = 0;
            else if (j == PP_ISO)
                for (c = 0; c < 2u; c++)
                    memset(pxs.c[c].iso, 0, sizeof pxs.c[c].iso), memset(pxs.c[c].isl, 0, sizeof pxs.c[c].isl),
                    memset(pxs.ig, 0, sizeof pxs.ig), punch.iso_t = 0;
            else if (j == PP_MOTION)
                for (c = 0; c < 2u; c++)
                    memset(pxs.c[c].mo, 0, sizeof pxs.c[c].mo);
            else if (j == PP_VOWEL)
                for (c = 0; c < 2u; c++)
                    memset(pxs.c[c].vo, 0, sizeof pxs.c[c].vo);
            else if (j == PP_PHASER)
                for (c = 0; c < 2u; c++)
                    memset(pxs.c[c].ph, 0, sizeof pxs.c[c].ph), pxs.c[c].pfb = 0.0f;
            else
                for (c = 0; c < 2u; c++)
                    memset(pxs.c[c].sw[j - PP_SWDN], 0, sizeof pxs.c[c].sw[0]), pxs.swp[j - PP_SWDN] = 0.0f;
        }
}

/* l, r: the mix before the master (fx.c mix_block), n samples, in place */
static void punch_process(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i;
    int32_t want = perf.ring, sq = stl_want;
    uint32_t beat, binc, ftap = 9000;
    if (sq != stl_was)                                  /* (PHEBUS) the STUTTER lane: a run of lit steps begins */
        stl_t = 0;
    stl_was = (int8_t)sq;
    if (want == -1)                                     /* (a pad comes first) */
        want = sq;
    else
        sq = -1;
    if (want < -1)                                      /* (a 1/1 or 1/2 pad: the sequencer replays, the ring stays dry) */
        want = -1;
    if (sq >= 0)
        punch.pad = 0xFF;                               /* (the lane's step: its loop as the lane always played it) */
    beat = beat_samples();                              /* per block: no divide per sample */
    if (punch.cur < 0 && want < 0) {                   /* idle: only the ring */
        for (i = 0; i < n; i++)
            PUNCH_PUT(punch.w++, clamp((l[i] + r[i]) >> (1 + PUNCH_SH), -32768, 32767));
        punch_colour(l, r, n, beat);
        return;
    }
    if (punch.cur < 0 && want >= 0) {
        punch_start(want);
        if (sq >= 0) {                                  /* the lane's: the span just before its run, from the run's
                                                         * start (a block late after another loop's fade: its phase) */
            punch.pre = 0;
            punch.t = stl_t;
            punch.k = stl_t % punch.len;
            punch.start = punch.w - stl_t - punch.len;
        }
    } else if (punch.cur >= 0 && px_loop(punch.cur)) {
        punch_loop_knobs();                             /* (the knobs turned while it plays) */
    }
    stl_t += n;
    binc = 0xFFFFFFFFu / beat;                          /* a turn a beat */
    {
        int32_t amt = punch.pad < PF_NPAD ? pf_amt(punch.pad) : 32767, fx = punch.cur;
        if (punch.pad == PF_LSTUT)                      /* (the lane's repeats: no AMOUNT, all of it) */
            amt = 32767;
        if (fx == PX_FLANGE && punch.pad < PF_NPAD) {      /* JET: RATE (two bars a sweep to start), FDBK */
            binc = binc * 4u / PL_FRATE16[clamp(pf_val(punch.pad, 0), 0, 3)];
            ftap = (uint32_t)pf_val(punch.pad, 1) * 9000u / 55u;
        } else if (fx == PX_FLANGE) {
            binc >>= 2;
        }
    for (i = 0; i < n; i++) {
        int32_t x = l[i], y = r[i], wl = x, wr = y, m = (x + y) >> 1;
        uint32_t target = want == fx ? (uint32_t)amt : 0u;
        if (!punch_owns(fx, punch.w))                   /* (a held loop keeps its material) */
            PUNCH_PUT(punch.w, clamp(m >> PUNCH_SH, -32768, 32767));
        switch (fx) {
        case PX_FLANGE: {                               /* JET: 0.6..6 ms, swept over RATE, left and right a quarter apart,
                                                         * high feedback (the ring is the delay line) */
            uint32_t dl = (26u << 16) + (uint32_t)((sine_i(punch.lfo) + 32768) * 240),
                     dr = (26u << 16) + (uint32_t)((sine_i(punch.lfo + 0x40000000u) + 32768) * 240);
            int32_t el = ring_raw_q16((punch.w << 16) - dl), er = ring_raw_q16((punch.w << 16) - dr);
            punch.lfo += binc;
            PUNCH_PUT(punch.w, clamp((m >> PUNCH_SH) + (((el + er) * (int32_t)ftap) >> 15), -32768, 32767));   /* feedback */
            wl = ((x + (el << PUNCH_SH)) * 5) >> 3;
            wr = ((y + (er << PUNCH_SH)) * 5) >> 3;
            break;
        }
        default:
            if (fx < 0)
                break;
            if (punch.pre) {                            /* waiting for the division */
                if (!--punch.pre) {
                    punch.start = punch.w + 1u;
                    punch.k = 0;
                    punch.pq = 0;
                }
                break;
            }
            wl = wr = punch_ring_fx(fx);
            break;
        }
        punch.g = px_ramp(punch.g, (int32_t)target);
        l[i] = PX_WET(x, wl, punch.g);
        r[i] = PX_WET(y, wr, punch.g);
        punch.w++;
        punch.t++;
        if (punch.g == 0 && want != fx) {              /* faded out: none until the next block, which starts the
                                                         * next one with its own set-up; at most 31 samples dry */
            punch.cur = -1;
            fx = -1;
        }
    }
    }
    punch_colour(l, r, n, beat);
}

/* a key (0..26, from F3) -> its white key index 0..15, -1 = a black key (the layers' steps use it too) */
static int32_t punch_key(uint32_t k)
{
    static const int8_t W[12] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6};   /* from F */
    int32_t i = W[k % 12u];
    return i < 0 ? -1 : (int32_t)(k / 12u) * 7 + i;
}
/* the black keys, F#3 .. F#5 (the drum screen's RETRIG rates use them too); the pads on them are 16 + their place */
static const uint8_t PUNCH_BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* the keyboard (seq.c keyboard_block) while FX is held: a key -> its pad (-1 none) */
static int32_t punch_fx_of_key(uint32_t k)
{
    int32_t w = punch_key(k);
    uint32_t i;
    if (w >= 0)
        return w;
    for (i = 0; i < 11u; i++)
        if (PUNCH_BLACK[i] == k)
            return 16 + (int32_t)i;
    return -1;
}
static uint32_t punch_key_of_fx(uint32_t fx)          /* a pad -> its key (the lit key) */
{
    static const uint8_t K[7] = {0, 2, 4, 6, 7, 9, 11};   /* the white keys of an octave, from F */
    if (fx < 16u)
        return fx / 7u * 12u + K[fx % 7u];
    if (fx < PF_NKEY)
        return PUNCH_BLACK[fx - 16u];
    return PUNCH_BLACK[5u + (uint32_t)clamp(perf.par[PF_LSTUT][0], 0, (int32_t)LST_N - 1)];   /* (the lane's: its key there) */
}
/* (wave 13) a saved lane of waves 6 to 12 (22 pads, another numbering): each span onto the pad it is now, where one is honest
 * (LP -> SWEEP DOWN, HP -> SWEEP UP, KILL DRUMS -> SH+CL (the drum mute that leaves least), KILL BASS -> the voice its knob
 * picked (V1 to start), FLNG -> JET, 1/32 8T 16T -> the lane's repeats at that length, the rest as they were); GATE, DROP and
 * LCUT have none: dropped. Returns how many were dropped */
static uint32_t pev_convert_old(pev_t *ev)
{
    static const int8_t MAP[22] = {PF_S1, PF_S2, PF_S4, PF_S8, PF_S16, PF_LSTUT, PF_REV, PF_HALF, PF_SWDN, PF_SWUP, PF_CRUSH, -1,
                                   PF_STOP, -1, PF_ECHO, PF_VERB, PF_MSHCL, PF_MV1, -1, PF_JET, PF_LSTUT, PF_LSTUT};
    uint32_t i, dropped = 0;
    for (i = 0; i < PEV_N; i++) {
        pev_t *e = &ev[i];
        uint32_t o = (e->fx & 31u) - 1u, kn = e->fx & 0x80u ? ((e->fx >> 5) & 3u) + 1u : 0u;
        int32_t p;
        if (!e->fx)
            continue;
        p = o < 22u ? MAP[o] : -1;
        if (p < 0) {
            e->fx = 0;
            dropped++;
            continue;
        }
        if (p == PF_LSTUT) {                            /* (its length: the knob) */
            e->kv = (int8_t)(o == 5u ? 5 : o == 20u ? 1 : 2);
            kn = 1;
        } else if (o == 17u) {                          /* KILL BASS: the voice its VOICE knob picked */
            if (kn == 1u)
                p = PF_MV1 + clamp(e->kv, 1, 3) - 1;
            kn = 0;
        } else if (o == 8u || o == 9u || o == 16u) {    /* (a filter's knob is not a sweep's: it goes) */
            kn = 0;
        }
        e->fx = (uint8_t)(((uint32_t)p + 1u) | (kn ? ((kn - 1u) << 5 | 0x80u) : 0u));
    }
    return dropped;
}

/* ---- (PHEBUS, Ben 28 Nov 2026: "a selector similar to the drums that you could then add in step by step") the STUTTER lane's
 * moves by pad: what FX > STUT edits (ui_stut.c), on the spans a take records (stl.ev) and an old lane's lit steps */
/* ---- the pads SELECT picks: the 27 on the keys, then PF_LSTUT at each of its lengths ---- */
#define STL_NE (PF_NKEY + LST_N)
static uint32_t ste_pad(uint32_t i) { return i < PF_NKEY ? i : PF_LSTUT; }
static int ste_is(const pev_t *e, uint32_t i)           /* a span is pad i's */
{
    uint32_t p = (e->fx & 31u) - 1u;
    if (!e->fx)
        return 0;
    return i < PF_NKEY ? p == i : p == PF_LSTUT && e->kv == (int8_t)(i - PF_NKEY);
}
static uint32_t ste_of(const pev_t *e)                  /* a span -> its pad here (STL_NE: none) */
{
    uint32_t p = (e->fx & 31u) - 1u;
    if (!e->fx || p >= PF_NPAD)
        return STL_NE;
    return p < PF_NKEY ? p : PF_NKEY + (uint32_t)clamp(e->kv, 0, (int32_t)LST_N - 1);
}
static uint32_t ste_of_code(uint32_t c)                 /* an old lit step's length (stl_code) -> its pad */
{
    static const uint8_t M[6] = {PF_S4, PF_S8, PF_S16, PF_NKEY + 5u, PF_S2, PF_S1};
    return M[c % 6u];
}
/* the knob a move's amount turns, the pad's own as PERFORM names it: AMOUNT where it has one, TAPE STOP its TIME, the sweeps
 * their RANGE (never a LENGTH beside the move's own LEN); -1 none (the replays, the mutes, the lane's repeats: their knob is
 * their length). A recorded move that kept another knob (the one turned while it played) plays it on; its amount edited, the
 * amount takes that knob's place */
static int32_t ste_knob(uint32_t i, const pev_t *e)
{
    static const int8_t K[PF_NKEY] = {-1, -1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,   /* the white keys */
                                      -1, -1, -1, -1, -1, -1, -1, 3, 0, 2, 2};             /* the black row */
    (void)e;
    return i < PF_NKEY ? K[i] : -1;
}

/* ---- the steps of a pad as a mask (bit s: the lane's step s), and back ---- */
static uint32_t stl_L(void) { return stl.len ? stl.len : 16u; }
static uint64_t stl_full(uint32_t L) { return L >= 64u ? ~(uint64_t)0 : ((uint64_t)1 << L) - 1u; }
static int pev_covers(const pev_t *e, uint32_t s)       /* the span plays at the lane's step s */
{
    uint32_t L = stl_L(), ln = e->len < L ? e->len : L;
    return e->fx && e->st < L && s < L && (s + L - e->st) % L < ln;
}
static uint64_t ste_mask(uint32_t i)                    /* the steps pad i's spans cover */
{
    uint32_t L = stl_L(), j, k;
    uint64_t m = 0;
    for (j = 0; j < PEV_N; j++) {
        const pev_t *e = &stl.ev[j];
        if (!ste_is(e, i) || e->st >= L)
            continue;
        for (k = 0; k < e->len && k < L; k++)
            m |= (uint64_t)1 << ((e->st + k) % L);
    }
    return m;
}
static uint64_t ste_lit(uint32_t i)                     /* its old lit steps (a lane saved before the spans) */
{
    uint32_t L = stl_L(), s;
    uint64_t m = 0;
    for (s = 0; s < L; s++)
        if (stl_lit(s) && ste_of_code(stl_code(s)) == i)
            m |= (uint64_t)1 << s;
    return m;
}
static int bit64(uint64_t m, uint32_t s) { return (int)((m >> (s & 63u)) & 1u); }
/* the runs of m, round the lane's end (a run over the loop's seam is one: it plays on through it): *st, *ln; how many */
static uint32_t ste_runs(uint64_t m, uint32_t L, uint8_t *st, uint8_t *ln)
{
    uint32_t z, j, n = 0, prev = 0;
    m &= stl_full(L);
    if (!m)
        return 0;
    if (m == stl_full(L)) {
        st[0] = 0, ln[0] = (uint8_t)L;
        return 1;
    }
    for (z = 0; bit64(m, z); z++)                       /* (a step none covers: the scan starts after it) */
        ;
    for (j = 1; j <= L; j++) {
        uint32_t s = (z + j) % L, b = (uint32_t)bit64(m, s);
        if (b && !prev)
            st[n] = (uint8_t)s, ln[n++] = 1;
        else if (b)
            ln[n - 1u]++;
        prev = b;
    }
    return n;
}
static uint64_t ste_run_at(uint64_t m, uint32_t s)      /* the run of m that step s is in (0: none) */
{
    uint8_t st[32], ln[32];
    uint32_t L = stl_L(), n = ste_runs(m, L, st, ln), r, k;
    uint64_t o = 0;
    for (r = 0; r < n; r++)
        if ((s + L - st[r]) % L < ln[r]) {
            for (k = 0; k < ln[r]; k++)
                o |= (uint64_t)1 << ((st[r] + k) % L);
            break;
        }
    return o;
}
/* pad i's spans become m's runs, each one span (neighbours joined, a gap split), each keeping the knob of the span it began
 * in (else of one it overlaps); 0: not room (LANE FULL), nothing changed */
static int ste_put(uint32_t i, uint64_t m)
{
    uint8_t st[32], ln[32], oi[PEV_N];
    pev_t old[PEV_N];
    uint32_t L = stl_L(), n = ste_runs(m, L, st, ln), nold = 0, nfree = 0, j, r;
    fm1_irq_off();                                      /* (the audio ISR reads them, perf_block, and a take writes them,
                                                         * perf_rec_put: counted and written in one go) */
    for (j = 0; j < PEV_N; j++) {
        if (ste_is(&stl.ev[j], i))
            oi[nold] = (uint8_t)j, old[nold++] = stl.ev[j];
        else if (!stl.ev[j].fx)
            nfree++;
    }
    if (n > nold + nfree) {
        fm1_irq_on();
        return 0;
    }
    for (j = 0; j < nold; j++)
        stl.ev[oi[j]].fx = 0;
    for (r = 0; r < n; r++) {
        pev_t e = {(uint8_t)(ste_pad(i) + 1u), st[r], ln[r], 0};
        const pev_t *o = 0;
        uint32_t q, k;
        if (i >= PF_NKEY) {                             /* (the lane's repeat: its length its knob) */
            e.fx |= 0x80u;
            e.kv = (int8_t)(i - PF_NKEY);
        } else {
            for (j = 0; j < nold && !o; j++)
                if (pev_covers(&old[j], st[r]))
                    o = &old[j];
            for (j = 0; j < nold && !o; j++)
                for (k = 0; k < ln[r] && !o; k++)
                    if (pev_covers(&old[j], (st[r] + k) % L))
                        o = &old[j];
            if (o && (o->fx & 0x80u)) {
                e.fx |= (uint8_t)(o->fx & 0xE0u), e.kv = o->kv;
            } else if (!o && ste_knob(i, 0) >= 0) {     /* (a new move: the amount for new steps, the pad's PERFORM knob now) */
                e.fx |= (uint8_t)((uint32_t)ste_knob(i, 0) << 5 | 0x80u);
                e.kv = perf.par[ste_pad(i)][ste_knob(i, 0)];
            }
        }
        for (q = 0; q < PEV_N && stl.ev[q].fx; q++)
            ;
        stl.ev[q].st = e.st, stl.ev[q].len = e.len, stl.ev[q].kv = e.kv;
        stl.ev[q].fx = e.fx;
    }
    fm1_irq_on();
    return 1;
}
static void stl_put_step(uint32_t s, int32_t code)      /* an old lit step: code < 0 off (bytes: the ISR reads them whole) */
{
    if (code < 0) {
        stl.on[s >> 3] &= (uint8_t)~(1u << (s & 7u));
    } else {                                            /* (its length first, then lit) */
        stl.lc[s >> 2] = (uint8_t)((stl.lc[s >> 2] & ~(3u << 2u * (s & 3u))) | ((uint32_t)code & 3u) << 2u * (s & 3u));
        stl.lx[s >> 3] = (uint8_t)((stl.lx[s >> 3] & ~(1u << (s & 7u))) | ((uint32_t)code >> 2 & 1u) << (s & 7u));
        stl.on[s >> 3] |= (uint8_t)(1u << (s & 7u));
    }
}
static void stl_unlit(uint64_t m)                       /* old lit steps off */
{
    uint32_t s;
    for (s = 0; s < 64u; s++)
        if (bit64(m, s))
            stl_put_step(s, -1);
}
/* an old lit run of pad i that step s is in, or is next to (each side), made one of its spans: the bits it adds */
static uint64_t ste_adopt_near(uint32_t i, uint32_t s, int with_s)
{
    uint32_t L = stl_L();
    uint64_t lm = ste_lit(i), a = 0;
    if (!lm)
        return 0;
    if (with_s)
        a |= ste_run_at(lm, s);
    if (L > 1u) {
        a |= ste_run_at(lm, (s + L - 1u) % L);
        a |= ste_run_at(lm, (s + 1u) % L);
    }
    return a;
}

static int ste_on(uint32_t i, uint32_t s)               /* pad i over step s (an old lit run beside it joins); 0: LANE FULL */
{
    uint64_t a = ste_adopt_near(i, s, 0);
    if (!ste_put(i, ste_mask(i) | a | (uint64_t)1 << s))
        return 0;
    stl_unlit(a);
    return 1;
}
static int ste_off(uint32_t i, uint32_t s)              /* .. off over step s (a move's middle: split); 0: LANE FULL */
{
    uint64_t sm = ste_mask(i);
    if (bit64(ste_lit(i), s))
        stl_put_step(s, -1);
    return !bit64(sm, s) || ste_put(i, sm & ~((uint64_t)1 << s));
}
static int ste_lit_any(void)
{
    uint32_t s;
    for (s = 0; s < stl_L(); s++)
        if (stl_lit(s))
            return 1;
    return 0;
}
static int ste_has(uint32_t i, uint32_t s) { return bit64(ste_mask(i) | ste_lit(i), s); }
static int ste_adopt(uint32_t i, uint32_t s)            /* a knob on an old lit step: its run a span first; 0: LANE FULL */
{
    uint64_t a = bit64(ste_lit(i), s) ? ste_adopt_near(i, s, 1) : 0;
    if (!a)
        return 1;
    if (!ste_put(i, ste_mask(i) | a))
        return 0;
    stl_unlit(a);
    return 1;
}
static pev_t *ste_span_at(uint32_t i, uint32_t s)       /* pad i's span over step s */
{
    uint32_t j;
    for (j = 0; j < PEV_N; j++)
        if (ste_is(&stl.ev[j], i) && pev_covers(&stl.ev[j], s))
            return &stl.ev[j];
    return 0;
}
static int ste_len_turn(uint32_t i, uint32_t s, int32_t d)   /* KNOB 1 with step s held: its move a step longer / shorter
                                                         * (from its first step; on round the lane's end); 0: LANE FULL */
{
    uint32_t L = stl_L(), n, a, k;
    uint64_t sm, run, m;
    uint8_t st[32], ln[32];
    if (!ste_adopt(i, s))
        return 0;
    sm = ste_mask(i), run = ste_run_at(sm, s);
    if (!run)
        return 1;
    ste_runs(run, L, st, ln);
    a = st[0], n = ln[0];
    m = sm & ~run;
    n = (uint32_t)clamp((int32_t)n + (d > 0 ? 1 : -1), 1, (int32_t)L);
    for (k = 0; k < n; k++)
        m |= (uint64_t)1 << ((a + k) % L);
    return ste_put(i, m);
}
/* KNOB 2 with step s held: its move's amount dx further (the knob ste_knob names; stored with the move). -1: the pad has no
 * amount; 0: LANE FULL; 1: done */
static int32_t ste_amt_of(uint32_t i, const pev_t *e)  /* a move's amount now: its own, else the pad's live knob (PERFORM's) */
{
    int32_t k = ste_knob(i, e);
    if (k < 0)
        return 0;
    return e && (e->fx & 0x80u) && (uint32_t)((e->fx >> 5) & 3u) == (uint32_t)k ? e->kv : perf.par[ste_pad(i)][k];
}
static int ste_amt_step(uint32_t i, uint32_t s, int32_t dx)
{
    pev_t *e;
    int32_t k, x;
    const pk_t *kd;
    if (!ste_adopt(i, s))
        return 0;
    if (!(e = ste_span_at(i, s)))
        return 1;
    if ((k = ste_knob(i, e)) < 0)
        return -1;
    kd = &PFD[ste_pad(i)].k[k];
    x = ste_amt_of(i, e) + dx;
    fm1_irq_off();
    e->kv = (int8_t)clamp(x, kd->lo, kd->hi);
    e->fx = (uint8_t)((e->fx & 31u) | (uint32_t)k << 5 | 0x80u);
    fm1_irq_on();
    return 1;
}
static uint32_t pev_count(void)                         /* the moves (spans) in the lane: of PEV_N */
{
    uint32_t i, n = 0;
    for (i = 0; i < PEV_N; i++)
        n += stl.ev[i].fx != 0u;
    return n;
}
/* (HOME's PERFORM zone, ui_op.c) the pad of the first move over step s, + 1; 0: none */
static uint32_t stl_any_at(uint32_t s)
{
    uint32_t j;
    for (j = 0; j < PEV_N; j++)
        if (pev_covers(&stl.ev[j], s) && ste_of(&stl.ev[j]) < STL_NE)
            return ste_of(&stl.ev[j]) + 1u;
    return s < stl.len && stl_lit(s) ? ste_of_code(stl_code(s)) + 1u : 0u;
}
