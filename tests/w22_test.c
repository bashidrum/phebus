/* SPDX-License-Identifier: GPL-3.0-only */
/* 5 Dec 2026, recording as played (Ben: "When I record notes in... it records them as steps, which is useable but really basic
 * sounding if I'm doing something like holding a bass note in a monophonic bass synth and playing a line on top, the notes would
 * slide around over each other when I'm playing them in, but then when played back after I'm done recording, they appear as
 * quantized steps"; pickers "Record as played, QUANT knob" and "Replay exactly as played"), on the real UI and sequencer (the
 * ui_pages_test harness, as w18 and w21). A take is played into the voice with input_on / input_off (what the keys and MIDI
 * call) at times off the grid, block by block; what the sequencer plays back is read from MIDI OUT (each voice on its channel)
 * and from the voice itself (the note its MONO / LEGATO stack sounds, block by block):
 *   mono      voice 2 LEGATO with glide: a low note held through a line played over it (overlapping notes, one pressed early
 *             into the next step, three keys down at once). At QUANT 0 % the playback's note-ons and note-offs are the take's
 *             (a key-to-ear latency REC_LAT earlier, as recording always placed them), within 1/64 of a step and a block; the
 *             held note is one note (no note-on of it again), and the note the voice sounds, block by block, is the take's
 *   steps     the recorded notes show on their steps (PLAYED, the nudge where they were played, LEN to a tenth of a step), the
 *             steps between them stay empty (no TIEs)
 *   quant     QUANT 100 %: every note on its step (nudge 0), each as long as it was held; 50 %: the nudges halved
 *   poly      voice 1 POLY: notes held over each other sustain together, each as long as it was held (notes played into
 *             one step, a chord, share the step: the first one's start, the longest one's length)
 *   old       a pattern written as every earlier firmware wrote it (TIEs, accents, slides, ratchets, levels, chords, nudges, on
 *             MONO, LEGATO and POLY) plays exactly as 1.0.16 played it (tests/w22_ref.txt: its MIDI and audio, made by this
 *             test's "ref" mode built against 1.0.16)
 *   project   a take saved in a project and loaded plays the same; REC QUANT kept in the settings
 *   keep      SPICE 0 % as recorded; ARP on plays the recorded notes; undo takes the take back; a fill and STOP leave nothing
 *             sounding
 *   start     REC armed, START NOTE: the note that starts the loop is on its one (no nudge)
 * Exit status: the number of failed checks. Run: build/host/w22_test DIR. Not run by tests/run_tests.sh: w22_test DIR wav WAVDIR
 * (the mono take as played, its playback at QUANT 0 % and at 100 %: live.wav, play_q0.wav, play_q100.wav); w22_test DIR ref (the
 * old pattern's hash, for tests/w22_ref.txt). */
#define UI_PAGES_HARNESS_ONLY 1
#define REAL_PROJECT 1
#define UKIT_FLASH_TEST 1
#define W18_NO_MAIN 1
#include "w18_test.c"
#include <sys/stat.h>
#ifdef W22_REF                                              /* (built against 1.0.16 for its hash: "ref" mode only) */
static uint32_t st_played(const step_t *s) { (void)s; return 0; }
static uint32_t st_len64(const step_t *s) { (void)s; return 0; }
static uint8_t rec_quant;
static void note_len_txt(char *b, const track_t *t, uint32_t i) { (void)t, (void)i, b[0] = 0; }
static void persist_rq_get(const persist_t *p) { (void)p; }
#endif

#define STEP_U (BEAT_U / 4u)                                /* a 1/16 step in clock units */
#define BLK (32.0 / 5512.5)                                 /* a block (CTL samples) in steps at 120 BPM */
#define LAT ((double)REC_LAT * 120.0 / (double)STEP_U)     /* the key-to-ear latency recording takes back, in steps */
#define TOL (1.0 / 64.0 + 2.0 * BLK)
static double pos_now(void) { return ((double)clk_beat * BEAT_U + clk_pos) / (double)STEP_U; }

