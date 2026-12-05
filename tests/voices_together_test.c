/* SPDX-License-Identifier: GPL-3.0-only */
/* Every voice plays what it is told when they all play together (Ben, 29 Nov 2026: "if I mute all other voices, voice 1
 * plays chords fine. With the other voices unmuted, it plays one note only ... When the drums are playing alone, they have
 * snares. When I add the bassline, the snares drop"). The power-on sounds (voice 1 INIT JUNO chords, voice 2 the INIT ACID
 * bass, voice 3 INIT JUNO, dry; the 606 kit), a 4-note chord a beat on voice 1, an 8th-note bass line on voice 2, a lead
 * on voice 3 and a beat with snares, open hats and a clap, for 4 bars:
 *   chords   every block a chord is held, all its notes sound (none taken by the voice budget)
 *   bass     every bass step's note sounds on voice 2
 *   drums    every trig starts a drum voice (as many starts as trigs), and each snare sounding just after its hit
 *   budget   no voice given up (voice_kills 0)
 * alone and together, with FOLLOW on voices 2 and 3 too. (On the FM-1 the overload guard, audio.c / voice.c shed_voice,
 * can still thin a chord when a block takes too long: that is the processor's limit, not tested here.)
 *   rest     the effect buses at rest (fx.c fx_buses: each bus with nothing sent and its lines silent) give exactly the
 *            output of the buses run in full, before, during and after a throw; they come to rest in a dry project, and
 *            again after an ECHO and VERB throw (the tails die out to exact silence); each bus rests by itself (the chorus
 *            and reverb with only the delay sent to)
 *   iso      ISO with one band works out only that band's filters (the others' cleared); a band pressed later fades in
 *            from rest, no jump
 *   guard    under overload (voice.c shed_voice) PERFORM's ISO, then PHASER, are thinned first (a crossfade of 256 samples
 *            to their thinner forms, their wet share whole), with no chord note, drum voice or drum cap touched while one
 *            is left; then the drums and notes as before; ~1 s calm gives one back whole, PHASER first; a pad let go and
 *            pressed again is whole
 *   heard    ISO MID and PHASER pressed with the guard asked for more every half, and (two cores) with CPU1 stopping a
 *            second in: thinned, and in every quarter second the render differs from the same with their AMOUNT at 0 by
 *            at least -12 dB of the dry mix
 *   cpu1     PERFORM's colour effects over the beat, the render's hash printed: built with KARMA_DUAL_CORE and
 *            tests/dualcore_host.h (the right side on CPU1) it must be the one-core build's (tests/run_tests.sh)
 * Exit status: the number of failed checks. */
