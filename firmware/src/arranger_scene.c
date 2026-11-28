/* SPDX-License-Identifier: GPL-3.0-only */
/* The sections A..D (SAVE held + keys 1..8): which are stored, applying one, edits that stick. */
static uint32_t arrangement_ready(void)
{
    uint32_t i, ready = 0;
    for (i = 0; i < 4u; i++)
        if (proj_ok(PSLOT(i))) ready |= 1u << i;
    return ready;
}

/* edits stick (2026-10-28, Ariel: erased hits came back each time the chain came round): the section playing (live_sec)
 * takes what was changed while it played, as a SAVE + 5..8 would: in the main loop a moment after the panel was last
 * touched, mid-bar (project.c section_keep_ui; at the section change it cost 0.6 ms on the downbeat, measured on the
 * FM-1). sec_kept tells the main loop to write it to flash when quiet.
 * (3.0.5, GitHub issue #3: the next pattern built after SAVE + 5..8 went into the part just stored, so storing it
 * made the two equal) Not the part just stored (sec_fresh) until a part is picked again (SAVE + 1..4) */
static volatile uint8_t sec_kept;
static void chain_keep(proj_core_t *c);                 /* (28 Nov 2026, CHAIN, below) */
static uint32_t prof_keep_max, prof_apply_max;
/* main loop: while a section plays, what was changed in it goes into it 0.3 s after the panel was last touched
 * (input_ms), in a bar's 2nd or 3rd beat (a section changes on a bar: never mid-copy) */
static void section_keep_ui(uint32_t now, uint32_t input_ms)
{
    static uint32_t kept_ms;
    int32_t s = live_sec;
    uint32_t b = clk_beat & 3u, pt0 = PROF_NOW(), was;
    if (!song.playing || s < 0 || s > 3 || s == sec_fresh || input_ms == kept_ms || now - input_ms <= 300u ||
        (b != 1u && b != 2u) || !proj_ok(PSLOT(s)))
        return;
    kept_ms = input_ms;
    was = PSLOT(s)->sum;
    if (song.g[G_CHAIN]) {                              /* (28 Nov 2026) CHAIN: its steps only (the sounds are the chain's) */
        chain_keep(PSLOT(s));
        PSLOT(s)->sum = proj_sum(PSLOT(s));
    } else {
        proj_capture_core(PSLOT(s));
    }
    if (PSLOT(s)->sum != was)
        sec_kept |= (uint8_t)(1u << s);
    if (PROF_NOW() - pt0 > prof_keep_max)
        prof_keep_max = PROF_NOW() - pt0;
}  /* (console `prof`: a section change's two halves, the worst, ticks) */
/* a live section (seq.c live_block), at an audio-block boundary on the bar. The tempo and the global FX stay
 * (only the drum level and reverb come from it). */
static void arrangement_apply(uint32_t scene)
{
    uint32_t k, pt1 = PROF_NOW();
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        seq_release(t);
        trk_all_off(t);
        t->nheld = t->arp_phys = t->arp_note = t->rh_n = t->rskip_n = 0;
        t->rskip_lanes = 0;
    }
    proj_apply(PSLOT(scene), 0);
    if (PROF_NOW() - pt1 > prof_apply_max)
        prof_apply_max = PROF_NOW() - pt1;
    live_sec = (int8_t)(scene & 3u);                /* (what it keeps, what HOME shows) */
    sync_reload = 1;
    ui.force = 1;
}

/* ---- (28 Nov 2026) CHAIN, SEQ > A-D's KNOB 4 (OFF by default; the project keeps it): the patterns A > B > C > D played in a row
 * as one piece, each for its own length (its longest voice's, the drums' too, in whole bars), round again after the last. A
 * pattern not stored is skipped. A change plays as a section asked for does (on the bar, every track from its step 0), but
 * the sounds stay as they are (each pattern's steps, locks, lengths and STUTTER lane come in, not its sounds: a sound edited
 * carries on into the next), the pattern left keeps its steps first (a take recorded into it is not lost) and a recording
 * goes on into the next. It goes on from a stored pattern playing (live_sec): picked, loaded or stored */
