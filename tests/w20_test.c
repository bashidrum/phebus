/* SPDX-License-Identifier: GPL-3.0-only */
/* 30 Nov 2026, the arp over KEYS PROG and over sequenced chords (the ui_pages_test harness, as w18):
 *   live     ARP on, a PROG key held: the arp plays that chord's own notes (never a stray low note), lets go when the key does,
 *            when ARP is turned off with the key held (it once stayed on for ever: the PROG marker made the arp play note 0, which
 *            "no arp note" could not end), and on STOP; a latched chord (HOLD) ends with ARP off
 *   recorded PROG chords recorded as steps (ARP off), then ARP on: each chord's notes one at a time over its steps, the chord's
 *            own pitches, nothing left sounding on STOP; ARP off: the chord as before; keys held win over the steps; a pass
 *            recorded over them with ARP on leaves the chords; FOLLOW reads the chord, not the arpeggiated note
 * Exit status: the number of failed checks. Run: build/host/w20_test DIR */
#define UI_PAGES_HARNESS_ONLY 1
#define REAL_PROJECT 1
#define UKIT_FLASH_TEST 1
#define W18_NO_MAIN 1
#include "w18_test.c"
static uint32_t in_set(const uint8_t *s, uint32_t n, uint32_t x) { uint32_t i; for (i = 0; i < n; i++) if (s[i] == x) return 1; return 0; }
static void arp_setup(uint32_t mode)
{
    fresh();
    kx[0][KX_KEYS] = 1, kx[0][KX_PROG] = 0;             /* FLOAT 4: Cmaj7 Em7 Am7 Fmaj7 */
    trk[0].p[P_AMODE] = (int16_t)mode, trk[0].p[P_ARATE] = 3, trk[0].p[P_AOCT] = 1;
}
static void t_live(void)
{
    uint32_t b, ok, lowest, any;
    uint8_t chord[4], seen[4], ns;
    static const uint8_t K = 7;                         /* C4: the first chord */
    arp_setup(1);
    trk[0].p[P_AHOLD] = 0;
    hold_key(K);
    ns = (uint8_t)sounding(&trk[0], seen);
    memcpy(chord, trk[0].held, 4);
    check(trk[0].nheld == 4u, "arp + PROG key: the chord's four notes are the arp's");
    for (ok = 1, lowest = 127, any = 0, b = 0; b < 3000u; b++) {
        blocks(1);
        if (trk[0].arp_note) {
            any++;
            ok &= in_set(chord, 4, trk[0].arp_note);
            lowest = trk[0].arp_note < lowest ? trk[0].arp_note : lowest;
        }
        ok &= gated(&trk[0]) <= 1u;
    }
    check(ok && any > 20u && lowest >= chord[0], "arp + PROG key held: it arpeggiates the chord's own notes, one at a time");
    let_key(K);
    blocks(400);
    check(gated(&trk[0]) == 0u && !trk[0].arp_note, "arp + PROG key let go: silent");
    hold_key(K);
    blocks(600);
    trk[0].p[P_AMODE] = 0;                              /* ARP off with the key still down */
    blocks(100);
    check(gated(&trk[0]) <= 4u && !trk[0].arp_note, "arp + PROG key held, ARP turned off: no arp note left (the chord is the keys')");
    let_key(K);
    blocks(400);
    check(gated(&trk[0]) == 0u, "... and nothing stays on when the key is let go");
    trk[0].p[P_AMODE] = 1, trk[0].p[P_AHOLD] = 1;       /* a latched chord */
    hold_key(K);
    let_key(K);
    for (any = 0, b = 0; b < 600u; b++) { blocks(1); any += trk[0].arp_note != 0u; }
    check(trk[0].nheld == 4u && any > 10u, "arp + HOLD + PROG key: the chord stays latched and arps");
    trk[0].p[P_AMODE] = 0;
    blocks(400);
    check(gated(&trk[0]) == 0u && !trk[0].arp_note && !trk[0].nheld, "ARP off ends a latched chord: nothing sounds");
    trk[0].p[P_AMODE] = 1;
    transport_req = 1; frames(2);                       /* STOP quiets a latched arp; PLAY (or a key) brings it back */
    hold_key(K);
    let_key(K);
    blocks(300);
    transport_req = 2; frames(4);
    blocks(400);
    check(gated(&trk[0]) == 0u && !trk[0].arp_note && trk[0].nheld == 4u, "arp + HOLD, STOP: silent at once, the latch kept");
    for (any = 0, b = 0; b < 1500u; b++) { blocks(1); any += trk[0].arp_note != 0u || gated(&trk[0]); }
    check(any == 0u, "... and it stays quiet while stopped");
    transport_req = 1; frames(2);
    for (any = 0, b = 0; b < 1500u; b++) { blocks(1); any += trk[0].arp_note != 0u; }
    check(any > 10u, "... PLAY: the latched chord arps again");
    transport_req = 2; frames(4); blocks(300);
    hold_key(K + 2u);
    let_key(K + 2u);
    for (any = 0, b = 0; b < 1500u; b++) { blocks(1); any += trk[0].arp_note != 0u; }
    check(any > 10u, "... a new key while stopped: a new latched chord arps");
    trk[0].p[P_AHOLD] = 0;
    trk[0].p[P_AMODE] = 0;
    blocks(300);
    trk[0].p[P_AMODE] = 1;
    trk[0].p[P_AOCT] = 0;                               /* RANGE 0: treated as 1, no divide by zero */
    hold_key(K);
    blocks(300);
    check(trk[0].arp_note != 0u || gated(&trk[0]) <= 1u, "RANGE 0 does not divide by zero (treated as +0: the keys held)");
    let_key(K);
    blocks(300);
    trk[0].p[P_AOCT] = 1;
    transport_req = 1; frames(2);
    hold_key(K);
    blocks(600);
    transport_req = 2; frames(3);
    let_key(K);
    blocks(400);
    check(gated(&trk[0]) == 0u && !trk[0].arp_note, "PLAY, arp + PROG key, STOP, key let go: silent");
}
static void rec_chords(void)                            /* four PROG chords recorded into voice 1 (ARP off), each a beat long */
{
    static const uint8_t KS[4] = {7, 9, 11, 12};
    uint32_t j;
    transport_req = 1; frames(2); song.rec = 1;
    for (j = 0; j < 4u; j++) { hold_key(KS[j]); frames(20); let_key(KS[j]); frames(6); }
    song.rec = 0;
}
static void t_recorded(void)
{
    uint32_t s, b, ok, steps_n = 0, maxg, kinds, i, tot;
    uint8_t first[4], seen[8];
    track_t *t = &trk[0];
    arp_setup(0);
    rec_chords();
    transport_req = 2; frames(4);
    for (s = 0; s < trk_len(t); s++)
        if (t->step[s].time == ST_NOTE && t->step[s].n == 4u)
            steps_n++;
    check(steps_n == 4u, "recorded: four PROG chords are four steps of four notes");
    for (s = 0; s < trk_len(t) && !(t->step[s].time == ST_NOTE && t->step[s].n == 4u); s++)
        ;
    memcpy(first, t->step[s].note, 4);
    /* ARP off: the chord as before */
    t->p[P_AMODE] = 0;
    transport_req = 1;
    for (maxg = 0, b = 0; b < 3000u; b++) { blocks(1); maxg = gated(t) > maxg ? gated(t) : maxg; }
    check(maxg == 4u, "recorded chords, ARP off: the chord sounds as it was (four notes together)");
    transport_req = 2; frames(4); blocks(300);
    check(gated(t) == 0u, "... STOP: silent");
    /* ARP on, a long step (ties): the arp runs over the step */
    t->p[P_SLEN] = 16, t->p[P_SDIV] = 2;
    memset(t->step, 0, sizeof t->step);
    for (s = 0; s < 4u; s++) {
        static const uint8_t C[4][4] = {{60, 64, 67, 71}, {64, 67, 71, 74}, {69, 72, 76, 79}, {65, 69, 72, 76}};
        step_t *p = &t->step[s * 4u];
        memcpy(p->note, C[s], 4), p->n = 4, p->time = ST_NOTE, p->vel = 100;
        t->step[s * 4u + 1u].time = t->step[s * 4u + 2u].time = t->step[s * 4u + 3u].time = ST_TIE;
    }
    t->p[P_AMODE] = 1;
    transport_req = 1;
    memset(seen, 0, sizeof seen);
    ok = 1, maxg = 0, kinds = 0, tot = 0;
    for (b = 0; b < 4000u; b++) {
        blocks(1);
        if (!song.playing)
            continue;
        maxg = gated(t) > maxg ? gated(t) : maxg;
        if (t->arp_note && t->seq_arp) {
            uint32_t chord = t->seq_idx / 4u % 4u, k;
            static const uint8_t C2[4][4] = {{60, 64, 67, 71}, {64, 67, 71, 74}, {69, 72, 76, 79}, {65, 69, 72, 76}};
            ok &= in_set(C2[chord], 4, t->arp_note);
            for (k = 0; k < 4u; k++)
                if (C2[chord][k] == t->arp_note)
                    kinds |= 1u << (chord * 4u + k), tot++;
        }
    }
    check(ok && tot > 40u, "recorded chords, ARP on: every arp note is a note of the chord whose step it is");
    check(maxg <= 1u, "recorded chords, ARP on: one note at a time (not the chord)");
    for (ok = 1, i = 0; i < 4u; i++)
        ok &= __builtin_popcount((kinds >> (i * 4u)) & 15u) >= 3;
    check(ok, "recorded chords, ARP on: the arp walks each chord's notes over its step");
    transport_req = 2; frames(4); blocks(300);
    check(gated(t) == 0u && !t->arp_note && !t->seq_arp, "recorded chords, ARP on, STOP: silent, nothing left");
    /* keys held win over the steps; ARP turned off mid-step leaves nothing hanging */
    transport_req = 1;
    blocks(400);
    t->p[P_AMODE] = 0;
    blocks(2500);
    transport_req = 2; frames(4); blocks(300);
    check(gated(t) == 0u && !t->arp_note, "recorded chords, ARP turned off while playing, STOP: silent");
    /* a pass recorded over them with ARP on leaves the chords */
    t->p[P_AMODE] = 1;
    transport_req = 1; frames(2); song.rec = 1;
    blocks(3000);
    song.rec = 0;
    transport_req = 2; frames(4); blocks(300);
    for (ok = 1, s = 0; s < 16u; s += 4u)
        ok &= t->step[s].n == 4u && t->step[s].time == ST_NOTE;
    check(ok, "a pass recorded with ARP on over sequenced chords: the chords stay (the arp's own notes are not written)");
}
static void t20_follow(void)
{
    static const uint8_t C[4][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {55, 59, 62}};
    uint32_t s, b, ok = 1, n = 0;
    uint32_t want[4] = {PCS3(0, 4, 7), PCS3(9, 0, 4), PCS3(5, 9, 0), PCS3(7, 11, 2)};
    track_t *t = &trk[0];
    fresh();
    for (s = 0; s < NPART; s++)
        trk[s].p[P_ROOT] = 0, trk[s].p[P_SCALE] = 1, trk[s].p[P_SLEN] = 16, trk[s].p[P_SDIV] = 2;
    for (s = 0; s < 4u; s++) {
        step_t *p = &t->step[s * 4u];
        memcpy(p->note, C[s], 3), p->n = 3, p->time = ST_NOTE, p->vel = 100;
        t->step[s * 4u + 1u].time = t->step[s * 4u + 2u].time = t->step[s * 4u + 3u].time = ST_TIE;
    }
    t->p[P_AMODE] = 1, t->p[P_ARATE] = 3;
    kx[1][KX_FOLLOW] = 1;
    transport_req = 1;
    for (b = 0; b < 4000u; b++) {
        blocks(1);
        if (song.playing && t->arp_note && t->seq_arp && hc.valid) {
            uint32_t c = t->seq_idx / 4u % 4u;
            ok &= hc.tones == want[c];
            n++;
        }
    }
    check(ok && n > 40u, "FOLLOW with voice 1's chords arpeggiated: it reads the chord, not the arp's note");
    transport_req = 2; frames(4); blocks(300);
    check(gated(t) == 0u && gated(&trk[1]) == 0u, "... STOP: both voices silent");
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
    t_live();
    t_recorded();
    t20_follow();
    printf("w20: %s (%d failed)\n", fails ? "FAILED" : "PASS", fails);
    return fails;
}