#include <stdint.h>
#include <sys/mman.h>
#define main hostsim_main
#include "hostsim.c"
#undef main
static int fails;
static void check(int ok, const char *what)
{
    printf("voices together: %-96s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}
static const uint8_t CH[4][4] = {{60, 64, 67, 71}, {57, 60, 64, 67}, {62, 65, 69, 72}, {55, 59, 62, 65}};
static void dry(track_t *t)
{
    uint32_t k;
    for (k = 0; k < NXSLOT; k++)
        xs_defaults(t->p, k, XT_OFF);
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
}
/* the power-on sounds (ui.c trk_def_sound) and the parts asked for: bit 0 chords, 1 bass, 2 lead, 3 drums */
static void setup(uint32_t parts, int follow)
{
    uint32_t i, k;
    host_tracks_init();
    song.g[G_BPM] = 120;
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_SLEN] = 16;
    host_preset(&trk[0], ENGI_JUNO, JUNO_INIT);
    host_preset(&trk[1], ENGI_ACID, ACID_INIT);
    host_preset(&trk[2], ENGI_JUNO, JUNO_INIT);
    for (i = 0; i < NPART; i++)
        dry(&trk[i]);
    trk[0].p[P_VOICE] = trk[2].p[P_VOICE] = V_POLY;
    trk[1].p[P_VOICE] = V_MONO, trk[1].p[P_TRANS] = -12;
    trk[1].p[P_FCUT] = 100, trk[1].p[P_FRES] = 0, trk[1].p[P_ED_FLT] = 0, trk[1].p[P_FDRV] = 0;
    if (parts & 1u) {
        for (i = 0; i < 16u; i += 4u) {
            step_t *s = &trk[0].step[i];
            s->time = ST_NOTE, s->n = 4, s->vel = 100;
            for (k = 0; k < 4u; k++)
                s->note[k] = CH[i / 4u][k];
            trk[0].step[i + 1u].time = trk[0].step[i + 2u].time = ST_TIE;
        }
        trk[0].seq_active = 1;
    }
    if (parts & 2u) {
        for (i = 0; i < 16u; i += 2u) {
            step_t *s = &trk[1].step[i];
            s->time = ST_NOTE, s->n = 1, s->vel = 100, s->note[0] = (uint8_t)(36u + (i % 8u ? 7u : 0u));
        }
        trk[1].seq_active = 1;
    }
    if (parts & 4u) {
        for (i = 1; i < 16u; i += 4u) {
            step_t *s = &trk[2].step[i];
            s->time = ST_NOTE, s->n = 1, s->vel = 90, s->note[0] = (uint8_t)(72u + i % 5u);
        }
        trk[2].seq_active = 1;
    }
    if (parts & 8u) {
        for (i = 0; i < 16u; i++) {
            if (i % 4u == 0u)
                dpat.vel[i][0] = 110;                   /* kick */
            if (i == 4u || i == 12u)
                dpat.vel[i][2] = 110;                   /* snare */
            if (i % 2u == 0u)
                dpat.vel[i][4] = 90;                    /* closed hat */
            if (i % 8u == 6u)
                dpat.vel[i][5] = 90;                    /* open hat */
            if (i == 12u)
                dpat.vel[i][3] = 100;                   /* clap */
        }
        TDRUM->seq_active = 1;
    }
    if (follow)
        kx[1][KX_FOLLOW] = kx[2][KX_FOLLOW] = 1;
}
static uint32_t drum_trigs_per_bar(void)
{
    uint32_t i, l, n = 0;
    for (i = 0; i < 16u; i++)
        for (l = 0; l < DRUM_LANES; l++)
            n += dpat.vel[i][l] != 0u;
    return n;
}
static void play(uint32_t parts, int follow, const char *name)
{
    static int32_t o[2u * CTL];
    char w[160];
    uint32_t bars = 4u, nb = 4u * 60u * FS / 120u / CTL * bars, b, i;
    uint32_t want = 0, got = 0, bass_want = 0, bass_got = 0, snare_want = 0, snare_got = 0, kills0, age0;
    setup(parts, follow);
    kills0 = voice_kills;
    age0 = drums.age;
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        uint32_t step = (uint32_t)((uint64_t)b * CTL * 4u * 120u / (60u * FS)) % 16u, into;
        mix_block(o, CTL);
        into = (uint32_t)((uint64_t)b * CTL * 4u * 120u % (60u * FS));
        if (trk[0].seq_n) {
            uint32_t g = 0;
            for (i = 0; i < NVOICE; i++)
                g += trk[0].v[i].active && trk[0].v[i].gate && trk[0].v[i].stage != 4u;
            want += trk[0].seq_n;
            got += g < trk[0].seq_n ? g : trk[0].seq_n;
        }
        if ((parts & 2u) && step % 2u == 0u && into > 60u * FS / 4u && into < 60u * FS / 2u) {   /* (inside its step) */
            bass_want++;
            bass_got += trk[1].v[0].active && trk[1].v[0].gate && trk[1].v[0].stage != 4u;
        }
        if ((parts & 8u) && (step == 4u || step == 12u) && into >= 2u * CTL * 4u * 120u && into < 3u * CTL * 4u * 120u) {
            snare_want++;
            for (i = 0; i < NDRUM; i++)
                if (drums.v[i].active && drums.v[i].note == 38u) {
                    snare_got++;
                    break;
                }
        }
    }
    transport_req = 2;
    mix_block(o, CTL);
    mix_block(o, CTL);
    if (parts & 1u) {
        snprintf(w, sizeof w, "%s: chord notes sounding %u of %u (block by block)", name, got, want);
        check(want > 0u && got == want, w);
    }
    if (parts & 2u) {
        snprintf(w, sizeof w, "%s: bass notes sounding %u of %u", name, bass_got, bass_want);
        check(bass_want > 0u && bass_got == bass_want, w);
    }
    if (parts & 8u) {
        uint32_t starts = drums.age - age0, trigs = drum_trigs_per_bar() * bars;
        snprintf(w, sizeof w, "%s: drum voices started %u for %u trigs; snares sounding %u of %u", name, starts, trigs,
                 snare_got, snare_want);
        check(starts == trigs && snare_want > 0u && snare_got == snare_want, w);
    }
    snprintf(w, sizeof w, "%s: no voice given up (%u)", name, voice_kills - kills0);
    check(voice_kills == kills0, w);
}

/* ---- rest: the same output with the buses forced to run in full every block (fx_rest_off)
 * scene 0: a dry project, an ECHO and VERB throw at 5 s: all three rest, run through the throw, rest again after it
 * scene 1: voice 2 sends to the delay all along, a VERB throw at 5 s, voice 3 sends to the chorus from 9 to 10 s: the chorus
 *          and the reverb rest while the delay runs, the reverb runs for the throw and rests again after it, the chorus
 *          wakes for its send and rests again (rest_blocks: bit 0 all three rested in scene 0's dry start, bit 1 rested
 *          again after its throw; scene 1: bit 2 the chorus and reverb rested with the delay running, bit 3 the reverb
 *          rested again after the throw, bit 4 the chorus ran for its send and rested again after it) */