static int chain_stored(uint32_t s) { return PSLOT(s)->magic == PROJ_MAGIC && PSLOT(s)->size == sizeof(proj_core_t); }
static uint32_t chain_bars(void)                       /* the section playing's length in bars (its longest track) */
{
    uint32_t k, q = 0;
    for (k = 0; k < NTRK; k++) {                        /* (in 24ths of a beat: every DIV a whole number of them) */
        uint32_t d = (uint32_t)trk[k].p[P_SDIV] % NDIV_STEP, n;
        n = trk_len(&trk[k]) * (d < NDIV_SHORT ? 24u / DIV_DEN[d] : 24u * DIV_BEATS[(d - NDIV_SHORT) % 3u]);
        q = n > q ? n : q;
    }
    q = (q + 95u) / 96u;
    return q ? q : 1u;
}
static int32_t chain_next(uint32_t s)                  /* the next stored pattern after s (s itself: the only one) */
{
    uint32_t i;
    for (i = 1; i <= 4u; i++)
        if (chain_stored((s + i) & 3u))
            return (int32_t)((s + i) & 3u);
    return -1;
}
static int32_t chain_due(void)                         /* (seq.c live_block, at a new bar) the pattern to go on to, or -1 */
{
    uint32_t bar = clk_beat >> 2, l;
    int32_t n;
    if (!song.g[G_CHAIN] || live_sec < 0 || live_sec > 3 || !bar)
        return -1;
    l = chain_bars();
    if (bar % l)
        return -1;
    n = chain_next((uint32_t)live_sec);
    return n == live_sec ? -1 : n;
}
/* the steps playing back into section c (its sum not made): each track's steps, nudges, conditions, locks and STEPS DIV SWING
 * GATE, the drum pattern, the STUTTER lane; its sounds and globals as stored (CHAIN: the sounds are the ones playing, not a
 * pattern's). A core older than the drum effects: whole (proj_capture_raw), as it was always kept */
static void chain_keep(proj_core_t *c)
{
    uint32_t i, k;
    if (c->rsv[0] < PROJ_DSEND_V) {
        proj_capture_raw(c);
        return;
    }
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        int16_t *pp = k == TRK_DRUM ? c->d.p : c->t[k].p;
        for (i = P_SLEN; i <= P_SGATE; i++)
            pp[i] = t->p[i];
        if (k == TRK_DRUM) {
            memcpy(c->d.lock, t->lock, sizeof c->d.lock);
            c->d.pat = dpat;
        } else {
            proj_syn_t *d = &c->t[k];
            memcpy(d->step, t->step, sizeof d->step);
            for (i = 0; i < NSTEP; i++)
                d->mf[i] = (uint8_t)(((uint32_t)t->micro[i] & 63u) | (((uint32_t)t->fill[i / 4u] >> (2u * (i % 4u))) & 3u) << 6);
            memcpy(d->lock, t->lock, sizeof d->lock);
        }
    }
    memcpy(c->perf.on, stl.on, sizeof c->perf.on);
    memcpy(c->perf.lc, stl.lc, sizeof c->perf.lc);
    memcpy(c->perf.lx, stl.lx, sizeof c->perf.lx);
    c->perf.len = stl.len;
    c->perf.act = stl.act;
    memcpy(c->perf.fx, stl.ev, sizeof c->perf.fx);
    c->perf.rsv[0] = PEV_V13;
}
static void chain_go(uint32_t s)                       /* (ISR, or IRQ off) from the section playing onto s, the sounds kept */
{
    const proj_core_t *p = PSLOT(s & 3u);
    uint32_t k;
    if (live_sec >= 0 && live_sec <= 3 && chain_stored((uint32_t)live_sec)) {
        chain_keep(PSLOT(live_sec));                   /* the one left keeps its steps as they are now (its sum: the main
                                                         * loop) */
        sec_kept |= (uint8_t)(1u << live_sec);
    }
    if (undo.trk <= NTRK)
        undo.valid = 0;                                 /* (the steps' undo was the pattern left's) */
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        const int16_t *pp = k == TRK_DRUM ? p->d.p : p->t[k].p;
        uint32_t i;
        seq_release(t);
        locks_restore(t);                               /* (a lock in force: the sound's own value back first) */
        t->lk_n = 0;
        for (i = P_SLEN; i <= P_SGATE; i++)            /* the pattern's own: STEPS, DIV, SWING, GATE */
            t->p[i] = (int16_t)clamp(pp[i], TP[i].min, TP[i].max);
        if (k == TRK_DRUM) {
            memcpy(&dpat, &p->d.pat, sizeof dpat);
            pat_fix(&dpat);
            proj_locks_in(t, p->d.lock, 0);
        } else {
            proj_steps_in(t, &p->t[k]);
            proj_locks_in(t, p->t[k].lock, t->eng_req);   /* (on the sound playing: a lock of another engine's knob
                                                         * acts on this one's, inside its range) */
        }
    }
    proj_lane_in(p);
    perf.pchg = 1;                                      /* (the steps held on screen: theirs no more) */
    drum_rt_clear();
    live_sec = (int8_t)(s & 3u);
    sync_reload = 1;
    ui.force = 1;
}
static int chain_take(uint32_t s)                      /* (seq.c live_block) CHAIN on, from a pattern: onto s, the sounds kept */
{
    if (!song.g[G_CHAIN] || live_sec < 0 || PSLOT(s & 3u)->rsv[0] < PROJ_DSEND_V)   /* (a core older than the drum
                                                         * effects: a whole section's change, as CHAIN off) */
        return 0;
    chain_go(s);
    return 1;
}