/* ---- what the sequencer sends: the step (block start) it was sent in, channel, note, velocity (0: a note-off) */
typedef struct { double p; uint8_t ch, note, vel; } mev_t;
#define NMEV 4000u
static mev_t mev[NMEV];
static uint32_t nmev, m_on[16][128], m_off[16][128];
static void drain(double p)
{
    while (mo_r != mo_w) {
        uint32_t q = midi_out_q[mo_r % MQ], st = (q >> 8) & 0xF0u, ch = (q >> 8) & 15u, n = (q >> 16) & 127u;
        mo_r++;
        if (st != 0x90u && st != 0x80u)
            continue;
        if (st == 0x90u)
            m_on[ch][n]++;
        else
            m_off[ch][n]++;
        if (nmev < NMEV)
            mev[nmev].p = p, mev[nmev].ch = (uint8_t)ch, mev[nmev].note = (uint8_t)n,
            mev[nmev].vel = st == 0x90u ? (uint8_t)((q >> 24) & 127u) : 0, nmev++;
    }
}
static int balanced(void)
{
    uint32_t c, n;
    for (c = 0; c < 3u; c++)
        for (n = 0; n < 128u; n++)
            if (m_on[c][n] != m_off[c][n])
                return 0;
    return 1;
}

/* ---- a take: notes on a voice, each pressed at on and let go at off (in steps from PLAY) */
typedef struct { double on, off; uint8_t note; } tn_t;
static const tn_t MONO_TAKE[] = {
    {0.13, 14.40, 36},                                      /* the low C held through the line */
    {2.30, 3.10, 43}, {4.60, 6.20, 46},
    {6.90, 7.80, 48},                                       /* (early into step 7: its nudge before it) */
    {9.20, 10.00, 43},
    {11.45, 12.70, 41}, {12.50, 13.30, 51},                 /* (over each other: three keys down) */
};
static const tn_t POLY_TAKE[] = {
    {0.20, 8.00, 60}, {2.10, 5.00, 64}, {4.30, 12.20, 67}, {9.05, 10.50, 72}, {9.08, 10.40, 76},
};
#define NTAKE(a) (sizeof(a) / sizeof((a)[0]))

/* what the voice sounds, block by block, over two passes of 16 steps */
#define NBLK 20000u
static uint8_t sn_note[2][NBLK];
static double sn_p[2][NBLK];
static uint32_t sn_n[2];
static int16_t *wav_buf[3];
static uint32_t wav_n[3];
static int wav_slot = -1;
static uint32_t mono_sounds(const track_t *t) { return t->mono_note && t->v[0].active && t->v[0].gate ? t->mono_note : 0u; }

/* play take tk (n notes) into voice ti in the first pass (recording), the second pass plays it back; STOP after */
static void take_and_play(uint32_t ti, const tn_t *tk, uint32_t n)
{
    track_t *t = &trk[ti];
    static int32_t o[CTL * 2];
    uint8_t down[16] = {0};
    uint32_t guard = 0, i;
    nmev = 0;
    memset(m_on, 0, sizeof m_on), memset(m_off, 0, sizeof m_off);
    sn_n[0] = sn_n[1] = 0;
    mo_r = mo_w;
    song.sel = (uint8_t)ti;
    song.rec = (uint8_t)(1u << ti);
    transport_req = 1;
    while (guard++ < 200000u) {
        double p = pos_now();
        uint32_t pass;
        if (song.playing && p >= 32.0)
            break;
        if (song.playing && p >= 15.9 && song.rec)
            song.rec = 0;                                   /* (the take is one pass) */
        for (i = 0; song.playing && i < n; i++) {
            if (!down[i] && p >= tk[i].on && p < 16.0) {
                input_on(t, tk[i].note, 100);
                down[i] = 1;
            }
            if (down[i] == 1u && p >= tk[i].off) {
                input_off(t, tk[i].note);
                down[i] = 2;
            }
        }
        mix_block(o, CTL);
        drain(p);
        if (wav_slot >= 0 && wav_buf[wav_slot]) {
            uint32_t w = p < 16.0 ? 0u : (uint32_t)wav_slot;
            if (p >= 16.0 || wav_slot == 1)
                for (i = 0; i < CTL && wav_n[w] < 44100u * 10u; i++) {
                    int32_t s = (o[2u * i] + o[2u * i + 1u]) >> 1;
                    wav_buf[w][wav_n[w]++] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
                }
        }
        pass = p < 16.0 ? 0u : 1u;
        if (song.playing && sn_n[pass] < NBLK) {
            sn_note[pass][sn_n[pass]] = (uint8_t)mono_sounds(t);
            sn_p[pass][sn_n[pass]++] = p - 16.0 * pass;
        }
    }
    transport_req = 2;
    blocks(2);
    drain(32.0);
    blocks(400);
    drain(32.0);
}
/* the playback (pass 2, channel ch) has each of the take's note-ons and note-offs at its time less REC_LAT (q: the start pulled
 * onto the step by q %), within TOL; and no other note of those */