static uint64_t rest_render_(int force, int scene, uint32_t *rest_blocks)
{
    static int32_t o[2u * CTL];
    uint64_t h = 1469598103934665603ull;
    uint32_t nb = 16u * FS / CTL, b, i, all = 0, after = 0, split = 0, rev_after = 0, cho_ran = 0, cho_after = 0;
    setup(15u, 0);
    *rest_blocks = 0;
    fx_rest_off = (uint8_t)force;
    if (scene)
        trk[1].p[P_DLY] = 40;
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        uint32_t t = b * CTL / FS;
        if (scene) {
            perf.lat = t == 5u ? PFB(PF_VERB) : 0u;     /* a throw at 5 s, after the reverb came to rest */
            trk[2].p[P_CHOR] = t == 9u ? 60 : 0;
        } else
            perf.lat = t == 5u ? PFB(PF_VERB) | PFB(PF_ECHO) : 0u;   /* a throw at 5 s, after the buses came to rest */
        mix_block(o, CTL);
        if (force && fx_rest_mask)
            all |= 0x80000000u;                         /* (forced, yet a bus rested) */
        all += !scene && t < 5u && fx_rest_mask == 7u;
        after += !scene && t >= 6u && fx_rest_mask == 7u;
        split += scene && t < 5u && fx_rest_mask == 5u;
        rev_after += scene && t >= 8u && (fx_rest_mask & 4u) && !(fx_rest_mask & 2u);
        cho_ran += scene && t == 9u && !(fx_rest_mask & 1u);
        cho_after += scene && t >= 11u && (fx_rest_mask & 1u);
        for (i = 0; i < 2u * CTL; i++)
            h = (h ^ (uint32_t)o[i]) * 1099511628211ull;
    }
    transport_req = 2;
    mix_block(o, CTL);
    mix_block(o, CTL);
    fx_rest_off = 0;
    *rest_blocks = (all >> 31) ? 0x80000000u
                               : (all > 0u) | (after > 0u) << 1 | (split > 0u) << 2 | (rev_after > 0u) << 3 |
                                     (cho_ran > 0u && cho_after > 0u) << 4;
    return h;
}

/* ---- iso: ISO MID alone, then LOW pressed too */
static void t_iso(void)
{
    static int32_t o[2u * CTL];
    uint32_t b, nb = 2u * FS / CTL, k, unused_zero = 1, peak0 = 0, peak1 = 0, used_live = 0;
    setup(11u, 0);
    memset(&pxs, 0, sizeof pxs);
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        perf.lat = PFB(PF_ISOM) | (b >= nb / 2u ? PFB(PF_ISOL) : 0u);
        mix_block(o, CTL);
        for (k = 0; k < 2u * CTL; k++) {
            uint32_t a = (uint32_t)abs(o[k]);
            if (b < nb / 2u)
                peak0 = a > peak0 ? a : peak0;
            else if (b < nb / 2u + 8u)
                peak1 = a > peak1 ? a : peak1;
        }
        if (b > 8u && b < nb / 2u) {
            for (k = 0; k < 2u; k++)
                unused_zero &= pxs.c[0].iso[1][k] == 0.0f && pxs.c[1].iso[6][k] == 0.0f && pxs.c[0].iso[5][k] == 0.0f;
            used_live |= pxs.c[0].iso[4][0] != 0.0f;
        }
    }
    transport_req = 2;
    mix_block(o, CTL);
    mix_block(o, CTL);
    perf.lat = 0;
    check(unused_zero && used_live, "iso: ISO MID alone runs the middle band's filters only (LOW's and HIGH's left at rest)");
    check(peak1 <= peak0 + peak0 / 2u, "iso: LOW pressed later fades in from rest, no jump");
}

