/* SPDX-License-Identifier: GPL-3.0-only */
/* SPICE (firmware/src/spice.c; Ben, 29 Nov 2026: "as you turn spice, the notes get displaced and octaved or additional scale
 * appropriate notes added and even extra faster notes or rolls added, to make it feel even wilder as you go up to 100%
 * spice... then you can turn it down to 0% spice and it's your original pattern again"). What is heard is read from the
 * notes the sequencer sends out (MIDI OUT, every voice on its channel), block by block:
 *   zero      0 %: the pattern exactly as written (no step varied, the notes as with SPICE never touched)
 *   restore   turned up to 100 % and back to 0 while playing: from the next step, exactly the written pattern again
 *   same      one SPICE value: the same notes every loop and every run
 *   growth    the notes changed per bar rise with SPICE (every 10 % changes more), and every 3 % changes what is heard
 *   layers    each layer only from its point and present in its range (velocity, nudges, octaves, added notes, ratchets;
 *             drums: nudges, ghosts, extras, rolls)
 *   scale     added notes in the voice's scale (KEY's SCALE and ROOT; CHR: the pattern's own notes and its fifth)
 *   register  every note inside the part's range: an octave around its lowest and highest (two over at 75 % and up), a bass
 *             part never more than an octave over its top
 *   kick      the kick plays exactly where written below 80 %
 *   sparing   ratchets (drums: rolls, flams) of 2 hits, at most one a bar from 52 %, two from 70 % (never more); added and moved notes on the 8ths
 *             first (only 8ths below 40 %, about 70/30 at the top)
 *   stuck     no note left on: the pattern emptied while SPICE plays, every voice let go within a step, MIDI balanced
 *   written   the steps never change (playing, recording armed); conditions and locks as written
 *   project   SPICE per voice and the drums' through a project; old projects (DICE, SPICE 0..127) load
 *   wav       SPICE 0, 20 .. 100 of a synth riff and a drum beat, to the folder given (argument 1, optional)
 * Exit status: the number of failed checks. */
