/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the project formats (firmware/src/project.c, -DPROJ_HOST part). Format 8 ("FUN8": the drum trigs) is
 * written: its round trip, its checks, and format 7 ("FUN7") converted into it. Format 7 is read as stored (and real
 * format 7 files saved by the simulator load); the older formats 1 to 6 are no longer read: refused. Run by
 * tests/run_tests.sh (needs build/gen). */
#define main hostsim_main
#include <stddef.h>
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
#include "../firmware/src/project.c"
#define ST_BIG_MAX_HOST (2u * 4096u - 256u)              /* (storage.c ST_BIG_MAX) */
static project_t q2v8_tmp;
static uint32_t dstep_mask(const dstep_t *s) { return (uint32_t)s->on[0] | (uint32_t)s->on[1] << 8; }   /* (format 7's) */

static int check(const char *what, int ok)
{
    printf("%-66s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

/* format 7's writers (the firmware only reads format 7 now) */
static void pt_set(proj_trk_t *t, uint32_t id, int32_t v)
{
    if (id < PROJ_NC6)
        t->p[id] = (int16_t)v;
    else if (id < P_E0)
        t->x[id - PROJ_NC6] = (uint8_t)clamp(v, 0, 255);
    else
        t->e[(id - P_E0) & 7u] = (int16_t)v;
}
static void pt_set_mf(proj_trk_t *t, uint32_t i, int32_t micro, uint32_t fill)
{
    t->mf[i] = (uint8_t)(((uint32_t)micro & 63u) | (fill & 3u) << 6);
}
static void dstep_set(dstep_t *s, uint32_t l, uint32_t lvl, uint32_t rat)   /* lane on, with its level and ratchet */
{
    uint32_t sh = (l & 3u) * 2u, b = (l >> 2) & 3u;
    s->on[(l >> 3) & 1u] |= (uint8_t)(1u << (l & 7u));
    s->lvl[b] = (uint8_t)((s->lvl[b] & ~(3u << sh)) | (lvl & 3u) << sh);
    s->rat[b] = (uint8_t)((s->rat[b] & ~(3u << sh)) | (rat & 3u) << sh);
}

int main(void)
{
    static project_v7_t q, q2;
    static union {
        project_v7_t v7;
        uint8_t b[3840];
    } buf;
    uint32_t i, t;
    int bad = 0, ok;

    bad += check("layout: P_CHORD, P_TFLT, P_STRUM, P_VLEAD, then the ten of 2.6 just before P_E0 (63), P_COUNT_V8 = 71; wave 4's after P_E7",
                 P_CHORD + 1 == P_TFLT && P_TFLT + 1 == P_STRUM && P_STRUM + 1 == P_VLEAD && P_VLEAD + 1 == P_ITYPE &&
                 P_LPOL + 1 == P_E0 && P_E0 == 63 && P_COUNT_V8 == 71 && P_FCUT == P_E7 + 1 && P_COUNT <= PROJ_NP &&
                 P_SLDEPTH + 1 == P_CHORD);
    bad += check("format 7 as stored: 3840 bytes; format 8: a core 5744, a whole project 6768 (a big flash object: 7936)",
                 sizeof(project_v7_t) == 3840u && sizeof(proj_core_t) == 5744u && sizeof(project_t) == 6768u &&
                 sizeof(project_t) <= ST_BIG_MAX_HOST);
    {   /* every 2.6 parameter's range fits its byte */
        uint32_t k, fits = 1;
        for (k = P_ITYPE; k < P_E0; k++) fits &= TP[k].min >= 0 && TP[k].max <= 255;
        bad += check("format 7: the 2.6 parameters fit a byte each (0..255)", fits);
    }

    /* a plain format 7 project: every parameter at its default, no step, every lock free */
    memset(&q, 0, sizeof q);
    q.magic = PROJ_MAGIC_V7, q.size = sizeof q;
    for (i = 0; i < PROJ_NG; i++)
        q.g[i] = GP[i].def;
    q.sel = 1;
    for (t = 0; t < NTRK; t++) {
        uint32_t k;
        for (k = 0; k < P_COUNT_V8; k++)
            pt_set(&q.t[t], k, k >= P_E0 ? 0 : TP[k].def);
        for (k = 0; k < NLOCK; k++)
            q.t[t].lock[k].step = LOCK_FREE;
        for (k = 0; k < NSTEP && t != TRK_DRUM; k++)
            q.t[t].step[k].time = ST_REST;
        q.t[t].engine = t != TRK_DRUM ? ENGI_JUNO : 0;
    }

    /* a FUN6 round trip: stored as is (nudges, locks, the 2.6 parameters, an engine added since: 8) */
    q.t[1].engine = 8;
    q.t[0].step[3].lvl = 0x9C;
    q.t[0].step[3].rat = 0x27;
    dstep_set(&q.t[TRK_DRUM].dstep[5], 13, LV_GHOST, 2);
    pt_set_mf(&q.t[0], 3, -32, FC_FILL);
    pt_set_mf(&q.t[0], 4, 31, FC_NOFILL);
    pt_set_mf(&q.t[TRK_DRUM], 9, -7, 0);
    q.t[0].lock[0].step = 3, q.t[0].lock[0].param = P_E0, q.t[0].lock[0].val = 2;
    q.t[0].lock[1].step = 3, q.t[0].lock[1].param = P_DIST, q.t[0].lock[1].val = 100;
    q.t[2].lock[23].step = 63, q.t[2].lock[23].param = P_LEVEL, q.t[2].lock[23].val = 50;
    q.t[2].p[P_TFLT] = -30;                        /* a track FILTER (2.4) */
    pt_set(&q.t[1], P_ITYPE, 4), pt_set(&q.t[1], P_IMIX, 90), pt_set(&q.t[TRK_DRUM], P_ITYPE, 2);
    pt_set(&q.t[0], P_LSYNC, 5), pt_set(&q.t[0], P_ESYNC, 1), pt_set(&q.t[0], P_FTYPE, 2);
    q.sum = proj_sum_v7(&q);
    memcpy(&buf, &q, sizeof q);
    bad += check("FUN7 -> FUN7: as stored (levels, ratchets, lanes, nudges, locks, fill conditions, INSERT, SYNC, engine 8)",
                 proj_import_v7(&q2, &buf, (int)sizeof q) && !memcmp(&q, &q2, sizeof q) && q2.t[1].engine == 8 &&
                 pt_micro(&q2.t[0], 3) == -32 && pt_fill(&q2.t[0], 3) == FC_FILL && pt_micro(&q2.t[0], 4) == 31 &&
                 q2.t[0].lock[1].val == 100 && q2.t[2].lock[23].step == 63 && q2.t[2].p[P_TFLT] == -30 &&
                 pt_get(&q2.t[1], P_ITYPE) == 4 && pt_get(&q2.t[1], P_IMIX) == 90 && pt_get(&q2.t[TRK_DRUM], P_ITYPE) == 2 &&
                 pt_get(&q2.t[0], P_LSYNC) == 5 && pt_get(&q2.t[0], P_ESYNC) == 1 && pt_get(&q2.t[0], P_FTYPE) == 2);

    /* damaged; the formats before 7 are no longer read (a "FUN6" image, 3816 bytes, its sum good: refused) */
    q2 = q;
    q2.t[2].mf[5] ^= 1;
    memcpy(&buf, &q2, sizeof q2);
    bad += check("FUN7 with a bad checksum: refused", !proj_import_v7(&q2, &buf, (int)sizeof q));
    memcpy(&buf, &q, sizeof q);
    bad += check("FUN7 with a wrong length: refused", !proj_import_v7(&q2, &buf, (int)sizeof q - 2));
    memcpy(&buf, &q, 3812u);
    buf.v7.magic = 0x46554E36u;                        /* "FUN6" */
    buf.v7.size = 3816u;
    {
        uint32_t s6 = proj_hash(&buf, 3812u);
        memcpy(buf.b + 3812u, &s6, 4u);
    }
    bad += check("FUN6 (and older): no longer read", !proj_import_v7(&q2, &buf, 3816));

    /* ---- format 8 (PHEBUS wave 2) */
    {   /* capture / apply: the working project round trip; the drum track's pattern: every sound's trigs at their velocities,
         * their extras (nudge, condition and its chance, retrig), their sounds' locks; the drum track's own locks; each
         * sound's sends, the STUTTER lane; the synth tracks as before (nudges, locks, conditions: CHNC kept now) */
        static project_t a, b;
        int lk;
        dtx_t *x;
        host_tracks_init();
        for (t = 0; t < NTRK; t++)
            trk[t].p[P_SLEN] = (int16_t)(5 + t);
        trk[1].step[2].n = 2, trk[1].step[2].note[0] = 60, trk[1].step[2].note[1] = 64, trk[1].step[2].time = ST_NOTE;
        trk[1].step[2].lvl = 0x0D;
        trk[1].micro[2] = -20;
        lock_set(&trk[1], 2, P_ED_FLT, -30);
        lock_set(&trk[1], 2, P_E1, 5);
        step_fill_set(&trk[1], 2, FC_FILL);
        step_fill_set(&trk[1], 7, FC_CHANCE);
        trk[2].p[P_ITYPE] = 7, trk[2].p[P_IA] = 11, trk[2].p[P_IMIX] = 77, TDRUM->p[P_ITYPE] = 4;   /* 2.6 */
        trk[0].p[P_LSYNC] = 6, trk[0].p[P_LTRIG] = 1, trk[0].p[P_LPOL] = 1, trk[0].p[P_ESYNC] = 1, trk[0].p[P_FTYPE] = 1;
        song.g[G_DUST] = 33;
        song.g[G_DRDLY] = 77;
        kit_set((uint32_t)(12));
        dt_set(9, 4, 72);                              /* a hat at 72 on step 10, nudged +12, CHNC 33 %, retrig 1/32 */
        x = dt_x_make(9, 4);
        x->micro = 12, x->cond = FC_CHANCE, x->prob = 33, x->rrate = 13, x->rlen = 24, x->rfade = -100;
        dt_set(9, 0, 127);                             /* a kick at 127 on the same step, plain */
        dt_set(63, 15, 1);                             /* a cowbell at 1 on step 64 */
        dt_lk_set(9, 4, DSP_CUT, 30);                  /* the hat's cutoff and fine (signed) on step 10 */
        dt_lk_set(9, 4, DSP_FINE, (uint8_t)(int8_t)-20);
        lock_set(TDRUM, 9, P_DIST, 64);                /* the drum track's own (its bus) */
        sl_send_set(3, 0, 11), sl_send_set(3, 1, 6);
        memset(&stl, 0, sizeof stl);
        stl.len = 32, stl.act = 0, stl.on[1] = 0x81, stl.lc[3] = 0xE4, stl.lx[1] = 0x01;
        proj_capture(&a);
        bad += check("format 8: captured: \"FUN8\", the core's size and sum good, the ext the kit's 16 slots (wave 12), then zero",
                     a.c.magic == 0x46554E38u && a.c.size == 5744u && proj_ok(&a.c) && ((pkit_t *)a.x.kit)->magic == PK_MAGIC &&
                     a.x.kit[sizeof(pkit_t)] == 0 && a.x.kit[1023] == 0);
        host_tracks_init();
        memset(&stl, 0, sizeof stl);
        song.g[G_DRDLY] = 0;
        proj_kit_take((const uint8_t *)&a, (int)sizeof a, &a.c);
        proj_apply(&a.c, 1);
        lk = dt_lk(9, 4, DSP_FINE);
        ok = song.g[G_DRDLY] == 0 && sl_send(3, 0) == 11u && sl_send(3, 1) == 6u && trk[2].p[P_SLEN] == 7 && trk[1].step[2].n == 2 && trk[1].step[2].lvl == 0x0D &&
             song.g[G_DUST] == 33 && trk[1].micro[2] == -20 && trk[1].micro[3] == 0 &&
             lock_find(&trk[1], 2, P_ED_FLT, 0) >= 0 && trk[1].lock[lock_find(&trk[1], 2, P_ED_FLT, 0)].val == -30 &&
             lock_find(&trk[1], 2, P_E1, 0) >= 0 && step_fill(&trk[1], 2) == FC_FILL && step_fill(&trk[1], 7) == FC_CHANCE &&
             step_fill(&trk[1], 3) == FC_NORM && trk[2].p[P_ITYPE] == 7 && trk[2].p[P_IA] == 11 && trk[2].p[P_IMIX] == 77 &&
             TDRUM->p[P_ITYPE] == 4 && trk[0].p[P_LSYNC] == 6 && trk[0].p[P_LTRIG] == 1 && trk[0].p[P_LPOL] == 1 &&
             trk[0].p[P_ESYNC] == 1 && trk[0].p[P_FTYPE] == 1;
        bad += check("format 8: the synth tracks and globals round trip (nudges, locks, conditions with CHNC, 2.6 parameters; the drum DLY: 0, the kit-wide sends gone, a sound's own kept)", ok);
        ok = TDRUM->p[P_E0] == 12 && pkit.base == 12u && dt_vel(9, 4) == 72u && dt_vel(9, 0) == 127u && dt_vel(63, 15) == 1u && dt_mask(10) == 0u &&
             dt_x(9, 4) >= 0 && dt_x(9, 0) < 0 && dpat.x[dt_x(9, 4)].micro == 12 && dpat.x[dt_x(9, 4)].cond == FC_CHANCE &&
             dpat.x[dt_x(9, 4)].prob == 33 && dpat.x[dt_x(9, 4)].rrate == 13 && dpat.x[dt_x(9, 4)].rlen == 24 &&
             dpat.x[dt_x(9, 4)].rfade == -100 && dt_lk(9, 4, DSP_CUT) >= 0 && dpat.lk[dt_lk(9, 4, DSP_CUT)].val == 30 &&
             lk >= 0 && (int8_t)dpat.lk[lk].val == -20 && dt_lk(9, 0, DSP_CUT) < 0 && lock_find(TDRUM, 9, P_DIST, 0) >= 0 &&
             !TDRUM->micro[9] && !step_fill(TDRUM, 9) && sl_send(3, 0) == 11u && sl_send(3, 1) == 6u &&
             stl.len == 32 && !stl.act && stl.on[1] == 0x81 && stl.lc[3] == 0xE4 && stl.lx[1] == 0x01;
        bad += check("format 8: the drum pattern round trips: velocities, extras (nudge, CHNC 33 %, retrig 1/32 x1.5 curve -100), "
                     "the sound's locks (signed too), the bus lock, the kit, the sends, the STUTTER lane", ok);
        proj_capture(&a);                              /* (as a load leaves it: every value in its range) */
        memset(&dpat, 0, sizeof dpat);
        proj_kit_take((const uint8_t *)&a, (int)sizeof a, &a.c);
        proj_apply(&a.c, 1);
        proj_capture(&b);
        bad += check("format 8: loaded and saved again: the same bytes", !memcmp(&a, &b, sizeof a));
        b = a;
        b.c.d.pat.vel[9][4] ^= 1u;
        bad += check("format 8: a changed byte breaks the sum (refused)", !proj_import(&q2v8_tmp.c, &b, (int)sizeof b, PROJ_V7_TMP));
        q2v8_tmp.c.magic = 0;
        bad += check("format 8: a slot (the core alone, 5744 bytes) and a whole project (6768) both load (its core); 0 bytes: none",
                     proj_import(&q2v8_tmp.c, &a.c, (int)sizeof a.c, PROJ_V7_TMP) && !memcmp(&q2v8_tmp.c, &a.c, sizeof a.c) &&
                     (memset(&q2v8_tmp, 0, sizeof q2v8_tmp), proj_import(&q2v8_tmp.c, &a, (int)sizeof a, PROJ_V7_TMP)) &&
                     !memcmp(&q2v8_tmp.c, &a.c, sizeof a.c) && !proj_import(&q2v8_tmp.c, &a, 0, PROJ_V7_TMP) &&
                     !proj_import(&q2v8_tmp.c, &a, (int)sizeof a - 2, PROJ_V7_TMP));
        b = a;
        bad += check("format 8: checked where it is (the core imported onto itself)", proj_import(&b.c, &b, (int)sizeof b, PROJ_V7_TMP) &&
                     !memcmp(&b, &a, sizeof a));
        a.c.d.pat.vel[9][4] = 0;                       /* the hat gone, its extras and locks left behind */
        a.c.d.pat.lk[100].step = 3, a.c.d.pat.lk[100].lane = 0, a.c.d.pat.lk[100].param = 200;   /* no such parameter */
        a.c.d.pat.vel[3][0] = 200;                     /* a velocity past 127 */
        a.c.d.pat.x[60].step = 3, a.c.d.pat.x[60].lane = 0, a.c.d.pat.x[60].prob = 0, a.c.d.pat.x[60].micro = 90;
        a.c.d.pat.x[60].rrate = 99, a.c.d.pat.x[60].cond = 7;
        a.c.sum = proj_sum(&a.c);
        proj_apply(&a.c, 1);
        x = dt_x(3, 0) >= 0 ? &dpat.x[dt_x(3, 0)] : 0;
        bad += check("format 8: apply checks the pattern: extras and locks of a trig gone freed, a parameter past the list "
                     "freed, a velocity masked, a chance, nudge, rate and condition put back in range",
                     dt_x(9, 4) < 0 && dt_lk(9, 4, DSP_CUT) < 0 && dt_lk(3, 0, 200) < 0 && dt_vel(3, 0) == (200u & 127u) &&
                     x && x->prob == 1 && x->micro == MICRO_MAX && x->rrate == 0 && x->cond == 3u);
        memset(&stl, 0, sizeof stl);
        stl.len = 16, stl.act = 1;
    }
    {   /* format 7 (KARMA, PHEBUS before wave 2) -> format 8. The drum steps' lanes become trigs at their levels' velocities
         * (ghost 42, soft 72, normal 100, hard 127); a step's nudge and condition go to every trig on it (CHNC: its chance
         * 50 %); a ratchet becomes a retrig of one step at the rate nearest (1/16 steps: x2 1/32, x3 1/48, x4 1/64); the
         * drum track's locks stay its own; each sound's sends and the STUTTER lane move out of the drum track's unused
         * bytes into their places (those bytes: the defaults); the CLOUD's and TEXTURE's bytes are ignored */
        static project_v7_t v;
        static project_t c8;
        proj_trk_t *d = &v.t[TRK_DRUM];
        uint32_t k;
        memset(&v, 0, sizeof v);
        v.magic = PROJ_MAGIC_V7, v.size = sizeof v;
        for (i = 0; i < PROJ_NG; i++)
            v.g[i] = GP[i].def;
        v.g[G_BPM] = 128, v.g[G_DRCH] = (int16_t)(101 | 27 << 7);
        v.sel = 3, v.drdly = 40, v.rsv[0] = 0x40u | 0x80u, v.cloud[6] = 0x81u;
        for (t = 0; t < NTRK; t++) {
            for (k = 0; k < P_COUNT; k++)
                pt_set(&v.t[t], k, k >= P_E0 ? 0 : TP[k].def);
            for (k = 0; k < NLOCK; k++)
                v.t[t].lock[k].step = LOCK_FREE;
            for (k = 0; k < NSTEP && t < NPART; k++)
                v.t[t].step[k].time = ST_REST;
            v.t[t].engine = t < NPART ? ENGI_JUNO : 0;
        }
        v.t[0].step[1].n = 1, v.t[0].step[1].note[0] = 48, v.t[0].step[1].time = ST_NOTE;
        pt_set_mf(&v.t[0], 1, -5, 3);                 /* a synth step's CHNC (3): kept */
        pt_set(d, P_SDIV, 2);                          /* the drum track on 1/16 */
        pt_set(d, P_E0, 7);                            /* the kit */
        dstep_set(&d->dstep[0], 0, LV_HARD, 0);
        dstep_set(&d->dstep[0], 4, LV_GHOST, 1);       /* x2 */
        dstep_set(&d->dstep[2], 2, LV_SOFT, 2);        /* x3 */
        dstep_set(&d->dstep[4], 2, LV_NORM, 3);        /* x4 */
        dstep_set(&d->dstep[6], 3, LV_NORM, 0);
        dstep_set(&d->dstep[6], 5, LV_NORM, 0);
        pt_set_mf(d, 6, -9, FC_NOFILL);                /* both trigs of step 7: nudge -9, NO FILL */
        pt_set_mf(d, 8, 4, 3);                         /* step 9: CHNC, but no trig there */
        dstep_set(&d->dstep[10], 7, LV_NORM, 0);
        pt_set_mf(d, 10, 0, 3);                        /* step 11's rim: CHNC */
        d->lock[0].step = 6, d->lock[0].param = P_DIST, d->lock[0].val = 99;   /* the drum track's own lock */
        d->e[1] = 0x7F;                                /* sound 0's sends: reverb 15, delay 7 */
        d->engine = 0x53u;                             /* the STUTTER lane, as format 7 kept it */
        d->preset = (uint8_t)(31u | 64u | 128u);
        d->p[P_LRATE] = 0x1B2C, d->p[P_GLMODE] = 0x0102, d->p[P_ATK] = 0x0500;
        v.sum = proj_sum_v7(&v);
        ok = proj_import(&c8.c, &v, (int)sizeof v, PROJ_V7_TMP) && proj_ok(&c8.c) && c8.c.magic == PROJ_MAGIC;
        bad += check("FUN7 -> FUN8: converted, a valid format 8 project", ok);
        ok = c8.c.g[G_BPM] == 128 && c8.c.sel == 3 && c8.c.drdly == 40 && c8.c.d.p[P_E0] == 7 && c8.c.d.p[P_SDIV] == 2 &&
             c8.c.t[0].step[1].note[0] == 48 && (c8.c.t[0].mf[1] >> 6) == FC_CHANCE && c8.c.t[0].engine == ENGI_JUNO;
        bad += check("FUN7 -> FUN8: globals, selection, drum DLY, the kit, the synth steps (a CHNC step kept)", ok);
        {
            const dpat_t *P = &c8.c.d.pat;
            int ok2 = P->vel[0][0] == 127 && P->vel[0][4] == 42 && P->vel[2][2] == 72 && P->vel[4][2] == 100 &&
                      P->vel[6][3] == 100 && P->vel[6][5] == 100 && P->vel[10][7] == 100 && P->vel[8][0] == 0;
            uint32_t found = 0;
            for (k = 0; k < DT_NX; k++) {
                const dtx_t *e = &P->x[k];
                if (e->step == DT_FREE)
                    continue;
                found++;
                if (e->step == 0 && e->lane == 4) ok2 &= e->rrate == 13 && e->rlen == 16 && !e->micro && !e->cond;   /* 1/32 */
                else if (e->step == 2 && e->lane == 2) ok2 &= e->rrate == 15;                                        /* 1/48 */
                else if (e->step == 4 && e->lane == 2) ok2 &= e->rrate == 16;                                        /* 1/64 */
                else if (e->step == 6) ok2 &= e->micro == -9 && e->cond == FC_NOFILL && !e->rrate;
                else if (e->step == 10 && e->lane == 7) ok2 &= e->cond == FC_CHANCE && e->prob == 50 && !e->micro;
                else ok2 = 0;
            }
            if (!ok2 || found != 6u)
                for (k = 0; k < DT_NX; k++)
                    if (P->x[k].step != DT_FREE)
                        printf("  x %u: step %u lane %u cond %u prob %u micro %d rate %u len %u\n", k, P->x[k].step, P->x[k].lane,
                               P->x[k].cond, P->x[k].prob, P->x[k].micro, P->x[k].rrate, P->x[k].rlen);
            bad += check("FUN7 -> FUN8: drum lanes -> trigs at their levels' velocities; ratchets x2 x3 x4 -> retrigs 1/32 "
                         "1/48 1/64 of a step; a step's nudge and condition on each of its trigs, CHNC at 50 %", ok2 && found == 6u);
        }
        ok = c8.c.d.lock[0].step == 6 && c8.c.d.lock[0].param == P_DIST && c8.c.d.lock[0].val == 99 &&
             c8.c.d.dsend[0] == (15u | 7u << 4) && c8.c.d.dsend[1] == 0 &&
             c8.c.perf.len == 32 && c8.c.perf.act == 1 && c8.c.perf.lc[0] == 0x2C && c8.c.perf.lc[1] == 0x1B &&
             c8.c.perf.on[0] == 0x02 && c8.c.perf.on[1] == 0x01 && c8.c.perf.lx[1] == 0x05 &&
             c8.c.d.p[P_LRATE] == TP[P_LRATE].def && c8.c.d.p[P_GLMODE] == TP[P_GLMODE].def &&
             c8.c.d.p[P_ATK] == TP[P_ATK].def && c8.c.d.p[P_E1] == 0 && c8.x.kit[0] == 0;
        bad += check("FUN7 -> FUN8: the drum track's own lock kept, the sends and the STUTTER lane moved, their old bytes "
                     "back to the defaults", ok);
        host_tracks_init();
        song.g[G_DRCH] = 9;
        proj_apply(&c8.c, 1);
        bad += check("FUN7 -> FUN8 applied: the trigs play from dpat, nothing in the drum track's own steps; the drum channel "
                     "not taken from TEXTURE's bytes", dt_vel(0, 0) == 127u && dt_x(6, 3) >= 0 && song.g[G_DRCH] == 9 &&
                     !TDRUM->micro[6] && !step_fill(TDRUM, 6) && stl.len == 32);
        for (k = 0; k < NSTEP; k++) {                  /* 64 steps of 16 nudged sounds: more trigs with extras than fit */
            uint32_t l;
            for (l = 0; l < DRUM_LANES; l++)
                dstep_set(&d->dstep[k], l, LV_NORM, 0);
            pt_set_mf(d, k, 3, FC_NORM);
        }
        v.sum = proj_sum_v7(&v);
        ok = proj_import(&c8.c, &v, (int)sizeof v, PROJ_V7_TMP);
        {
            uint32_t l, trigs = 0, xs = 0;
            for (k = 0; k < NSTEP; k++) for (l = 0; l < DRUM_LANES; l++) trigs += c8.c.d.pat.vel[k][l] != 0;
            for (k = 0; k < DT_NX; k++) xs += c8.c.d.pat.x[k].step != DT_FREE;
            bad += check("FUN7 -> FUN8: more nudged trigs than the 64 extras: every trig kept, 64 nudges, the rest on the grid "
                         "(counted)", ok && trigs == 1024u && xs == DT_NX && proj_v7_lost == 1024u - DT_NX);
        }
        d->engine = 0;                                 /* (KARMA wrote it: no lane) */
        v.sum = proj_sum_v7(&v);
        ok = proj_import(&c8.c, &v, (int)sizeof v, PROJ_V7_TMP) && c8.c.perf.len == 16 && c8.c.perf.act == 1 && !c8.c.perf.on[0];
        d->engine = 0x53u, d->preset &= 0x7Fu;         /* (a PHEBUS lane saved before 1/2 and 1/1: no 3rd bits) */
        v.sum = proj_sum_v7(&v);
        ok &= proj_import(&c8.c, &v, (int)sizeof v, PROJ_V7_TMP) && !c8.c.perf.lx[1] && c8.c.perf.on[1] == 0x01;
        bad += check("FUN7 -> FUN8: no lane in it: an empty one, 16 steps, ON; a lane from before 1/2 and 1/1: no 3rd bits", ok);
        host_tracks_init();
    }
    {   /* real projects saved by the simulator before wave 2 (format 7 files): each loads, every drum hit a trig at its
         * level's velocity, the synth steps as stored */
        static const char *const F[3] = {"tests/op_build_pattern.fm1p", "tests/op_tour_pattern.fm1p", "tests/op_v3_pattern.fm1p"};
        static uint8_t raw[8192];
        static project_t r8;
        uint32_t f, k, l, okf = 1, hits = 0;
        for (f = 0; f < 3u; f++) {
            FILE *pf = fopen(F[f], "rb");
            const project_v7_t *o = (const project_v7_t *)raw;
            int n = pf ? (int)fread(raw, 1, sizeof raw, pf) : 0;
            if (pf)
                fclose(pf);
            if (n != (int)sizeof(project_v7_t) || !proj_ok_v7(o) || !proj_import(&r8.c, raw, n, PROJ_V7_TMP)) {
                okf = 0;
                continue;
            }
            for (k = 0; k < NSTEP; k++) {
                for (l = 0; l < DRUM_LANES; l++) {
                    uint32_t on = dstep_has(&o->t[TRK_DRUM].dstep[k], l);
                    okf &= on ? r8.c.d.pat.vel[k][l] == lvl_vel(dstep_lvl(&o->t[TRK_DRUM].dstep[k], l), 100) : !r8.c.d.pat.vel[k][l];
                    hits += on;
                }
                okf &= !memcmp(&r8.c.t[0].step[k], &o->t[0].step[k], sizeof(step_t)) &&
                       !memcmp(&r8.c.t[2].step[k], &o->t[2].step[k], sizeof(step_t));
            }
            okf &= r8.c.g[G_BPM] == o->g[G_BPM] && r8.c.d.p[P_E0] == pt_get(&o->t[TRK_DRUM], P_E0);
        }
        printf("  (the three format 7 files: %u drum hits)\n", hits);
        bad += check("FUN7 -> FUN8: the simulator's saved patterns (3 files) load: drum hits as trigs, synth steps, tempo, kit",
                     okf && hits > 0u);
    }
    bad += check("2.6 SAVE > PROJECT > ERASE: an object of no bytes is no project (an empty slot, older SLOOP too)",
                 !proj_import(&q2v8_tmp.c, &q, 0, PROJ_V7_TMP) && !proj_import_v7(&q2, &q, 0));
    /* PHEBUS (21 Nov, Ben: "Dot + save on stop"): autosave_due(stop, stop_quiet, quiet, idle ms, ms since the last save) */
    bad += check("save on stop: 0.3 s after STOP, silent, 5 s since the last save: saved",
                 autosave_due(1, 1, 1, AUTOSAVE_STOP_IDLE, AUTOSAVE_STOP_GAP) == 1);
    bad += check("save on stop: not while a voice sounds, nor under a tail, nor with a hand on the panel",
                 !autosave_due(1, 1, 0, 9999, 99999) && !autosave_due(1, 0, 1, 1000, 6000) &&
                 !autosave_due(1, 1, 1, AUTOSAVE_STOP_IDLE - 1u, 99999));
    bad += check("save on stop: at most every 5 s (flash wear); else waits",
                 !autosave_due(1, 1, 1, 1000, AUTOSAVE_STOP_GAP - 1u));
    bad += check("no stop: as before, 2.5 s untouched and 20 s apart (a tail does not block it)",
                 !autosave_due(0, 1, 1, 1000, 99999) && !autosave_due(0, 1, 1, 9999, AUTOSAVE_GAP - 1u) &&
                 autosave_due(0, 0, 1, AUTOSAVE_IDLE, AUTOSAVE_GAP) && autosave_due(1, 0, 1, AUTOSAVE_IDLE, AUTOSAVE_GAP));
    {   /* PHEBUS wave 4: the voice filter, its envelope, OCT and TUNE (P_FCUT ..., in format 8's room) and the Type round
         * trip; a core of wave 3 (rsv[0] 0, those ids zero) is mapped onto the voice filter as it sounded */
        static project_t w;
        static const int16_t V[11] = {33, 99, 64, 12, 1, 5, 66, 20, 44, -2, 37};
        uint32_t k, ok = 1;
        int l;
        host_tracks_init();
        for (k = 0; k < 11u; k++)
            trk[0].p[P_FCUT + k] = V[k];
        trk[0].p[P_FTYPE] = VF_BP, trk[0].p[P_ED_FLT] = -20;
        vtype_switch(&trk[2], 4);                       /* (FOLD: PLAITS on track 3) */
        vtype_switch(&trk[1], 0);                       /* (ACID on track 2: every Type on every track) */
        lock_set(&trk[0], 3, P_FCUT, 10);
        lock_set(&trk[0], 3, P_TUNE, -50);
        proj_capture(&w);
        ok &= w.c.rsv[0] >= PROJ_VOICE_V && proj_ok(&w.c);   /* (wave 5: PROJ_FX_V) */
        host_tracks_init();
        proj_apply(&w.c, 1);
        for (k = 0; k < 11u; k++)
            ok &= trk[0].p[P_FCUT + k] == V[k];
        ok &= trk[0].p[P_FTYPE] == VF_BP && trk[0].p[P_ED_FLT] == -20 && trk[2].eng_req == ENGI_PRISM && vtype_of(&trk[2]) == 4u &&
              trk[1].eng_req == ENGI_ACID;
        l = lock_find(&trk[0], 3, P_FCUT, 0);
        ok &= l >= 0 && trk[0].lock[l].val == 10;
        l = lock_find(&trk[0], 3, P_TUNE, 0);
        ok &= l >= 0 && trk[0].lock[l].val == -50;
        bad += check("wave 4: the voice filter, its envelope, OCT, TUNE, their locks and each track's Type through a project", ok);
        /* a wave 3 core: ACID with its own filter values, a CUT lock; the new ids zero as wave 3 left them */
        w.c.rsv[0] = 0;
        w.c.t[0].engine = ENGI_ACID;
        w.c.t[0].p[P_E1] = 40, w.c.t[0].p[P_E2] = 100, w.c.t[0].p[P_E3] = 80, w.c.t[0].p[P_E4] = 50, w.c.t[0].p[P_E6] = 30;
        for (k = P_COUNT_V8; k < PROJ_NP; k++)
            w.c.t[0].p[k] = 0;
        w.c.t[0].p[P_FTYPE] = 0, w.c.t[0].p[P_ED_FLT] = 0, w.c.t[0].p[P_TFLT] = 0;
        for (k = 0; k < NLOCK; k++)
            w.c.t[0].lock[k].step = LOCK_FREE;
        w.c.t[0].lock[0].step = 2, w.c.t[0].lock[0].param = P_E1, w.c.t[0].lock[0].val = 70;
        w.c.t[2].p[P_TFLT] = 32;                        /* (the old track FILT: a DJ high-pass on PLAITS) */
        w.c.sum = proj_sum(&w.c);
        host_tracks_init();
        proj_apply(&w.c, 1);
        l = lock_find(&trk[0], 2, P_FCUT, 0);
        ok = trk[0].p[P_FCUT] == 40 && trk[0].p[P_FRES] == 100 && trk[0].p[P_FLINK] == 1 && trk[0].p[P_FDRV] == 30 &&
             !trk[0].p[P_FSUS] && trk[0].p[P_ED_FLT] > 0 && trk[0].p[P_FTYPE] == VF_LP24 && l >= 0 && trk[0].lock[l].val == 70 &&
             lock_find(&trk[0], 2, P_E1, 0) < 0 && trk[2].p[P_FTYPE] == VF_HP && !trk[2].p[P_TFLT] && trk[2].p[P_FCUT] > 0;
        bad += check("a core of wave 3: ACID's CUT RES ENVMOD DECAY DRV onto the voice filter (OWN), its CUT lock a CUTOFF lock; "
                     "the old FILT HP onto the voice filter's HP", ok);
    }
    printf("%s\n", bad ? "PROJECT FORMAT TEST FAILED" : "project format test passed");
    return bad != 0;
}