/* ---- guard: shed_voice as audio.c asks it, with ISO, PHASER and VOWEL held over drums, bass and chords */
static uint32_t chord_sounding(void)
{
    uint32_t i, g = 0;
    for (i = 0; i < NVOICE; i++)
        g += trk[0].v[i].active && trk[0].v[i].gate && trk[0].v[i].stage != 4u;
    return g;
}
static void t_guard(void)
{
    static int32_t o[2u * CTL];
    uint32_t b, kills0, cap0, ok_first = 1, ok_order = 1, ok_gradual = 1, ok_back = 1, ok_notes = 1, ok_whole = 1, h, nb;
    float xf_prev;
    setup(11u, 0);
    perf.lat = PFB(PF_ISOM) | PFB(PF_PHASER) | PFB(PF_VOWEL);
    transport_req = 1;
    for (b = 0; b < 200u; b++)
        mix_block(o, CTL);
    kills0 = voice_kills, cap0 = drum_cap;
    shed_voice(0);                                      /* a light request: ISO first */
    ok_order &= px_thin == 1u;
    xf_prev = pxs.xf[0];
    for (b = nb = 0; b < 12u; b++) {                    /* ~9 ms: it crossfades over 256 samples, never in one step */
        if (b < 4u)
            shed_voice(0);                              /* (light requests meanwhile wait for it) */
        mix_block(o, CTL);
        ok_gradual &= pxs.xf[0] - xf_prev <= (float)CTL / 256.0f;
        nb += pxs.xf[0] != xf_prev;
        xf_prev = pxs.xf[0];
    }
    ok_gradual &= pxs.xf[0] == 1.0f && nb == 256u / CTL && px_thin == 1u;
    ok_whole &= punch.pg[PP_ISO] == 32767 && punch.pg[PP_PHASER] == 32767 && punch.pg[PP_VOWEL] == 32767;
    shed_voice(0);                                      /* the next: PHASER */
    ok_order &= px_thin == 3u;
    for (b = 0; b < 12u; b++)
        mix_block(o, CTL);
    ok_order &= pxs.xf[1] == 1.0f;
    ok_whole &= punch.pg[PP_ISO] == 32767 && punch.pg[PP_PHASER] == 32767 && punch.pg[PP_VOWEL] == 32767;
    ok_first &= voice_kills == kills0 && drum_cap == cap0 && chord_sounding() == trk[0].seq_n;
    for (b = 0; b < 3u; b++)                            /* nothing left to thin: the later stages, as before */
        shed_voice(1), mix_block(o, CTL);
    ok_notes &= voice_kills > kills0 && px_thin == 3u;
    ok_whole &= punch.pg[PP_ISO] == 32767 && punch.pg[PP_PHASER] == 32767 && punch.pg[PP_VOWEL] == 32767;
    for (h = 0; h < PX_THIN_CALM - 1u; h++)             /* ~1 s calm: one back whole, PHASER first */
        perf_calm_half(0);
    ok_back &= px_thin == 3u;
    perf_calm_half(0);
    ok_back &= px_thin == 1u;
    for (b = 0; b < 12u; b++)
        mix_block(o, CTL);
    ok_back &= pxs.xf[1] == 0.0f;
    for (h = 0; h < PX_THIN_CALM; h++)                  /* another second: ISO */
        perf_calm_half(0);
    ok_back &= px_thin == 0u;
    for (b = 0; b < 12u; b++)
        mix_block(o, CTL);
    ok_back &= pxs.xf[0] == 0.0f;
    shed_voice(0);                                      /* thinned again, then let go ... */
    for (b = 0; b < 12u; b++)
        mix_block(o, CTL);
    ok_back &= px_thin == 1u && pxs.xf[0] == 1.0f;
    perf.lat = PFB(PF_PHASER) | PFB(PF_VOWEL);
    for (b = 0; b < 4u; b++)
        mix_block(o, CTL);
    ok_back &= px_thin == 0u && pxs.xf[0] == 0.0f;     /* ... faded out: pressed again, whole */
    transport_req = 2;
    mix_block(o, CTL);
    mix_block(o, CTL);
    perf.lat = 0;
    for (b = 0; b < 8u; b++)                            /* (all faded out: nothing thin for the next test) */
        mix_block(o, CTL);
    ok_back &= px_thin == 0u;
    check(ok_order, "guard: ISO thinned first, then PHASER, one a request");
    check(ok_gradual, "guard: a crossfade of 256 samples to the thinner form (no step), light requests wait for it");
    check(ok_whole, "guard: the pads' wet share stays whole (thinned, never eased out)");
    check(ok_first, "guard: while one was left to thin, no chord note, drum voice or drum cap given up");
    check(ok_notes, "guard: with both thin, the later stages as before");
    check(ok_back, "guard: ~1 s calm gives one back whole, PHASER first; a pad let go comes back whole");
}

/* ---- heard: ISO MID and PHASER pressed under a guard asked for more every half (shed_voice(1), as audio.c with every half
 * over 95 %), and with CPU1 stopping answering a second in (two-core build): the render against the same with the two
 * pads' AMOUNT at 0 (the guard's choices the same: it looks at the pads, not their amount) */