#include <stdint.h>
#define main hostsim_main
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
#include "../firmware/src/project.c"
#include <sys/stat.h>
static int fails;
static void check(int ok, const char *what)
{
    printf("spice: %-104s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}
/* ---- the notes sent: (block, channel, note, velocity), note-ons and note-offs */
typedef struct { uint32_t blk; uint8_t ch, note, vel; } ev_t;
#define NEV 30000u
static ev_t ev[NEV];
static uint32_t nev, offs[16][128], ons[16][128];
static void drain(uint32_t blk)
{
    while (mo_r != mo_w) {
        uint32_t p = midi_out_q[mo_r % MQ], st = (p >> 8) & 0xF0u, ch = (p >> 8) & 15u, n = (p >> 16) & 127u;
        mo_r++;
        if (st == 0x90u && nev < NEV) {
            ev[nev].blk = blk, ev[nev].ch = (uint8_t)ch, ev[nev].note = (uint8_t)n, ev[nev].vel = (uint8_t)((p >> 24) & 127u);
            nev++;
            ons[ch][n]++;
        } else if (st == 0x80u) {
            offs[ch][n]++;
            if (nev < NEV)                              /* (a note-off: velocity 0) */
                ev[nev].blk = blk, ev[nev].ch = (uint8_t)ch, ev[nev].note = (uint8_t)n, ev[nev].vel = 0, nev++;
        }
    }
}
/* ---- the patterns: a lead riff (voice 1), a bass line (voice 2), a chord part (voice 3), a drum beat */
enum { PT_LEAD, PT_BASS, PT_CHORD, PT_DRUM, PT_N };
static const char *const PT_NAME[PT_N] = {"lead", "bass", "chords", "drums"};
static const uint8_t LEAD[16] = {60, 0, 67, 0, 72, 70, 0, 67, 60, 0, 0, 63, 65, 0, 67, 0};
static const uint8_t BASS[16] = {36, 0, 36, 0, 0, 36, 0, 0, 36, 0, 43, 0, 0, 34, 0, 0};
static void pt_set(uint32_t pt)
{
    uint32_t i;
    host_tracks_init();
    usb.config = 1;
    song.g[G_MIDI] = 1;
    song.g[G_BPM] = 126;                                /* (a bar 84,000 samples: 2,625 blocks exactly, every bar alike) */
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_SLEN] = 16;
    if (pt == PT_LEAD || pt == PT_BASS) {
        track_t *t = &trk[pt == PT_LEAD ? 0 : 1];
        for (i = 0; i < 16u; i++)
            if ((pt == PT_LEAD ? LEAD : BASS)[i]) {
                step_t *s = &t->step[i];
                s->time = ST_NOTE, s->n = 1, s->note[0] = (pt == PT_LEAD ? LEAD : BASS)[i], s->vel = 100;
            }
        t->seq_active = 1;
    } else if (pt == PT_CHORD) {
        for (i = 0; i < 16u; i += 4u) {
            step_t *s = &trk[2].step[i];
            s->time = ST_NOTE, s->n = 3, s->vel = 90;
            s->note[0] = (uint8_t)(i < 8u ? 57 : 53), s->note[1] = (uint8_t)(s->note[0] + 3), s->note[2] = (uint8_t)(s->note[0] + 7);
            trk[2].step[i + 1u].time = ST_TIE;
        }
        trk[2].seq_active = 1;
    } else {
        for (i = 0; i < 16u; i++) {
            if (i % 4u == 0u)
                dpat.vel[i][0] = 110;                   /* kick on the beat */
            if (i == 4u || i == 12u)
                dpat.vel[i][2] = 110;                   /* snare on 2 and 4 */
            if (i % 2u == 0u)
                dpat.vel[i][4] = 90;                    /* closed hat on the 8ths */
        }
        TDRUM->seq_active = 1;
    }
}
static uint32_t pt_ti(uint32_t pt) { return pt == PT_DRUM ? TRK_DRUM : pt; }
static void sp_set(uint32_t pt, uint32_t v)
{
    if (pt == PT_DRUM)
        drum_spice = (uint8_t)v;
    else
        mxt[pt].spice = (uint8_t)v;
}
static uint32_t blk_per_bar(void) { return 4u * 60u * FS / 126u / CTL; }
/* play pattern pt for bars bars at SPICE v (chg: at block chg_at[k], SPICE chg_v[k]); the notes into ev */
static void play(uint32_t pt, uint32_t v, uint32_t bars, const uint32_t *chg_at, const uint32_t *chg_v, uint32_t nchg)
{
    static int32_t o[2u * CTL];
    uint32_t b, nb = blk_per_bar() * bars, k = 0;
    pt_set(pt);
    sp_set(pt, v);
    nev = 0;
    memset(ons, 0, sizeof ons), memset(offs, 0, sizeof offs);
    mo_r = mo_w;
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        while (k < nchg && chg_at[k] == b)
            sp_set(pt, chg_v[k++]);
        mix_block(o, CTL);
        drain(b);
    }
}
static void stop(void)
{
    static int32_t o[2u * CTL];
    transport_req = 2;
    mix_block(o, CTL);
    mix_block(o, CTL);
    drain(0xFFFFFFFFu);
}
/* the note-ons of bar `bar` of ev (blocks relative to the bar) into out */
static uint32_t bar_evs(uint32_t bar, ev_t *out)
{
    uint32_t i, n = 0, b0 = bar * blk_per_bar(), b1 = b0 + blk_per_bar();
    for (i = 0; i < nev; i++)
        if (ev[i].blk >= b0 && ev[i].blk < b1) {
            out[n] = ev[i];
            out[n++].blk -= b0;
        }
    return n;
}
/* what changed from list a to list b: notes (b's note-ons not in a, same note within a block, plus a's not matched), *vch
 * matched notes whose velocity moved, *lch note-offs that moved (a length changed) */
static uint32_t ev_vsum;                                /* (ev_diff) the matched notes' velocity moves, summed */
static uint32_t ev_diff(const ev_t *a, uint32_t na, const ev_t *b, uint32_t nb, uint32_t *vch, uint32_t *lch)
{
    static uint8_t used[NEV];
    uint32_t i, j, ch = 0, off = 0;
    memset(used, 0, na);
    ev_vsum = 0;
    if (vch)
        *vch = 0;
    for (i = 0; i < nb; i++) {
        uint32_t on = b[i].vel != 0u;
        for (j = 0; j < na; j++)
            if (!used[j] && (a[j].vel != 0u) == on && a[j].note == b[i].note && a[j].ch == b[i].ch &&
                a[j].blk + 1u >= b[i].blk && b[i].blk + 1u >= a[j].blk)
                break;
        if (j == na) {
            if (on)
                ch++;
            else
                off++;
            continue;
        }
        used[j] = 1;
        if (vch && on && a[j].vel != b[i].vel)
            (*vch)++;
        if (on)
            ev_vsum += (uint32_t)abs((int)a[j].vel - (int)b[i].vel);
    }
    for (j = 0; j < na; j++)
        if (!used[j])
            a[j].vel ? ch++ : off++;
    if (lch)
        *lch = off / 2u;
    return ch;
}
static int ev_same(const ev_t *a, uint32_t na, const ev_t *b, uint32_t nb)
{
    uint32_t i;
    if (na != nb)
        return 0;
    for (i = 0; i < na; i++)
        if (a[i].blk != b[i].blk || a[i].ch != b[i].ch || a[i].note != b[i].note || a[i].vel != b[i].vel)
            return 0;
    return 1;
}
static ev_t ref[PT_N][2000], cur[2000], cur2[2000];
static uint32_t nref[PT_N];