static int replayed(const tn_t *tk, uint32_t n, uint32_t ch, uint32_t q, double *worst)
{
    uint32_t i, j, ons = 0, offs = 0, want_on = 0, want_off = 0;
    int ok = 1;
    *worst = 0;
    for (i = 0; i < n; i++) {
        double on = tk[i].on - LAT, st = floor(on + 0.5), off, len = tk[i].off - tk[i].on;
        uint32_t g;
        for (g = 0; g < n; g++)                             /* (notes played into one step share its start, the first's, and */
            if (floor(tk[g].on - LAT + 0.5) == st) {        /* its length, the longest: a step holds one of each) */
                if (tk[g].on < tk[i].on)
                    on = tk[g].on - LAT;
                if (tk[g].off - tk[g].on > len)
                    len = tk[g].off - tk[g].on;
            }
        if (q)
            on = on + (st - on) * q / 100.0;
        off = on + len;
        for (j = 0; j < 2u; j++) {
            double want = 16.0 + (j ? off : on), best = 1e9;
            uint32_t k;
            for (k = 0; k < nmev; k++)
                if (mev[k].ch == ch && mev[k].note == tk[i].note && (mev[k].vel != 0) == !j && mev[k].p >= 15.5 &&
                    fabs(mev[k].p - want) < fabs(best))
                    best = mev[k].p - want;
            if (fabs(best) > *worst)
                *worst = fabs(best);
            ok &= fabs(best) <= TOL;
        }
    }
    for (i = 0; i < nmev; i++)
        if (mev[i].ch == ch && mev[i].p >= 15.5)
            mev[i].vel ? ons++ : offs++;
    for (i = 0; i < n; i++)
        want_on++, want_off++;
    return ok && ons == want_on && offs == want_off;
}
/* the note the voice sounds in the playback, block by block, is the take's (as heard: REC_LAT earlier), away from the changes */
static uint32_t pitch_diff(uint32_t *checked)
{
    uint32_t b, k, bad = 0;
    *checked = 0;
    for (b = 0; b < sn_n[1]; b++) {
        double p = sn_p[1][b] + LAT;                        /* (the take's time this block replays) */
        uint32_t near = 0, live = 0;
        for (k = 0; k + 1u < sn_n[0]; k++) {
            if (sn_note[0][k] != sn_note[0][k + 1u] && fabs(sn_p[0][k + 1u] - p) <= TOL + BLK)
                near = 1;
            if (sn_p[0][k] <= p)
                live = sn_note[0][k];
        }
        if (near || p >= 16.0 || p < sn_p[0][0])
            continue;
        (*checked)++;
        bad += sn_note[1][b] != live;
    }
    return bad;
}
static void clean(void)                                 /* a new project, every pattern empty */
{
    uint32_t i;
    fresh();
    for (i = 0; i < NTRK; i++)
        steps_clear(&trk[i]);
    undo.valid = 0;
}
static void mono_setup(uint32_t quant)
{
    clean();
    usb.config = 1;
    song.g[G_MIDI] = 1;
    song.g[G_BPM] = 120;
    rec_quant = (uint8_t)quant;
    trk[1].p[P_SLEN] = 16, trk[1].p[P_SDIV] = 2;
    trk[1].p[P_VOICE] = V_LEGATO;
    trk[1].p[P_GLIDE] = 20;
    trk[1].p[P_PRIO] = 0;                                   /* (last note, as the keys play it) */
}