static void heard_render(int32_t amt, int dead, int32_t *out, uint32_t nb, uint32_t *thin)
{
    static int32_t o[2u * CTL];
    uint32_t b;
    (void)dead;
    setup(15u, 1);
    perf.par[PF_ISOL][3] = (int16_t)amt;
    perf.par[PF_PHASER][3] = (int16_t)amt;
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        perf.lat = b >= 64u ? PFB(PF_ISOM) | PFB(PF_PHASER) : 0u;
#if KARMA_DUAL_CORE
        if (dead && b == FS / CTL)
            aw_dead = 1;
#endif
        if (b % (HALF_FRAMES / CTL) == 0u) {
            shed_voice(1);
            perf_calm_half(1), drum_calm_half(1), modal_calm_half(1);
        }
        mix_block(o, CTL);
        memcpy(out + 2u * CTL * b, o, sizeof o);
    }
    *thin = px_thin | (pxs.xf[0] == 1.0f && pxs.xf[1] == 1.0f) << 2;
}
static void t_heard(int dead)
{
    uint32_t nb = 3u * FS / CTL, b, i, w, wn = FS / 4u / CTL, worst = 0xFFFFFFFFu, thin_a = 0, ok = 1;
    size_t sz = (size_t)nb * 2u * CTL * sizeof(int32_t);
    int32_t *a = mmap(0, 2u * sz + 64u, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0), *d = a + nb * 2u * CTL;
    uint32_t *th = (uint32_t *)(d + nb * 2u * CTL);
    char what[160];
    int k;
    for (k = 0; k < 2; k++) {                           /* (each from power-on's state, in a child) */
        pid_t pid = fork();
        if (!pid) {
            heard_render(k ? 0 : 100, dead, k ? d : a, nb, &th[k]);
            _exit(0);
        }
        waitpid(pid, 0, 0);
    }
    thin_a = th[0];
    for (w = (64u + 2u * HALF_FRAMES / CTL) / wn + 1u; (w + 1u) * wn <= nb; w++) {   /* each quarter second once pressed */
        double e = 0, x = 0;
        for (b = w * wn; b < (w + 1u) * wn; b++)
            for (i = 0; i < 2u * CTL; i++) {
                double v = a[b * 2u * CTL + i], u = d[b * 2u * CTL + i];
                e += (v - u) * (v - u), x += u * u;
            }
        if (x > 0 && (uint32_t)(1000.0 * sqrt(e / x)) < worst)
            worst = (uint32_t)(1000.0 * sqrt(e / x));
        ok &= x > 0 && e > x * 0.0625;                  /* (the effects' share at least -12 dB of the dry mix) */
    }
    snprintf(what, sizeof what, "heard: ISO MID + PHASER under a guard asked every half%s: thinned, heard (least %u.%u %% of the dry mix)",
             dead ? ", CPU1 stopping" : "", worst / 10u, worst % 10u);
    check(ok && thin_a == 7u, what);
    munmap(a, 2u * sz + 64u);
}

/* ---- cpu1: PERFORM's colour effects over the whole beat; its hash printed (tests/run_tests.sh: the two-core build's must be the
 * one-core build's, the right side worked out on CPU1 there: punch.c px_sides) */
static void t_px_hash(void)
{
    static int32_t o[2u * CTL];
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i, nb = 3u * FS / CTL;
#if KARMA_DUAL_CORE
    uint32_t j0 = aw_jobs;
#endif
    setup(15u, 1);
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        uint32_t t = b * 4u / (FS / CTL);
        perf.lat = t % 4u == 3u ? 0u : PFB(PF_CRUSH) | PFB(PF_ISOM) | PFB(PF_PHASER) | PFB(PF_VOWEL) | PFB(PF_MOTION) |
                                        PFB(PF_SWUP) | (t % 2u ? PFB(PF_ISOL) : 0u);
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++)
            h = (h ^ (uint32_t)o[i]) * 1099511628211ull;
    }
    transport_req = 2;
    mix_block(o, CTL);
    mix_block(o, CTL);
    perf.lat = 0;
    printf("voices together: colour effects render %016llx\n", (unsigned long long)h);
#if KARMA_DUAL_CORE
    check(aw_jobs - j0 > nb + nb / 2u, "cpu1: the colour effects' right side ran on CPU1 (a second job a block while they play)");
#endif
}

static uint64_t rest_render(int force, int scene, uint32_t *rest_blocks)   /* (in a child: from power-on's state, every line empty) */
{
    struct { uint64_t h; uint32_t r; } res = {0, 0};
    int fd[2];
    pid_t pid;
    if (pipe(fd))
        return 0;
    pid = fork();
    if (!pid) {
        res.h = rest_render_(force, scene, &res.r);
        if (write(fd[1], &res, sizeof res) != (ssize_t)sizeof res)
            _exit(1);
        _exit(0);
    }
    if (read(fd[0], &res, sizeof res) != (ssize_t)sizeof res)
        res.h = 0;
    waitpid(pid, 0, 0);
    close(fd[0]);
    close(fd[1]);
    *rest_blocks = res.r;
    return res.h;
}

/* ---- split: Ben's kind of jam (chords, bass, lead, the 606 with its clap, FOLLOW, sends into the three effects) rendered
 * with each of the 7 splits of the three voices between the cores (fx.c core_balance: all three on CPU1 too) and with
 * CPU0 alone (the worker off, as after CPU1 is retired) in the same two-core build: the same output bit for bit (with the
 * effects a block behind in a two-core build, KARMA_FX_WAIT, a one-core build's output differs once anything is sent).
 * fallback: with each split, CPU1 stops answering a second in: CPU0 renders every voice from then on, all three sound */