/* ---- zero, restore, same */
static void t_zero(void)
{
    uint32_t pt, i, ok = 1, same = 1;
    for (pt = 0; pt < PT_N; pt++) {
        play(pt, 0, 2, 0, 0, 0);
        nref[pt] = bar_evs(1, ref[pt]);
        stop();
        if (pt != PT_DRUM) {
            step_t c;
            uint8_t g;
            for (i = 0; i < NSTEP; i++)
                ok &= !spice_step(&trk[pt], i, &c, &g);
        }
    }
    {   /* the written pattern with no SPICE anywhere: the notes it sends, against those of a fresh setup with the field
         * never set */
        for (pt = 0; pt < PT_N; pt++) {
            uint32_t n;
            play(pt, 100, 1, 0, 0, 0);
            stop();
            pt_set(pt);
            play(pt, 0, 2, 0, 0, 0);
            n = bar_evs(1, cur);
            stop();
            same &= ev_same(ref[pt], nref[pt], cur, n) && nref[pt] > 0u;
        }
    }
    check(ok && same, "zero: SPICE 0 % varies no step; every voice and the drums play exactly as written");
}
static void t_restore(void)
{
    uint32_t pt, ok = 1;
    for (pt = 0; pt < PT_N; pt++) {
        static const uint32_t at[6] = {10, 40, 90, 130, 170, 199};
        static const uint32_t vv[6] = {37, 100, 64, 12, 88, 0};
        uint32_t n, bar = 3;
        play(pt, 0, 4, at, vv, 6);                      /* (turned around in bars 1 and 2, 0 % from block 199) */
        n = bar_evs(bar, cur);
        stop();
        ok &= ev_same(ref[pt], nref[pt], cur, n);
        {                                               /* (and through two whole loops at 100 % then back) */
            uint32_t at3[2] = {0, blk_per_bar() * 2u}, v3[2] = {100, 0};
            play(pt, 0, 4, at3, v3, 2);
            n = bar_evs(3, cur);
            stop();
            ok &= ev_same(ref[pt], nref[pt], cur, n);
        }
    }
    check(ok, "restore: turned up and down while playing (to 100 % and back), at 0 % the next bar is exactly the written one");
}
static void t_same(void)
{
    uint32_t pt, v, ok = 1;
    for (pt = 0; pt < PT_N; pt++)
        for (v = 5; v <= 100u; v += 19u) {
            uint32_t n1, n2, n3;
            play(pt, v, 4, 0, 0, 0);
            n1 = bar_evs(1, cur);
            n2 = bar_evs(2, cur2);
            if (!ev_same(cur, n1, cur2, n2))
                printf("  (%s at %u %%: bar 3 not as bar 2)\n", PT_NAME[pt], (unsigned)v);
            ok &= ev_same(cur, n1, cur2, n2);
            n2 = bar_evs(3, cur2);
            ok &= ev_same(cur, n1, cur2, n2);
            stop();
            play(pt, v, 2, 0, 0, 0);
            n3 = bar_evs(1, cur2);
            stop();
            if (!ev_same(cur, n1, cur2, n3))
                printf("  (%s at %u %%: another run plays other notes)\n", PT_NAME[pt], (unsigned)v);
            ok &= ev_same(cur, n1, cur2, n3);
        }
    check(ok, "same: at one SPICE every loop and every run plays the same notes (an instrument, not noise)");
}

/* ---- growth, with the table of what changes */
static void t_growth(void)
{
    uint32_t pt, v, inc = 1, step3 = 1;
    printf("  changed per bar, by SPICE: notes added, moved or taken / velocities / lengths\n");
    for (pt = 0; pt < PT_N; pt++) {
        uint32_t last = 0, lastv = 0, n, ch, vch, lch;
        printf("  %-7s (%2u notes a bar):", PT_NAME[pt], (unsigned)(nref[pt] / 2u));
        for (v = 0; v <= 100u; v += 10u) {
            play(pt, v, 2, 0, 0, 0);
            n = bar_evs(1, cur);
            stop();
            ch = ev_diff(ref[pt], nref[pt], cur, n, &vch, &lch);
            printf(" %3u%%:%u/%u/%u", (unsigned)v, (unsigned)ch, (unsigned)vch, (unsigned)lch);
            if (v)                                      /* (more changed at every 10 %: more notes, or as many and the
                                                         * velocities moved further) */
                inc &= ch > last || (ch == last && ev_vsum > lastv);
            last = ch, lastv = ev_vsum;
        }
        printf("\n");
        for (v = 0; v + 3u <= 100u; v++) {              /* every 3 %: something heard changes */
            uint32_t n1, n2;
            play(pt, v, 2, 0, 0, 0);
            n1 = bar_evs(1, cur);
            stop();
            play(pt, v + 3u, 2, 0, 0, 0);
            n2 = bar_evs(1, cur2);
            stop();
            if (ev_same(cur, n1, cur2, n2)) {
                printf("  (%s: %u %% and %u %% sound the same)\n", PT_NAME[pt], (unsigned)v, (unsigned)v + 3u);
                step3 = 0;
            }
        }
    }
    check(inc, "growth: at every 10 % step more notes change per bar (or as many, and the velocities further), every voice and the drums");
    check(step3, "growth: any 3 % more SPICE changes what is heard (notes or velocity), 0 to 100 %");
}