static void t22_mono(void)
{
    uint32_t i, nchk, bad, c36 = 0;
    double worst;
    char b[12];
    int8_t m0[16];
    mono_setup(0);
    take_and_play(1, MONO_TAKE, NTAKE(MONO_TAKE));
    for (i = 0; i < nmev; i++)
        c36 += mev[i].ch == 1u && mev[i].note == 36u && mev[i].vel && mev[i].p >= 15.5;
    check(replayed(MONO_TAKE, NTAKE(MONO_TAKE), 1, 0, &worst), "mono: QUANT 0 %: every note-on and note-off of the take, REC_LAT before");
    printf("    (worst %.4f step, %.2f ms at 120 BPM; allowed %.4f)\n", worst, worst * 125.0, TOL);
    check(c36 == 1u, "mono: the low note held through the line is one note (not struck again under it)");
    bad = pitch_diff(&nchk);
    printf("    (%u blocks compared, %u differ)\n", (unsigned)nchk, (unsigned)bad);
    check(nchk > 1500u && bad == 0u, "mono: LEGATO: the note the voice sounds, block by block, is the take's (glides, back to the held note)");
    check(balanced(), "mono: every note sent on is sent off");
    {
        const step_t *s = &trk[1].step[0];
        int ok = st_played(s) && s->n == 1u && s->note[0] == 36u, tie = 0;
        for (i = 0; i < 16u; i++)
            tie |= trk[1].step[i].time == ST_TIE;
        note_len_txt(b, &trk[1], 0);
        check(ok && !strcmp(b, "14.3") && !tie, "steps: the held note on step 1, PLAYED, LEN 14.3, no TIEs");
        printf("    (LEN %s; step 8 nudge %d, step 12 nudge %d)\n", b, trk[1].micro[7], trk[1].micro[11]);
        check(trk[1].micro[7] < 0 && trk[1].micro[11] > 0 && trk[1].step[7].note[0] == 48u && trk[1].step[11].note[0] == 41u,
              "steps: a note played early sits on the next step nudged early, one late nudged late");
        check(trk_step_on(&trk[1], 2) && st_played(&trk[1].step[2]) && !trk[1].step[1].n && !trk[1].step[3].n,
              "steps: each note on its step, the steps between empty");
    }
    memcpy(m0, trk[1].micro, sizeof m0);
    /* QUANT 100 % */
    mono_setup(100);
    take_and_play(1, MONO_TAKE, NTAKE(MONO_TAKE));
    {
        int on_steps = 1, zero = 1;
        for (i = 0; i < nmev; i++)
            if (mev[i].ch == 1u && mev[i].vel && mev[i].p >= 15.5)
                on_steps &= fabs(mev[i].p - floor(mev[i].p + 0.5)) <= 2.0 * BLK;
        for (i = 0; i < 16u; i++)
            zero &= trk[1].micro[i] == 0;
        check(on_steps && zero && replayed(MONO_TAKE, NTAKE(MONO_TAKE), 1, 100, &worst),
              "quant: 100 %: every note starts on its step (nudge 0), each as long as it was held");
        check(balanced(), "quant: 100 %: every note sent on is sent off");
    }
    /* QUANT 50 % */
    mono_setup(50);
    take_and_play(1, MONO_TAKE, NTAKE(MONO_TAKE));
    {
        int half = 1;
        for (i = 0; i < 16u; i++)
            half &= abs(trk[1].micro[i] - m0[i] / 2) <= 1;
        check(half, "quant: 50 %: every nudge half of its 0 % one");
    }
}

static void t22_poly(void)
{
    double worst;
    uint32_t i, most = 0;
    clean();
    usb.config = 1;
    song.g[G_MIDI] = 1;
    rec_quant = 0;
    trk[0].p[P_SLEN] = 16, trk[0].p[P_SDIV] = 2;
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_SUS] = 127;
    take_and_play(0, POLY_TAKE, NTAKE(POLY_TAKE));
    check(replayed(POLY_TAKE, NTAKE(POLY_TAKE), 0, 0, &worst), "poly: notes held over each other: each note-on and note-off as played");
    for (i = 0; i < nmev; i++) {                            /* (the most notes on at once in the playback) */
        uint32_t k, on = 0;
        if (mev[i].p < 15.5 || mev[i].ch)
            continue;
        for (k = 0; k < 128u; k++) {
            uint32_t j, s = 0;
            for (j = 0; j <= i; j++)
                if (mev[j].ch == 0u && mev[j].note == k && mev[j].p >= 15.5)
                    s = mev[j].vel != 0;
            on += s;
        }
        most = on > most ? on : most;
    }
    check(most == 3u && balanced(), "poly: three notes sustain together where they were held together; all let go");
    check(trk[0].step[9].n == 2u && st_played(&trk[0].step[9]), "poly: a chord played into one step: both its notes");
}

