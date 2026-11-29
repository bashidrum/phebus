/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ELEMENTS' modal bank: Elements' exciters (strike_dsp.c, bow_dsp.c) on DaisySP's modal resonator (Electrosmith,
 * Emilie Gillet; MIT: phys_dsp.c), ported to fixed point. This file holds the bank's slots and render; eng_elem.c is
 * the engine around it. MODEL (stored as before, the values unchanged):
 *   BOUNC   the modal bank (STRC BRIT DAMP POS) hit again and again while the key is held, as by
 *           something bouncing or rattling on it: Elements' "particles" strike (strike_dsp.c, MIT, Emilie
 *           Gillet). LAST is how long the bounces keep going
 *   PICK    the bank plucked by Elements' plectrum: a soft catch, then the pluck as it lets go, the body muted
 *           a little while it touches. GAP is the time between the two
 *   BOW     the bank bowed, Elements' way (bow_dsp.c, MIT, Emilie Gillet): beside the bank each of its first
 *           eight modes runs round a loop the bow's friction feeds, so the body sings for as long as the key is
 *           held, slowly at first, as a real bow takes hold. BOW is the pressure (low: only the bow's hiss),
 *           TONE the colour of that hiss; ACC (and so a harder key) makes the bow rougher, up to 8 times her
 *           noise, and the note speaks sooner for it
 *   BLOW    the bank blown: noise, smeared, and above 2 / 3 of BLOW a pipe with a reed tuned to the note (her
 *           tube) in front of it. TONE is the colour of the breath (her sampled noise is not here: white noise
 *           through her low-pass instead)
 *           Both follow the track's envelope as the bow's / breath's own, and play one note at a time.
 * ACC is the accent at full velocity (brighter, longer, louder strike; velocity scales it), EXC
 * mixes the exciter itself into the output (the mallet / pick). The track's ENV / LFO -> FLT move BRIT.
 *
 * Polyphony 3 per part for BOUNC and PICK (each voice a slot of the part's engine arena, engines.c eng_arena_of), 1
 * for BOW and BLOW. Voice amplitude: the track's ADSR as for every engine. */
#include "phys_dsp.c"

enum { PM_MODAL, PM_STRING, PM_MEMB, PM_SYMP, PM_BOUNCE, PM_PICK, PM_BOW, PM_BLOW, PM_COUNT };
#define PHYS_POLY 3
#define PM_ELEM PM_BOUNCE          /* the first of ELEMENTS' models (the ones before it are gone: the numbers are kept) */
/* the model a track plays */
static uint32_t phys_md(const track_t *t)
{
    uint32_t m = (uint32_t)t->p[P_E0];
    return PM_ELEM + m % (PM_COUNT - PM_ELEM);
}
/* output: model 1.0 -> this (VOICE_FS scale), then a soft knee; per model (a strike of all the modes in
 * phase peaks high but is short) */
static const int32_t PHYS_GAIN[PM_COUNT] = {56000, 48000, 135000, 36000, 56000, 56000, 14000, 40000};   /* (SLOOP 2.5: x2, x4, x1.5, x3: the
                                                                               * level of SLOOP's other engines) */

typedef struct {
    uint8_t model;               /* PM_* the state belongs to */
    union {
        px_modal_t m;
    } u;
} phys_slot_t;


/* per model: STRC .. EXC under their own names (phys_desc; range and default as edit[], 0 = edit[]) */
static const param_desc_t PHYS_D_LAST = {"LAST", F_PCT, 0, 127, 0, 0, 0};
static const param_desc_t PHYS_D_GAP = {"GAP", F_PCT, 0, 127, 0, 0, 0};
static const param_desc_t PHYS_D_BLOW = {"BLOW", F_PCT, 0, 127, 64, 0, 0};
static const param_desc_t PHYS_D_TONE = {"TONE", F_PCT, 0, 127, 64, 0, 0};
static const param_desc_t *const PHYS_DESC[PM_COUNT][8] = {
    [PM_BOUNCE] = {0, 0, 0, 0, 0, 0, &PHYS_D_LAST, 0},
    [PM_PICK] = {0, 0, 0, 0, 0, 0, &PHYS_D_GAP, 0},
    [PM_BOW] = {0, 0, 0, 0, 0, 0, 0, &PHYS_D_TONE},
    [PM_BLOW] = {0, 0, 0, 0, 0, 0, &PHYS_D_BLOW, &PHYS_D_TONE},
};

#define ELEM_OMIN 4u                     /* ELEMENTS' MODEL after BLOW: her Ominous Voice (eng_elem.c, not PHYS's code) */
static uint8_t elx_ready[NPART];         /* the part's arena holds an Ominous Voice set up (eng_elem.c) */
static int elem_omin(const track_t *t) { return t->p[P_E0] == (int16_t)ELEM_OMIN; }
static const param_desc_t *omin_desc(uint32_t k);
static const param_desc_t *elem_desc(const track_t *t, uint32_t k)
{
    if (elem_omin(t))
        return omin_desc(k);
    return k < 8u ? PHYS_DESC[phys_md(t)][k] : 0;
}

/* the slots live in the part's engine arena (engines.c), in one of two layouts over the same bytes: BOUNC and PICK
 * three slots (a modal bank each), BOW and BLOW one voice, its bank in the first bytes and its delay memory
 * (px_bow_t / px_blow_t) in all the rest. A switch of layout starts the part's notes over, as a MODEL change under a
 * note always did. */
#define PHYS_SLOT_SMALL ((sizeof(phys_slot_t) + 7u) & ~7u)
#define PHYS_SOLO_AT PHYS_SLOT_SMALL
#define PHYS_SOLO_N (sizeof(px_bow_t) > sizeof(px_blow_t) ? sizeof(px_bow_t) : sizeof(px_blow_t))
#define PHYS_ARENA (3u * PHYS_SLOT_SMALL > PHYS_SOLO_AT + PHYS_SOLO_N ? 3u * PHYS_SLOT_SMALL : PHYS_SOLO_AT + PHYS_SOLO_N)
#define PHYS_SOLO(S) ((void *)((uint8_t *)(S) + PHYS_SOLO_AT))
static uint8_t phys_lay[NPART];          /* 1 + the layout the slots are in (0 three slots, 1 solo), 0 = none yet */
static uint32_t phys_layout(uint32_t md)
{
    return md == PM_BOW || md == PM_BLOW ? 1u : 0u;
}
static uint32_t phys_poly_md(uint32_t md)
{
    return phys_layout(md) ? 1u : 3u;
}
static uint32_t elem_poly(const track_t *t) { return elem_omin(t) ? 1u : phys_poly_md(phys_md(t)); }
/* (3.0.5) md: the model the caller read once and plays (the UI may write another meanwhile while CPU1 plays the part:
 * read again here, a BOW / BLOW render took a small layout's second slot and wrote its delay memory past the arena) */
static phys_slot_t *phys_slot_of(track_t *t, voice_t *v, uint32_t md)
{
    uint32_t i, p, big, k, sz;
    uint8_t *a;
    if (t < &trk[0] || t >= &trk[NPART])
        return 0;
    p = (uint32_t)(t - trk);
    i = (uint32_t)(v - t->v);
    big = phys_layout(md);
    if (i >= phys_poly_md(md))
        return 0;
    a = (uint8_t *)eng_arena_of(t, ENGI_ELEM);
    if (!a)
        return 0;                                        /* (a part whose arena is too small: silent) */
    elx_ready[p] = 0;                                    /* (the slots overwrite an Ominous Voice) */
    sz = PHYS_SLOT_SMALL;                                /* (solo: the one slot at the start) */
    if (phys_lay[p] != big + 1u) {                       /* the other layout: every slot starts over */
        for (k = 0; k < phys_poly_md(md); k++)
            ((phys_slot_t *)(a + k * sz))->model = 0xFF;
        phys_lay[p] = (uint8_t)(big + 1u);
    }
    return (phys_slot_t *)(a + i * sz);
}

/* a clean state for model md (only its own part of the union: a small slot holds no more) */
static void phys_reset(phys_slot_t *S, uint32_t md, uint32_t seed)
{
    uint32_t i, *w = (uint32_t *)&S->u;
    uint32_t n = sizeof(px_modal_t);
    for (i = 0; i < n / 4u; i++)
        w[i] = 0;
    if (md == PM_BOW || md == PM_BLOW) {                 /* (solo: the slot is the arena's start) */
        w = (uint32_t *)PHYS_SOLO(S);
        n = md == PM_BOW ? sizeof(px_bow_t) : sizeof(px_blow_t);
        for (i = 0; i < n / 4u; i++)
            w[i] = 0;
    }
    S->model = (uint8_t)md;
    seed |= 1u;
    switch (md) {
    case PM_BOW:
        ((px_bow_t *)PHYS_SOLO(S))->fl.rng = seed;
        break;
    case PM_BLOW:
        ((px_blow_t *)PHYS_SOLO(S))->rng = seed;
        break;
    default:
        S->u.m.rng = seed;
        S->u.m.bn.rng = seed;                            /* (BOUNC: its own generator, as hers) */
        break;
    }
}

static void phys_note_on_e(track_t *t, voice_t *v)
{
    uint32_t md = phys_md(t);
    phys_slot_t *S = phys_slot_of(t, v, md);
    if (!S)
        return;
    if ((!v->env && !v->env_out) || S->model != md)     /* a fresh voice (not a retrigger): from rest */
        phys_reset(S, md, rng());
    if (md == PM_BOUNCE || md == PM_PICK)               /* (BOW, BLOW: nothing strikes: the envelope is the bow, the breath) */
        S->u.m.trig = 1;                                 /* a retrigger strikes the ringing body again */
}

static void phys_render_e(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t md = phys_md(t), i, f0 = m->inc;
    phys_slot_t *S = phys_slot_of(t, v, md);
    int32_t y[CTL], ax[CTL];
    union { px_modal_blk_t m; } bk;                      /* (3.0.5) the block's numbers, one place for every model: each
                                                        * case's own was 1.5 KB of CPU1's 4 KB stack (bow: near its end) */
    int32_t strc = p[P_E1] * 516, brit = clamp(p[P_E2] * 516, 0, 65536);   /* (wave 4: ENV, LFO > FLT: the voice filter) */   /* Q16 0..1 */
    int32_t damp = p[P_E3] * 516, pos = p[P_E4], exc = p[P_E7] * 258;   /* exc Q15 */
    int32_t acc = clamp(p[P_E5] * v->vel * 4, 0, 65536);   /* ACC at full velocity, Q16 */
    int32_t g = PHYS_GAIN[md];
    if (!S)
        return;
    if (n > CTL)
        n = CTL;
    if (S->model != md)                                  /* MODEL changed under a sounding note */
        phys_reset(S, md, rng());
    PC_T0();
    switch (md) {
    case PM_BOUNCE:
    case PM_PICK: {                                      /* the modal bank under Elements' strikes; LAST / GAP */
        px_modal_blk_t *const B = &bk.m;
        px_modal_t *M = &S->u.m;
        M->gen = md == PM_BOUNCE ? PX_GEN_BOUNCE : PX_GEN_PICK;
        M->gate = v->gate;
        M->par = p[P_E6] * 516;
        px_modal_block(B, M, f0, strc, brit, clamp(damp - (md == PM_PICK ? M->pk.damp >> 3 : 0), 0, 65536), acc, pos * 129, 0, 0);
        PC_MARK(PC_SETUP);
        px_modal_run(B, M, y, ax, n);
        PC_MARK(PC_BANK);
        break;
    }
    case PM_BOW: {                                       /* BOW: the pressure (never none: the model always sounds), */
        px_modal_blk_t *const B = &bk.m;                                /* TONE: her bow timbre, darker on a dark body as hers */
        px_modal_t *M = &S->u.m;
        int32_t lv = 16384 + p[P_E6] * 387, v = px_m(m->envq15 * 2, lv, 16);
        px_bow_t *W = (px_bow_t *)PHYS_SOLO(S);
        M->gen = PX_GEN_BOW;
#if PHYS_HALF                                              /* (3.0.4: at 22.05 kHz, then up: phys_dsp.c) */
        {
            int32_t yh[CTL / 2 + 1];
            uint32_t h = px_up2_need(W->uhas, n), f2 = f0 > 0x7FFFFFFFu ? 0xFFFFFFFFu : f0 << 1;
            px_modal_block(B, M, f2, strc, brit, clamp(damp - px_m(px_m(65536 - v, lv, 16), 4096, 16), 0, 65536), acc, pos * 129, 0, 1);
            PC_MARK(PC_SETUP);
            px_bow_run(B, M, W, v, px_m(p[P_E7] * 516, 26214 + px_m(brit, 39322, 16), 16), acc, yh, ax, h, 1);
            PC_SYNC();
            px_up2(W->uh, &W->uc, &W->uhas, yh, y, n);
            PC_MARK(PC_UP);
        }
#else
        px_modal_block(B, M, f0, strc, brit, clamp(damp - px_m(px_m(65536 - v, lv, 16), 4096, 16), 0, 65536), acc, pos * 129, 0, 0);
        px_bow_run(B, M, W, v, px_m(p[P_E7] * 516, 26214 + px_m(brit, 39322, 16), 16), acc, y, ax, n, 0);
#endif
        exc = 0;
        break;
    }
    case PM_BLOW: {
        px_modal_blk_t *const B = &bk.m;
        px_modal_t *M = &S->u.m;
        px_blow_t *W = (px_blow_t *)PHYS_SOLO(S);
        M->gen = PX_GEN_BLOW;
#if PHYS_HALF                                              /* (3.0.4: at 22.05 kHz, then up: phys_dsp.c) */
        {
            int32_t yh[CTL / 2 + 1];
            uint32_t h = px_up2_need(W->uhas, n), f2 = f0 > 0x7FFFFFFFu ? 0xFFFFFFFFu : f0 << 1;
            px_modal_block(B, M, f2, strc, brit, damp, acc, pos * 129, 0, 1);
            PC_MARK(PC_SETUP);
            px_blow_run(B, M, W, f2, 16384 + p[P_E6] * 387, p[P_E7] * 516, damp, m->envq15 * 2, acc, yh, ax, h, 1);
            PC_SYNC();
            px_up2(W->uh, &W->uc, &W->uhas, yh, y, n);
            PC_MARK(PC_UP);
        }
#else
        px_modal_block(B, M, f0, strc, brit, damp, acc, pos * 129, 0, 0);
        px_blow_run(B, M, W, f0, 16384 + p[P_E6] * 387, p[P_E7] * 516, damp, m->envq15 * 2, acc, y, ax, n, 0);
#endif
        exc = 0;
        break;
    }
    default:
        break;
    }
    PC_SYNC();
    for (i = 0; i < n; i++) {
        int32_t s = px_m(y[i] + px_m(ax[i], exc, 15), g, 20), a = s < 0 ? -s : s;
        if (a > 24000) {                                 /* soft knee: only peaks saturate */
            a = 24000 + (softclip(clamp(a - 24000, 0, 1 << 20) * 2) >> 1);
            s = s < 0 ? -a : a;
        }
        out[i] += voice_amp(s, m, i) << 1;
    }
    PC_MARK(PC_OUT_E);
}