/* ---- layers (synth: spice_step on the lead; drums: the notes sent) */
typedef struct { uint32_t moved, oct, added, rat, vel, len; } lay_t;
static void lead_layers(uint32_t v, lay_t *L)
{
    uint32_t i;
    memset(L, 0, sizeof *L);
    pt_set(PT_LEAD);
    mxt[0].spice = (uint8_t)v;
    for (i = 0; i < 16u; i++) {
        step_t c;
        uint8_t g = 64;
        const step_t *w = &trk[0].step[i];
        uint32_t r = spice_step(&trk[0], i, &c, &g);
        if (!r)
            continue;
        if (sp_note(w) && r == 2u)
            L->moved++;
        else if (!sp_note(w) && r == 2u && sp_from(&trk[0], v, i, 0, 16) == SP_NONE)
            L->added++;
        else if (!sp_note(w) && r == 2u)
            L->moved += 0;                              /* (the moved note's arrival) */
        if (c.n && (r == 1u || sp_from(&trk[0], v, i, 0, 16) != SP_NONE)) {
            const step_t *s = r == 1u ? w : &trk[0].step[sp_from(&trk[0], v, i, 0, 16)];
            L->oct += c.note[0] != s->note[0];
        }
        L->rat += c.n && c.rat;
        L->vel += c.n && c.vel != w->vel;
        L->len += g != 64u;
    }
}
static void t_layers(void)
{
    lay_t a;
    uint32_t ok = 1, v;
    lead_layers(3, &a);
    ok &= !a.moved && !a.oct && !a.added && !a.rat && a.vel;
    lead_layers(12, &a);
    ok &= a.moved && !a.oct && !a.added && !a.rat;
    lead_layers(18, &a);
    ok &= !a.oct && !a.added;
    lead_layers(28, &a);
    ok &= a.moved && a.oct && !a.added && !a.rat;
    lead_layers(33, &a);
    ok &= !a.added;
    lead_layers(45, &a);
    ok &= a.oct && a.added && !a.rat;
    lead_layers(51, &a);
    ok &= !a.rat;
    lead_layers(62, &a);
    ok &= a.added && a.rat;
    {   /* ratchet hits: 2, at every SPICE (as the 60 % Ben heard first: "that level is what 100% should feel like") */
        uint32_t i, mh = 0;
        for (v = 52; v <= 100u; v++) {
            pt_set(PT_LEAD);
            mxt[0].spice = (uint8_t)v;
            for (i = 0; i < 16u; i++) {
                step_t c;
                uint8_t g;
                if (spice_step(&trk[0], i, &c, &g) && c.n && c.rat && (c.rat & 3u) + 1u > mh)
                    mh = (c.rat & 3u) + 1u;
            }
        }
        ok &= mh == 2u;
    }
    check(ok, "layers (synth): velocity from 1 %, nudges from 4, octaves from 18, added notes from 33, ratchets of 2 hits from 52");
    {   /* the drums, from the notes sent: hats and snares (ghosts below 40 of velocity), extras on other sounds, rolls */
        static const uint8_t KICK = 36;
        uint32_t ghost12 = 0, ghost25 = 0, x30 = 0, x40 = 0, roll50 = 0, roll60 = 0, disp10 = 0, n, i, okd;
        {   /* (the beat is all on 8ths: a hit moves from 40 %; one hat moved onto a 16th offbeat, from 4 %) */
            pt_set(PT_DRUM);
            dpat.vel[2][4] = 0, dpat.vel[3][4] = 90;
            drum_spice = 10;
            for (i = 0; i < 16u; i++)
                disp10 += sp_move(TDRUM, 10, i, 4, 16, 0) != i;
            for (i = 0; i < 16u; i++)
                disp10 += (sp_move(TDRUM, 39, i, 2, 16, 0) != i) * 100u;   /* (the snare, on 8ths: not below 40) */
        }
        for (v = 10; v <= 60u; v += 2u) {
            uint32_t gh = 0, xt = 0, rl = 0, dp;
            play(PT_DRUM, v, 2, 0, 0, 0);
            n = bar_evs(1, cur);
            stop();
            dp = ev_diff(ref[PT_DRUM], nref[PT_DRUM], cur, n, 0, 0);
            for (i = 0; i < n; i++) {
                uint32_t l;
                if (!cur[i].vel)
                    continue;
                for (l = 0; l < DRUM_LANES && LANE_NOTE[l] != cur[i].note; l++)
                    ;
                gh += cur[i].vel < 42u && cur[i].note != KICK;
                xt += l != 0u && l != 2u && l != 4u;
                {
                    uint32_t q;
                    for (q = i; q-- > 0u && cur[q].blk + blk_per_bar() / 16u > cur[i].blk;)
                        if (cur[q].vel && cur[q].note == cur[i].note)
                            rl++;
                }
            }
            (void)dp;
            if (v < 18u)
                ghost12 += gh;
            else if (v <= 26u)
                ghost25 += gh;
            if (v <= 32u)
                x30 += xt;
            else if (v <= 44u)
                x40 += xt;
            if (v < 52u)
                roll50 += rl;
            else
                roll60 += rl;
        }
        okd = disp10 >= 1u && disp10 < 100u && !ghost12 && ghost25 && !x30 && x40 && !roll50 && roll60;
        if (!okd)
            printf("  drums: nudged at 10 %% %u, ghosts <18 %u, 18..26 %u, extra sounds <=32 %u, 34..44 %u, rolls <=52 %u, >52 %u\n",
                   (unsigned)disp10, (unsigned)ghost12, (unsigned)ghost25, (unsigned)x30, (unsigned)x40, (unsigned)roll50,
                   (unsigned)roll60);
        check(okd, "layers (drums): hits off the 8ths nudged from 4 % (on 8ths from 40), ghosts from 18, extra hits on other sounds from 33, rolls and flams from 52");
    }
}