/* ---- a pattern as every earlier firmware wrote it */
static void old_step(track_t *t, uint32_t i, const uint8_t *n, uint32_t k, uint32_t vel, uint32_t flags, uint32_t lvl, uint32_t rat)
{
    step_t *s = &t->step[i];
    uint32_t j;
    memset(s, 0, sizeof *s);
    s->time = ST_NOTE, s->n = (uint8_t)k, s->vel = (uint8_t)vel, s->flags = (uint8_t)flags, s->lvl = (uint8_t)lvl, s->rat = (uint8_t)rat;
    for (j = 0; j < k; j++)
        s->note[j] = n[j];
}
static void old_pattern(void)
{
    static const uint8_t C1[3] = {60, 64, 67}, C2[3] = {57, 60, 64}, B[6] = {36, 36, 43, 46, 48, 41}, L[5] = {72, 74, 76, 79, 77};
    uint32_t i;
    clean();
    usb.config = 1;
    song.g[G_MIDI] = 1;
    song.g[G_BPM] = 120;
    for (i = 0; i < NPART; i++)
        trk[i].p[P_SLEN] = 16, trk[i].p[P_SDIV] = 2;
    trk[0].p[P_VOICE] = V_POLY, trk[1].p[P_VOICE] = V_LEGATO, trk[2].p[P_VOICE] = V_MONO;
    trk[1].p[P_GLIDE] = 20;
    old_step(&trk[0], 0, C1, 3, 96, 0, 0x24, 0);            /* a chord with levels, tied two steps */
    trk[0].step[1].time = trk[0].step[2].time = ST_TIE;
    old_step(&trk[0], 6, C2, 3, 110, SF_ACCENT, 0, 0x15);   /* accent, ratchets */
    old_step(&trk[0], 10, C1, 2, 80, 0, 0x01, 0);
    trk[0].micro[10] = -9;
    for (i = 0; i < 6u; i++)
        old_step(&trk[1], i * 2u + (i > 2u), &B[i], 1, 100, i == 2u ? SF_SLIDE : 0, i == 4u ? 2u : 0u, i == 5u ? 1u : 0u);
    trk[1].step[8].time = ST_TIE;
    trk[1].micro[4] = 7;
    for (i = 0; i < 5u; i++)
        old_step(&trk[2], 1u + i * 3u, &L[i], 1, 90, i == 1u ? SF_SLIDE | SF_ACCENT : 0, i == 3u ? 3u : 0u, 0);
    trk[2].step[2].time = ST_TIE;
    trk[2].micro[7] = 12;
    for (i = 0; i < NPART; i++)
        trk[i].seq_active = 1;
}
static uint32_t old_hash(void)
{
    static int32_t o[CTL * 2];
    uint32_t h = 0x811C9DC5u, guard = 0, i;
    nmev = 0;
    mo_r = mo_w;
    old_pattern();
    transport_req = 1;
    while (guard++ < 200000u) {
        double p = pos_now();
        if (song.playing && p >= 32.0)
            break;
        mix_block(o, CTL);
        drain(p);
        for (i = 0; i < CTL * 2u; i += 7u)
            h = (h ^ (uint32_t)o[i]) * 16777619u;
    }
    transport_req = 2;
    blocks(2);
    drain(32.0);
    if (getenv("W22_DUMP"))
        for (i = 0; i < nmev; i++)
            printf("%.4f %u %u %u\n", mev[i].p, mev[i].ch, mev[i].note, mev[i].vel);
    for (i = 0; i < nmev; i++)
        h = (h ^ ((uint32_t)(mev[i].p * 4096.0 + 0.5) ^ (uint32_t)mev[i].ch << 20 ^ (uint32_t)mev[i].note << 8 ^ mev[i].vel)) *
            16777619u;
    blocks(400);
    return h ^ nmev;
}
static void t22_old(void)
{
    FILE *f = fopen("tests/w22_ref.txt", "r");
    unsigned want = 0;
    uint32_t got = old_hash(), i, played = 0;
    if (!f || fscanf(f, "%x", &want) != 1)
        want = 0;
    if (f)
        fclose(f);
    for (i = 0; i < 16u; i++)
        played |= st_played(&trk[0].step[i]) | st_played(&trk[1].step[i]) | st_played(&trk[2].step[i]);
    printf("    (old pattern: %08x, 1.0.16: %08x)\n", (unsigned)got, want);
    check(got == want && !played, "old: a pattern of TIEs, accents, slides, ratchets, levels and nudges plays exactly as 1.0.16 played it");
}