typedef struct { uint64_t h; uint32_t ok, jobs_after, online; } split_res_t;
static split_res_t split_render_(int mask, int dead_at)
{
    static int32_t o[2u * CTL];
    split_res_t r = {1469598103934665603ull, 0, 0, 1};
    uint32_t nb = 3u * FS / CTL, b, i, k, pk[NPART] = {0, 0, 0}, j0 = 0;
    setup(15u, 1);
    trk[0].p[P_REV] = 50, trk[1].p[P_DLY] = 40, trk[2].p[P_CHOR] = 60, trk[2].p[P_REV] = 30;
#if KARMA_DUAL_CORE
    if (mask)
        w_mask = (uint32_t)mask;
    else
        audio_worker_online = 0;                       /* (one core: CPU0 renders every voice) */
#else
    (void)mask;
#endif
    transport_req = 1;
    for (b = 0; b < nb; b++) {
#if KARMA_DUAL_CORE
        if (dead_at && b == (uint32_t)dead_at * FS / CTL)
            aw_dead = 1, j0 = aw_jobs;
#endif
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++)
            r.h = (r.h ^ (uint32_t)o[i]) * 1099511628211ull;
        for (k = 0; k < NPART; k++) {
            if (b >= nb - FS / CTL && (uint32_t)trk[k].peak > pk[k])
                pk[k] = (uint32_t)trk[k].peak;          /* (the last second: each voice heard) */
            trk[k].peak = 0;
        }
    }
    transport_req = 2;
    mix_block(o, CTL);
    mix_block(o, CTL);
    r.ok = pk[0] > 64u && pk[1] > 64u && pk[2] > 64u;
#if KARMA_DUAL_CORE
    r.jobs_after = dead_at ? aw_jobs - j0 : 0u;
    r.online = (uint32_t)audio_worker_online;
#endif
    (void)j0;
    return r;
}
static split_res_t split_render(int mask, int dead_at)   /* (in a child: from power-on's state) */
{
    split_res_t r;
    int fd[2];
    pid_t pid;
    memset(&r, 0, sizeof r);
    if (pipe(fd))
        return r;
    pid = fork();
    if (!pid) {
        r = split_render_(mask, dead_at);
        if (write(fd[1], &r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);
        _exit(0);
    }
    if (read(fd[0], &r, sizeof r) != (ssize_t)sizeof r)
        r.h = 0;
    waitpid(pid, 0, 0);
    close(fd[0]);
    close(fd[1]);
    return r;
}
static void t_split(void)
{
    split_res_t one = split_render(0, 0);
    check(one.h && one.ok, "split: chords, bass and lead all heard in Ben's kind of jam (one core)");
#if KARMA_DUAL_CORE
    {
        int m, same = 1, fall = 1;
        char w[160];
        for (m = 1; m < (1 << NPART); m++) {
            split_res_t r = split_render(m, 0), d = split_render(m, 1);
            same &= r.h == one.h;
            fall &= d.h != 0u && d.ok && d.jobs_after == 0u && !d.online;
            if (r.h != one.h || !(d.ok && d.jobs_after == 0u && !d.online)) {
                snprintf(w, sizeof w, "split: voices %s%s%s on CPU1 (hash %016llx; CPU1 stopped: heard %u, jobs after %u)",
                         m & 1 ? "1 " : "", m & 2 ? "2 " : "", m & 4 ? "3 " : "", (unsigned long long)r.h, d.ok, d.jobs_after);
                check(0, w);
            }
        }
        check(same, "split: every split of the three voices between the cores (all three on CPU1 too) gives the one-core output bit for bit");
        check(fall, "split: CPU1 stopping a second in, with any split: CPU0 renders every voice from then on, all three heard");
    }
#endif
}

/* ---- quiet: the guard's drum choice (Ben, 30 Nov 2026, "the only thing that's dropping noticeably now is the clap"; his
 * pick: the quietest tail first, the kick kept). On the beat (606, clap, snares, hats), the guard asking whenever 4 or
 * more drums sound (once a bar here): each voice it lets go is the quietest non-kick sounding at that moment, and not always the clap;
 * with the cap lowered a new hit takes the quietest; with all six sounding and the cap whole, the oldest (as before) */
static void t_drum_quiet(void)
{
    static int32_t o[2u * CTL];
    uint32_t b, nb = 8u * FS / CTL, i, cuts = 0, rule = 1, clap = 0, kick = 0, note_clap = 0, old_clap = 0;
    char w[160];
    setup(8u, 0);
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        mix_block(o, CTL);
        if (drum_active() > DRUM_CAP_MIN) {             /* (the guard asked: the first block 4 or more sound) */
            int32_t q = 0x7FFFFFFF;
            voice_t *v;
            for (i = 0; i < NDRUM; i++)
                if (drums.v[i].active && drums.v[i].note != 35u && drums.v[i].note != 36u && drums.vpk[i] < q)
                    q = drums.vpk[i];
            v = drum_oldest();
            old_clap += v && lane_of_note(v->note) == 3u;   /* (what the oldest-first rule would have let go) */
            v = drum_quietest();
            if (drum_shed()) {
                cuts++;
                rule &= v && !v->active && drums.vpk[v - drums.v] == q;
                kick += v && (v->note == 35u || v->note == 36u);
                clap += v && lane_of_note(v->note) == 3u;
            }
            drum_cap = NDRUM;                           /* (each ask on its own: the cap whole again) */
        }
        for (i = 0; i < NDRUM; i++)
            if (drums.v[i].active && lane_of_note(drums.v[i].note) == 3u)
                note_clap = 1;
    }
    transport_req = 2;
    mix_block(o, CTL);
    mix_block(o, CTL);
    snprintf(w, sizeof w, "quiet: the guard let %u drum voices go, each the quietest non-kick then; kicks %u, the clap %u (oldest first: %u)",
             cuts, kick, clap, old_clap);
    check(cuts >= 3u && rule && !kick && note_clap && clap < cuts, w);
    {   /* drum_pick: cap lowered -> the quietest; cap whole, all six sounding -> the oldest */
        voice_t *v1, *v2, *v3;
        for (i = 0; i < NDRUM; i++) {
            drums.v[i].active = 1, drums.v[i].note = (uint8_t)(38u + i), drums.v[i].age = 100u + i;
            drums.vpk[i] = 1000 * (int32_t)(i + 1);
        }
        drums.v[2].age = 50u;                           /* the oldest */
        drums.vpk[4] = 10;                              /* the quietest */
        drums.vpk[1] = 5, drums.v[1].note = 36u;        /* a kick, quieter still: kept */
        drum_cap = NDRUM;
        v1 = drum_pick(70u);
        drum_cap = 4u;
        v2 = drum_pick(71u);
        v3 = drum_pick(70u);                            /* (picked: the loudest now, till it sounds) */
        check(v1 == &drums.v[2] && v2 == &drums.v[4] && v3 != &drums.v[4] && v3 != &drums.v[1],
              "quiet: a new hit with the guard's cap lowered takes the quietest non-kick; all six sounding, cap whole: the oldest");
        for (i = 0; i < NDRUM; i++)
            drums.v[i].active = 0, drums.vpk[i] = 0;
        drum_cap = NDRUM;
    }
}