/* ---- scale, register, kick */
static int in_mask(uint32_t n, uint32_t mask, uint32_t root) { return (mask >> ((n + 120u - root) % 12u)) & 1u; }
static void t_scale(void)
{
    uint32_t v, i, ok = 1, okc = 1, seen = 0;
    for (v = 34; v <= 100u; v += 3u) {
        pt_set(PT_LEAD);                                /* C minor (C D Eb F G Ab Bb): the riff is in it */
        trk[0].p[P_SCALE] = 2, trk[0].p[P_ROOT] = 0;
        play(PT_LEAD, v, 2, 0, 0, 0);
        trk[0].p[P_SCALE] = 2;
        stop();
        for (i = 0; i < nev; i++)
            ok &= in_mask(ev[i].note, SCALE_MASK[2], 0);
        seen += nev;
    }
    for (v = 34; v <= 100u; v += 3u) {                  /* E dorian on a part whose notes are A C E (CHR otherwise) */
        pt_set(PT_CHORD);
        trk[2].p[P_SCALE] = 3, trk[2].p[P_ROOT] = 4;
        mxt[2].spice = (uint8_t)v;
        for (i = 0; i < 16u; i++) {
            step_t c;
            uint8_t g;
            if (spice_step(&trk[2], i, &c, &g) == 2u && c.n)
                ok &= in_mask(c.note[0], SCALE_MASK[3], 4);
        }
    }
    for (v = 34; v <= 100u; v += 3u) {                  /* CHR: the pattern's own notes (C Eb F G Bb) and the fifth of its lowest */
        uint32_t pcs = 1u << 0 | 1u << 3 | 1u << 5 | 1u << 7 | 1u << 10;
        play(PT_LEAD, v, 2, 0, 0, 0);
        stop();
        for (i = 0; i < nev; i++)
            okc &= (pcs >> (ev[i].note % 12u)) & 1u;
    }
    check(ok && okc && seen, "scale: every note SPICE plays is in the voice's scale (MIN, DOR), or on CHR among the pattern's own notes");
    {   /* register: lead C4..C5 (48..84 at most), bass Bb1..G2 (22.. no: never under 24, at most an octave over G2) */
        uint32_t okr = 1, lo = 127, hi = 0, blo = 127, bhi = 0, pt;
        for (pt = PT_LEAD; pt <= PT_BASS; pt++)
            for (v = 0; v <= 100u; v += 5u) {
                play(pt, v, 2, 0, 0, 0);
                stop();
                for (i = 0; i < nev; i++) {
                    uint32_t n = ev[i].note;
                    if (pt == PT_LEAD)
                        okr &= n >= 48u && n <= (v >= 75u ? 96u : 84u), lo = n < lo ? n : lo, hi = n > hi ? n : hi;
                    else
                        okr &= n >= 24u && n <= 55u, blo = n < blo ? n : blo, bhi = n > bhi ? n : bhi;
                }
            }
        printf("  register at SPICE 0..100: lead %u..%u (written 60..72), bass %u..%u (written 34..43)\n", (unsigned)lo,
               (unsigned)hi, (unsigned)blo, (unsigned)bhi);
        check(okr && hi > 72u && lo < 60u && blo < 34u && bhi > 43u,
              "register: octaves up and down, inside an octave of the part (two over from 75 %); the bass never above G3, never under C1");
    }
    {
        uint32_t okk = 1, moved = 0;
        for (v = 0; v <= 100u; v += 2u) {
            uint32_t n, j, kr = 0, kc = 0;
            ev_t kref[64], kcur[64];
            play(PT_DRUM, v, 2, 0, 0, 0);
            n = bar_evs(1, cur);
            stop();
            for (j = 0; j < nref[PT_DRUM]; j++)
                if (ref[PT_DRUM][j].note == 36u && ref[PT_DRUM][j].vel && kr < 64u)
                    kref[kr++] = ref[PT_DRUM][j];
            for (j = 0; j < n; j++)
                if (cur[j].note == 36u && cur[j].vel && kc < 64u)
                    kcur[kc++] = cur[j];
            for (j = 0; j < kc; j++)
                kcur[j].vel = j < kr ? kref[j].vel : 0;    /* (its velocity may vary: where it plays may not) */
            if (v < 80u)
                okk &= ev_same(kref, kr, kcur, kc);
            else
                moved += !ev_same(kref, kr, kcur, kc);
        }
        check(okk && moved, "kick: on the beat exactly as written below 80 % (its velocity may vary); from 80 % it may move or be added");
    }
}