static void t22_project(void)
{
    static project_t p;
    static step_t keep[16];
    static mev_t first[NMEV];
    uint32_t n1, i, same;
    persist_t ps;
    mono_setup(0);
    take_and_play(1, MONO_TAKE, NTAKE(MONO_TAKE));
    n1 = nmev;
    memcpy(first, mev, sizeof first);
    memcpy(keep, trk[1].step, sizeof keep);
    proj_capture(&p);
    mono_setup(0);
    proj_apply(&p.c, 1);
    same = !memcmp(keep, trk[1].step, sizeof keep);
    song.sel = 1;
    song.rec = 0;
    {                                                       /* (two passes of the pattern, nothing recorded) */
        static int32_t o[CTL * 2];
        uint32_t guard = 0;
        nmev = 0;
        mo_r = mo_w;
        transport_req = 1;
        while (guard++ < 200000u && !(song.playing && pos_now() >= 32.0)) {
            double q = pos_now();
            mix_block(o, CTL);
            drain(q);
        }
        transport_req = 2;
        blocks(2);
        drain(32.0);
        blocks(400);
    }
    for (i = 0; i < nmev && same; i++) {                    /* (its second pass as the take's playback) */
        uint32_t k, hit = 0;
        if (mev[i].p < 15.5)
            continue;
        for (k = 0; k < n1; k++)
            hit |= first[k].p >= 15.5 && first[k].note == mev[i].note && first[k].vel == mev[i].vel &&
                   fabs(first[k].p - mev[i].p) < 1e-9;
        same = hit;
    }
    check(same, "project: a take saved and loaded: the same steps, played the same");
    rec_quant = 35;
    persist_fill(&ps);
    rec_quant = 0;
    persist_rq_get(&ps);
    check(rec_quant == 35u, "project: REC QUANT kept in the settings (35 %)");
    vis_bg_last = 3;                                        /* (5 Dec 2026) the last power-on's background scene, the same way */
    persist_fill(&ps);
    vis_bg_last = 0;
    persist_rq_get(&ps);
    check(vis_bg_last == 3u, "project: the last power-on's background scene kept in the settings");
    memset(ps.song_rsv, 0x33, sizeof ps.song_rsv);          /* (an old song order's bytes: no mark) */
    persist_rq_get(&ps);
    check(rec_quant == 0u && vis_bg_last == 0u, "project: settings from before: REC QUANT 0 %, no background scene named");
}

static void t22_keep(void)
{
    uint32_t i, ons = 0, empty = 1;
    /* SPICE 0 %: as recorded (a voice's SPICE at 0: the steps play as written) */
    mono_setup(0);
    take_and_play(1, MONO_TAKE, NTAKE(MONO_TAKE));
    {
        step_t c;
        uint8_t g;
        uint32_t any = 0;
        for (i = 0; i < 16u; i++)
            any |= spice_step(&trk[1], i, &c, &g);
        check(!any, "keep: SPICE 0 %: the played steps as recorded");
    }
    /* undo: the take back */
    undo_say(0, undo_swap(0));
    frames(2);
    for (i = 0; i < 16u; i++)
        empty &= !trk[1].step[i].n;
    check(empty, "keep: undo takes the take back");
    undo_say(1, undo_swap(1));
    frames(2);
    check(st_played(&trk[1].step[0]) && trk[1].step[0].note[0] == 36u, "keep: redo brings it again");
    /* ARP on: the recorded notes through the arp */
    trk[1].p[P_AMODE] = 1;
    {
        static int32_t o[CTL * 2];
        uint32_t guard = 0;
        nmev = 0;
        memset(m_on, 0, sizeof m_on), memset(m_off, 0, sizeof m_off);
        mo_r = mo_w;
        song.rec = 0;
        transport_req = 1;
        while (guard++ < 200000u && !(song.playing && pos_now() >= 16.0)) {
            double q = pos_now();
            if (song.playing && q >= 8.0 && q < 8.0 + BLK)
                fill_lat = 1;                               /* (and a fill latched over the second half) */
            mix_block(o, CTL);
            drain(q);
        }
        transport_req = 2;
        blocks(2);
        drain(16.0);
        blocks(400);
        drain(16.0);
        fill_lat = 0;
    }
    for (i = 0; i < nmev; i++)
        ons += mev[i].ch == 1u && mev[i].vel && mev[i].p < 8.0;
    check(ons >= 4u && balanced() && !gated(&trk[1]), "keep: ARP on plays the recorded notes; a fill and STOP leave nothing sounding");
    trk[1].p[P_AMODE] = 0;
    /* STOP in the middle of the held note: nothing left on */
    {
        static int32_t o[CTL * 2];
        uint32_t guard = 0;
        nmev = 0;
        memset(m_on, 0, sizeof m_on), memset(m_off, 0, sizeof m_off);
        mo_r = mo_w;
        transport_req = 1;
        while (guard++ < 200000u && !(song.playing && pos_now() >= 5.0)) {
            double q = pos_now();
            mix_block(o, CTL);
            drain(q);
        }
        transport_req = 2;
        blocks(2);
        drain(5.0);
        blocks(400);
        check(balanced() && !gated(&trk[1]), "keep: STOP under a held played note: nothing left sounding");
    }
}