/* ---- balance: fx.c bal_pick on Ben's FM-1's case (LOAD, 30 Nov 2026: CPU0 63 %, CPU1 14 %; voice 1's chords on CPU0,
 * the bass and the lead on CPU1): it gives voice 1 to CPU1 (all three were never allowed there); a split measured slower
 * when last used is not taken again; nothing moves when the cores are even or the gain is small */
static void t_balance(void)
{
#if KARMA_DUAL_CORE && KARMA_BAL_MEAS
    const int32_t blk = (int32_t)(CTL * 1000000u / FS) * 24;   /* a block, in the FM-1's ticks (24 a us) */
    int32_t c1[NPART] = {blk * 18 / 100, blk * 10 / 100, blk * 4 / 100}, m0 = blk * 50 / 100, m1 = blk * 14 / 100;
    uint32_t k, p, p2, p3, p4;
    for (k = 0; k < (1u << NPART); k++)
        bal_age[k] = 255, bal_seen[k] = 0, bal_hold[k] = 0;
    p = bal_pick(6u, m0, m1, c1);
    bal_age[p] = 0, bal_seen[p] = (uint32_t)m0;         /* (that split measured as slow as before) */
    p2 = bal_pick(6u, m0, m1, c1);
    for (k = 0; k < (1u << NPART); k++)
        bal_age[k] = 255, bal_seen[k] = 0;
    p3 = bal_pick(6u, blk * 30 / 100, blk * 28 / 100, c1);   /* even: stays */
    p4 = bal_pick(6u, blk * 31 / 100, blk * 14 / 100, (const int32_t[]){blk * 2 / 100, blk * 10 / 100, blk * 4 / 100});
    printf("voices together: balance picks %u, then %u; even %u; small gain %u\n", p, p2, p3, p4);
    check((p & 1u) && p != 6u, "balance: Ben's case (CPU0 50 %, CPU1 14 %, voice 1's chords the heaviest): voice 1 goes to CPU1");
    check(p2 != p, "balance: a split measured no better when last used is not taken again");
    check(p3 == 6u, "balance: cores already even: the split stays");
    check(p4 == 6u, "balance: a gain under 40 us a block moves nothing");
    {   /* back-off: Ben's case, voice 1's move to CPU1 measured no faster each time it is tried: the waits double (1, 2, 4
         * minutes of windows), then a part's cost moving by more than an 8th, or a sound changing, starts them again */
        uint32_t cur = 6u, tries = 0, w, hold[4] = {0, 0, 0, 0}, gap[4] = {0, 0, 0, 0}, h_cost, h_sig, last = 0;
        for (k = 0; k < (1u << NPART); k++)
            bal_age[k] = 65535u, bal_seen[k] = 0, bal_hold[k] = 0;
        bal_from = bal_ref_mask = 0xFFu, bal_ref_due = 0, bal_sig = 7u;
        for (w = 0; w < 16u * BAL_KEEP && tries < 4u; w++) {   /* (on 6 the cores measure m0, m1; every other split is
                                                         * tried for a window, measures slower, and the cores go back to 6) */
            uint32_t next = cur == 6u ? bal_window(6u, m0, m1, c1, 7u) : bal_window(cur, m0 + blk / 50, m1, c1, 7u);
            if (cur == p)
                hold[tries - 1u] = bal_hold[p];         /* (the wait after that try) */
            if (cur == 6u && next == p) {
                if (tries)
                    gap[tries - 1u] = w - last;
                last = w;
                tries++;
            }
            if (cur != 6u)
                bal_from = (uint8_t)cur;                /* (back to 6: the move that left the split tried) */
            cur = cur == 6u ? next : 6u;
        }
        bal_window(p, m0 + blk / 50, m1, c1, 7u);      /* (the 4th try measured slower: back on 6 a window, the costs */
        bal_from = p;                                   /* to watch taken there) */
        bal_window(6u, m0, m1, c1, 7u);
        {
            int32_t c2[NPART] = {c1[0] + c1[0] / 4, c1[1], c1[2]};
            uint32_t h_before = bal_hold[p];
            bal_from = 0xFFu;
            bal_window(6u, m0, m1, c1, 7u);             /* (the same costs: the waits kept) */
            h_cost = bal_hold[p] == h_before && h_before == 8u * BAL_KEEP ? 0u : 1u;
            bal_from = 0xFFu;
            bal_window(6u, m0, m1, c2, 7u);             /* voice 1 a quarter dearer */
            h_cost |= bal_hold[p];
        }
        bal_hold[p] = 4u * BAL_KEEP;
        bal_from = 0xFFu;
        bal_window(6u, m0, m1, c1, 8u);                 /* a sound changed */
        h_sig = bal_hold[p];
        printf("voices together: balance back-off: split %u tried %u times, waits %u %u %u, apart %u %u %u windows; after a "
               "cost change %u, a sound %u\n", p, tries, hold[0], hold[1], hold[2], gap[0], gap[1], gap[2], h_cost, h_sig);
        check(tries == 4u && hold[0] == BAL_KEEP && hold[1] == 2u * BAL_KEEP && hold[2] == 4u * BAL_KEEP &&
                  gap[0] > hold[0] && gap[1] > hold[1] && gap[2] > hold[2] && gap[1] > gap[0] && gap[2] > gap[1],
              "balance: a split confirmed slower waits twice as long before each new try (1, 2, 4 minutes)");
        check(h_cost == 0u && h_sig == 0u, "balance: the waits kept while nothing changes, from a minute again when a part's cost "
                                           "moves by an 8th or a sound changes");
    }
#endif
}