/* ---- ratchets sparingly, the 8ths first (Ben, 29 Nov 2026: "the ratchets are too much, they should be limited to one or two
 * per bar at 100%"; "preferring 1/8 note steps, then 16ths") */
static uint32_t ev_step(uint32_t blk) { return (blk * 16u + blk_per_bar() / 32u) / blk_per_bar() % 16u; }
static void t_sparing(void)
{
    uint32_t pt, v, okr = 1, ok8 = 1, rat100 = 0, ev8 = 0, odd = 0, ev8t = 0, oddt = 0, pe[PT_N] = {0}, po[PT_N] = {0};
    for (pt = 0; pt < PT_N; pt++)
        for (v = 0; v <= 100u; v++) {
            static uint8_t seen[16][128], refon[16], refnt[16][128];
            uint32_t n, i, bar, cap = v < 52u ? 0u : v < 70u ? 1u : 2u;
            play(pt, v, 3, 0, 0, 0);
            stop();
            for (bar = 1; bar < 3u; bar++) {            /* every bar: steps with a note played twice or more */
                uint32_t rats = 0, st;
                n = bar_evs(bar, cur);
                memset(seen, 0, sizeof seen);
                for (i = 0; i < n; i++)
                    if (cur[i].vel && seen[ev_step(cur[i].blk)][cur[i].note] < 255u)
                        seen[ev_step(cur[i].blk)][cur[i].note]++;
                for (st = 0; st < 16u; st++) {
                    uint32_t k, r = 0;
                    for (k = 0; k < 128u; k++) {
                        r |= seen[st][k] > 1u;
                        okr &= seen[st][k] <= 2u;       /* (2 hits, never more) */
                    }
                    rats += r;
                }
                okr &= rats <= cap;
                if (v == 100u)
                    rat100 += rats != 0u;
            }
            n = bar_evs(1, cur);                        /* the notes on steps the pattern leaves empty: 8ths or offbeats */
            memset(refon, 0, sizeof refon);                 /* (a synth voice: steps with no note; the drums: a sound's) */
            memset(refnt, 0, sizeof refnt);
            for (i = 0; i < nref[pt]; i++)
                if (ref[pt][i].vel)
                    refon[ev_step(ref[pt][i].blk)] = 1, refnt[ev_step(ref[pt][i].blk)][ref[pt][i].note] = 1;
            memset(seen, 0, sizeof seen);
            for (i = 0; i < n; i++) {
                uint32_t st = ev_step(cur[i].blk);
                if (!cur[i].vel || (pt == PT_DRUM ? refnt[st][cur[i].note] : refon[st]) || seen[st][cur[i].note]++)
                    continue;
                if (st & 1u) {
                    po[pt]++;
                    odd++, oddt += v >= 90u;
                    ok8 &= v >= 40u;
                } else {
                    pe[pt]++;
                    ev8++, ev8t += v >= 90u;
                }
            }
        }
    printf("  notes SPICE puts on empty steps, 0..100 %%: on 8ths %u, on 16th offbeats %u; at 90..100 %%: %u / %u\n",
           (unsigned)ev8, (unsigned)odd, (unsigned)ev8t, (unsigned)oddt);
    for (pt = 0; pt < PT_N; pt++)
        printf("    %s: %u / %u\n", PT_NAME[pt], (unsigned)pe[pt], (unsigned)po[pt]);
    check(okr && rat100 == 2u * PT_N, "ratchets: 2 hits; none below 52 %, at most one a bar, two from 70 %, never three (drums: rolls and flams, all sounds)");
    check(ok8 && oddt && oddt * 100u <= (ev8t + oddt) * 40u && odd * 100u <= (ev8 + odd) * 35u,
          "8ths first: below 40 % everything moved or added lands on an 8th; offbeats used above it, under 40 % of it at the top");
}