static void t22_start(void)                                 /* REC armed, START NOTE: the first note starts the loop on its one */
{
    mono_setup(0);
    rec_count = 0;
    song.sel = 1;
    rec_wait = 1;
    input_on(&trk[1], 36, 100);
    blocks(400);
    input_off(&trk[1], 36);
    blocks(10);
    check(song.playing && st_played(&trk[1].step[0]) && trk[1].micro[0] == 0 && trk[1].step[0].note[0] == 36u,
          "start: the note that starts the loop is on step 1, nudge 0 (its downbeat)");
    transport_req = 2;
    blocks(400);
    song.rec = 0;
}

static void wav_write(const char *dir, const char *name, const int16_t *b, uint32_t n)
{
    char path[600];
    FILE *f;
    uint32_t i;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (!(f = fopen(path, "wb")))
        return;
    wav_hdr(f, n);
    for (i = 0; i < n; i++)
        wav_put(f, b[i], b[i]);
    fclose(f);
    printf("  %s (%.1f s)\n", path, n / 44100.0);
}
static void w22_wavs(const char *dir)
{
    uint32_t k;
    mkdir(dir, 0755);
    for (k = 0; k < 3u; k++)
        wav_buf[k] = calloc(44100u * 10u, sizeof(int16_t)), wav_n[k] = 0;
    wav_slot = 1;                                           /* (the take into 0, its playback into 1) */
    mono_setup(0);
    take_and_play(1, MONO_TAKE, NTAKE(MONO_TAKE));
    wav_slot = 2;
    {
        uint32_t keep0 = wav_n[0];
        mono_setup(100);
        take_and_play(1, MONO_TAKE, NTAKE(MONO_TAKE));
        wav_n[0] = keep0;
    }
    wav_slot = -1;
    wav_write(dir, "live.wav", wav_buf[0], wav_n[0]);
    wav_write(dir, "play_q0.wav", wav_buf[1], wav_n[1]);
    wav_write(dir, "play_q100.wav", wav_buf[2], wav_n[2]);
}

int main(int argc, char **argv)
{
    outdir = argc > 1 ? argv[1] : "build/host";
    memset(nor, 0xFF, sizeof nor);
    bank_resolve();
    panel = PANEL_DEFAULT;
    layers_init();
    power_cycle();
    go_home();
    frames(10);
    if (argc > 2 && !strcmp(argv[2], "ref")) {
        printf("%08x\n", (unsigned)old_hash());
        return 0;
    }
    if (argc > 3 && !strcmp(argv[2], "wav")) {
        w22_wavs(argv[3]);
        return 0;
    }
    t22_old();                                              /* (first: as "ref" mode made it, from power-on) */
    t22_mono();
    t22_poly();
    t22_project();
    t22_keep();
    t22_start();
    printf("w22: %s (%d failed)\n", fails ? "FAILED" : "PASS", fails);
    return fails;
}