int main(void)
{
    uint32_t r0, r1, r2, r3;
    uint64_t h0, h1, h2, h3;
    h0 = rest_render(1, 0, &r0);                        /* (first: from power-on's state) */
    h1 = rest_render(0, 0, &r1);
    h2 = rest_render(1, 1, &r2);
    h3 = rest_render(0, 1, &r3);
    play(1u, 0, "chords alone");
    play(9u, 0, "drums + chords");
    play(10u, 0, "drums + bass");
    play(11u, 0, "drums + bass + chords");
    play(15u, 0, "drums + bass + chords + lead");
    play(15u, 1, "all four, FOLLOW on voices 2 and 3");
    check(r0 == 0u && r2 == 0u, "rest: forced to run in full, no bus rests");
    check(r1 == 3u, "rest: the buses come to rest in a dry project, and again after an ECHO and VERB throw");
    check(h0 == h1, "rest: the output at rest, through a throw and after, the same as the buses run in full");
    check(r3 == 0x1cu, "rest: each bus by itself: chorus and reverb rest while the delay runs, each wakes for its send and rests again");
    check(h2 == h3, "rest: each bus resting by itself, the same output as all three run in full");
    t_iso();
    t_guard();
    t_heard(0);
    t_heard(1);
    t_px_hash();
    t_split();
    t_balance();
    t_drum_quiet();
    printf("voices together: %d failed\n", fails);
    return fails;
}