/* ---- stuck notes */
static void t_stuck(void)
{
    uint32_t pt, v, ok = 1, bal = 1;
    static int32_t o[2u * CTL];
    for (pt = 0; pt < PT_N; pt++)
        for (v = 0; v <= 100u; v += 5u) {
            uint32_t b, k, ch, n;
            play(pt, v, 2, 0, 0, 0);
            if (pt == PT_DRUM)
                steps_clear(TDRUM);
            else
                steps_clear(&trk[pt]);
            for (b = 0; b < blk_per_bar() / 8u; b++) {  /* two steps on */
                mix_block(o, CTL);
                drain(b);
            }
            if (pt != PT_DRUM)
                for (k = 0; k < NVOICE; k++)
                    ok &= !trk[pt].v[k].gate;
            for (ch = 0; ch < 16u; ch++)
                for (n = 0; n < 128u; n++)
                    bal &= ons[ch][n] == offs[ch][n];
            stop();
        }
    check(ok && bal, "stuck: the pattern emptied while SPICE plays (ratchets, rolls, moved notes): every voice let go, every MIDI note ended");
}

/* ---- the written pattern, conditions, locks */
static void t_written(void)
{
    uint32_t ok = 1, v, i, pt;
    for (pt = 0; pt < PT_N; pt++) {
        step_t keep[NSTEP];
        dpat_t dk;
        play(pt, 100, 1, 0, 0, 0);
        memcpy(keep, trk[pt < PT_DRUM ? pt : 0].step, sizeof keep);
        memcpy(&dk, &dpat, sizeof dk);
        song.rec = (uint8_t)(1u << pt_ti(pt));          /* (recording armed: SPICE's notes are never written) */
        {
            static int32_t o[2u * CTL];
            uint32_t b;
            for (b = 0; b < 2u * blk_per_bar(); b++)
                mix_block(o, CTL);
        }
        song.rec = 0;
        ok &= !memcmp(keep, trk[pt < PT_DRUM ? pt : 0].step, sizeof keep) && !memcmp(&dk, &dpat, sizeof dk);
        stop();
    }
    check(ok, "written: playing at 100 %, recording armed, no step and no drum trig changes (SPICE is never written)");
    {   /* a FILL step on a note outside the scale: never heard with no fill, at any SPICE (not moved, not octaved out) */
        uint32_t okc = 1;
        for (v = 0; v <= 100u; v += 5u) {
            pt_set(PT_LEAD);
            trk[0].p[P_SCALE] = 2, trk[0].p[P_ROOT] = 0;
            trk[0].step[9].time = ST_NOTE, trk[0].step[9].n = 1, trk[0].step[9].note[0] = 66, trk[0].step[9].vel = 100;   /* F# */
            step_fill_set(&trk[0], 9, FC_FILL);
            mxt[0].spice = (uint8_t)v;
            {
                static int32_t o[2u * CTL];
                uint32_t b;
                nev = 0;
                mo_r = mo_w;
                transport_req = 1;
                for (b = 0; b < 2u * blk_per_bar(); b++) {
                    mix_block(o, CTL);
                    drain(b);
                }
            }
            stop();
            for (i = 0; i < nev; i++)
                okc &= ev[i].note % 12u != 6u;
        }
        check(okc, "conditions: a FILL step stays silent with no fill at every SPICE (its condition kept, not moved)");
    }
    {   /* a lock on step 2 (cutoff 10): in force on its step at 100 %, as at 0 */
        uint32_t okl = 1;
        for (v = 0; v <= 100u; v += 50u) {
            static int32_t o[2u * CTL];
            uint32_t b, seen = 0;
            pt_set(PT_LEAD);
            lock_set(&trk[0], 2, P_FCUT, 10);
            mxt[0].spice = (uint8_t)v;
            transport_req = 1;
            for (b = 0; b < blk_per_bar(); b++) {
                mix_block(o, CTL);
                if (trk[0].seq_idx == 2u)
                    seen |= trk[0].p[P_FCUT] == 10 ? 1u : 2u;
            }
            stop();
            okl &= seen == 1u;
        }
        check(okl, "locks: a step's lock is in force on its step at any SPICE");
    }
}

/* ---- projects */
static void t_project(void)
{
    static project_t w;
    uint8_t b[46];
    uint32_t ok = 1, pos;
    host_tracks_init();
    mxt[0].spice = 0, mxt[1].spice = 37, mxt[2].spice = 100, drum_spice = 64;
    proj_capture(&w);
    host_tracks_init();
    drum_spice = 0;
    proj_apply(&w.c, 1);
    ok &= mxt[0].spice == 0 && mxt[1].spice == 37 && mxt[2].spice == 100 && drum_spice == 64;
    check(ok, "project: each voice's SPICE and the drums' come back as stored");
    /* a project from before: layout 2 with SPICE 127 and DICE #174, SPICE 64 and DICE 0; layout 1 with 127; a core with no
     * drum SPICE (its LFO 2 WAVE id: the default) */
    memset(b, 0, sizeof b);
    b[7] = MXL2;
    pos = 0;
    mxb_put(b, &pos, 3, 4), mxb_put(b, &pos, 1, 2), mxb_put(b, &pos, 127, 7), mxb_put(b, &pos, 174, 14), mxb_put(b, &pos, 0, 5);
    mx_unpack(b, 0);
    ok = mxt[0].spice == 100u && mxt[0].l2sync == 3;
    memset(b, 0, sizeof b);
    b[7] = MXL2;
    pos = 0;
    mxb_put(b, &pos, 0, 4), mxb_put(b, &pos, 1, 2), mxb_put(b, &pos, 64, 7), mxb_put(b, &pos, 0, 14), mxb_put(b, &pos, 0, 5);
    mx_unpack(b, 1);
    ok &= mxt[1].spice == 50u;
    memset(b, 0, sizeof b);
    b[2] = 0, b[3] = 1, b[4] = 127, b[5] = 0x0F, b[6] = 0x27;    /* (layout 1: DICE 9999) */
    mx_unpack(b, 2);
    ok &= mxt[2].spice == 100u;
    mx_pack(b, 1);
    mxt[1].spice = 0;
    mx_unpack(b, 1);
    ok &= mxt[1].spice == 50u;
    w.c.d.p[PROJ_DSPICE] = TP[PROJ_DSPICE].def;
    w.c.sum = proj_sum(&w.c);
    drum_spice = 33;
    proj_apply(&w.c, 1);
    ok &= drum_spice == 0u;
    check(ok, "old projects: SPICE 0..127 read as a percentage (127: 100 %), their DICE ignored; no drum SPICE stored: 0 %");
}

/* ---- the cost: spice_step a step, the drums' step (host ns, printed) */
static void t_cost(void)
{
    uint32_t i, k;
    uint64_t t0;
    volatile uint32_t sink = 0;
    pt_set(PT_LEAD);
    mxt[0].spice = 100;
    t0 = now_ns();
    for (k = 0; k < 2000u; k++)
        for (i = 0; i < 16u; i++) {
            step_t c;
            uint8_t g;
            sink += spice_step(&trk[0], i, &c, &g);
        }
    printf("  cost on the host: a synth step at 100 %% %.0f ns", (double)(now_ns() - t0) / 32000.0);
    pt_set(PT_DRUM);
    drum_spice = 100;
    t0 = now_ns();
    for (k = 0; k < 2000u; k++)
        for (i = 0; i < 16u; i++) {
            uint32_t l, used = dt_mask(0) | dt_mask(4) | dt_mask(2);
            for (l = 0; l < DRUM_LANES; l++)
                sink += sp_move(TDRUM, 100, i, l, 16, 0) + sp_from(TDRUM, 100, i, l, 16) + dsp_add(100, i, l, 16, used);
        }
    printf(", a drum step (16 sounds) %.0f ns (once a step, not a sample)\n", (double)(now_ns() - t0) / 32000.0);
    (void)sink;
}

/* ---- the previews */
static void wav_one(const char *dir, uint32_t pt, uint32_t v)
{
    static int32_t o[2u * CTL];
    char path[512];
    FILE *f;
    uint32_t b, nb = blk_per_bar() * 4u;
    snprintf(path, sizeof path, "%s/%s_%03u.wav", dir, pt == PT_DRUM ? "drums" : "synth", (unsigned)v);
    f = fopen(path, "wb");
    if (!f)
        return;
    pt_set(pt);
    if (pt == PT_LEAD) {                                /* (a plucky JUNO: short release, some decay) */
        trk[0].p[P_LEVEL] = 100;
        trk[0].p[P_ATK] = 0, trk[0].p[P_DEC] = 50, trk[0].p[P_SUS] = 60, trk[0].p[P_REL] = 20;
        trk[0].p[P_SCALE] = 2, trk[0].p[P_ROOT] = 0;
    }
    sp_set(pt, v);
    song.g[G_MIDI] = 0;
    transport_req = 1;
    wav_hdr(f, nb * CTL);
    for (b = 0; b < nb; b++) {
        uint32_t i;
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            wav_put(f, o[2u * i], o[2u * i + 1u]);
    }
    fclose(f);
    stop();
}

int main(int argc, char **argv)
{
    t_zero();
    t_restore();
    t_same();
    t_growth();
    t_layers();
    t_scale();
    t_sparing();
    t_stuck();
    t_written();
    t_project();
    t_cost();
    if (argc > 1) {
        uint32_t v;
        mkdir(argv[1], 0755);
        for (v = 0; v <= 100u; v += 20u) {
            wav_one(argv[1], PT_LEAD, v);
            wav_one(argv[1], PT_DRUM, v);
        }
        printf("  previews: %s/synth_000.wav .. synth_100.wav, drums_000.wav .. drums_100.wav\n", argv[1]);
    }
    printf(fails ? "spice: %d FAILED\n" : "spice: all ok\n", fails);
    return fails;
}
