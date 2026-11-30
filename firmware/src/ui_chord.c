/* SPDX-License-Identifier: GPL-3.0-only */
/* THE CHORD TOOLS' SCREENS (29 Nov 2026; seq.c harmony.c). Included by ui_draw.c.
 *   KEY, KEY 2  the chord the voice sounds, top right: its numeral and name ("vi  Am9"), so the shape of a loop is learnt as it
 *               is played (Ben: "bake into me what a cool unresolving french touch chord sequence should feel like")
 *   PROG        (Ben's pick "Loop shapes on the keys") the progression: its name and group (a B-SIDE: what it does), its
 *               chords as tiles in key order, numerals, the one playing lit; under them the chord, large
 *   FOLLOW      what voice 1 sounds now, large; the chord the lines are written over; the twelve notes from the key's root, as
 *               CLASH lets them land (chord notes in voice 1's colour, the others allowed in grey, the rest dark) and the
 *               note BASS sends the root to (a white bar)
 * Chord names need lower case (Am, not AM): the screen font has none, so the few the names use are drawn here (a b d i j m s u
 * v, and a slashed o), in the font's own 12 x 16 cell */
static const uint8_t LC_CH[11] = "abdijmsuv\xf8";
static const uint8_t LC_GL[10][16] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0x06, 0x7E, 0xC6, 0xC6, 0xCE, 0x76, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0xC0, 0xC0, 0xC0, 0xFC, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xFC, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x06, 0x06, 0x06, 0x7E, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7E, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x30, 0x00, 0x00, 0x70, 0x30, 0x30, 0x30, 0x30, 0x30, 0x78, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x0C, 0x00, 0x00, 0x1C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0xCC, 0x78, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0xEC, 0xD6, 0xD6, 0xD6, 0xD6, 0xD6, 0xD6, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0xC0, 0xC0, 0x7C, 0x06, 0x06, 0xFC, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7E, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0x6C, 0x6C, 0x38, 0x38, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x02, 0x7C, 0xCE, 0xCE, 0xD6, 0xE6, 0xE6, 0x7C, 0x80, 0x00, 0x00, 0x00},
};
static int32_t hm_tw(const char *s, uint32_t sc) { return (int32_t)(8u * str_len(s) - (str_len(s) ? 1u : 0u)) * (int32_t)sc; }
/* s at x, y (its cell's top), sc times the font's size: the font's letters, these lower case ones; the end x */
static int32_t hm_text(int32_t x, int32_t y, uint32_t sc, const char *s, uint16_t c)
{
    for (; *s; s++, x += 8 * (int32_t)sc) {
        uint32_t ch = (uint8_t)*s, i, gx, gy;
        for (i = 0; i < 10u && LC_CH[i] != ch; i++)
            ;
        if (i < 10u) {
            for (gy = 0; gy < 16u; gy++)
                for (gx = 0; gx < 8u; gx++)
                    if ((LC_GL[i][gy] >> (7u - gx)) & 1u)
                        cv_rect(x + (int32_t)(gx * sc), y + (int32_t)(gy * sc), (int32_t)sc, (int32_t)sc, c);
        } else {
            uint32_t gi = glyph(&FONT_S, ch), w = FONT_S.bw[gi];
            const uint8_t *gd = FONT_S.data + FONT_S.off[gi];
            for (gy = 0; gy < FONT_S.h; gy++)
                for (gx = 0; gx < w; gx++) {
                    uint32_t b = gy * w + gx;
                    if ((gd[b >> 3] >> (7u - (b & 7u))) & 1u)
                        cv_rect(x + ((int32_t)gx - FONT_S.pad) * (int32_t)sc, y + (int32_t)(gy * sc), (int32_t)sc, (int32_t)sc, c);
                }
        }
    }
    return x;
}

/* ---- what a voice sounds: its chord (two notes or more; its arp's chord while it arps), the last one kept */
static uint16_t ch_pcs[NPART];
static uint8_t ch_lo[NPART], ch_on[NPART], ch_pos[NPART];
static void chord_look(uint32_t ti)
{
    const track_t *t = &trk[ti % NPART];
    uint32_t i, pcs = 0, lo = 127, n = 0;
    if (t->p[P_AMODE] && t->nheld) {
        for (i = 0; i < t->nheld && i < 16u; i++, n++)
            pcs |= 1u << (t->held[i] % 12u), lo = t->held[i] < lo ? t->held[i] : lo;
    } else if (t->p[P_AMODE] && t->seq_arp) {            /* (a sequenced chord the arp plays: the chord) */
        for (i = 0; i < t->seq_n && i < 4u; i++, n++)
            pcs |= 1u << (t->seq_notes[i] % 12u), lo = t->seq_notes[i] < lo ? t->seq_notes[i] : lo;
    } else {
        for (i = 0; i < NVOICE; i++)
            if (t->v[i].active && t->v[i].gate && !((pcs >> (t->v[i].note % 12u)) & 1u)) {
                pcs |= 1u << (t->v[i].note % 12u), n++;
                lo = t->v[i].note < lo ? t->v[i].note : lo;
            }
    }
    ch_on[ti % NPART] = (uint8_t)(n >= 2u);
    if (n >= 2u)
        ch_pcs[ti % NPART] = (uint16_t)pcs, ch_lo[ti % NPART] = (uint8_t)lo;
}
/* the numeral and the name of the chord pcs over lowest note lo, in t's key: "vi" and "Am9" */
static void chord_words(const track_t *t, uint32_t pcs, uint32_t lo, char *num, char *nm)
{
    uint32_t r = lo & 0x80u ? lo & 15u : hm_root(pcs, lo), kr = (uint32_t)t->p[P_ROOT] % 12u;   /* (lo | 0x80: the root known) */
    hm_numeral(r, hm_quality(hm_rot(pcs, r)), kr, num);
    hm_name(pcs, r, kr, (uint32_t)hm_minor(scale_mask(t)), nm);
}
/* the progression's chord j on t (as KEYS PROG plays it, at C4): its pitch classes and lowest note */
static uint32_t prog_pcs(const track_t *t, uint32_t ti, uint32_t j, uint32_t *lo)
{
    uint8_t o[4];
    uint32_t ped, k = hp_chord(t, ti, j, 0, 0, o, &ped), i, pcs = 0;
    *lo = 0x80u | (k ? o[0] % 12u : 0u);                /* (as built, its root first: the root known, not guessed) */
    for (i = 0; i < k; i++)
        pcs |= 1u << (o[i] % 12u);
    return pcs;
}
/* where voice ti is in its progression: the key last played, or the chord sounding found in it (a recorded loop) */
static uint32_t prog_pos(uint32_t ti, uint32_t n)
{
    const track_t *t = &trk[ti % NPART];
    uint32_t j, lo;
    if (ch_on[ti] && !(kx[ti][KX_KEYS] && hp_last[ti] < n && prog_pcs(t, ti, hp_last[ti], &lo) == ch_pcs[ti]))
        for (j = 1; j <= n; j++) {
            uint32_t q = (ch_pos[ti] + j) % n;
            if (prog_pcs(t, ti, q, &lo) == ch_pcs[ti]) {
                ch_pos[ti] = (uint8_t)q;
                return q;
            }
        }
    if (hp_last[ti] < n)
        ch_pos[ti] = hp_last[ti];
    return ch_pos[ti] < n ? ch_pos[ti] : 0u;
}
static uint32_t chord_sig(void)                         /* what these screens show, for the graph's signature */
{
    uint32_t ti = song.sel % NPART, h = (uint32_t)ch_pcs[ti] * 31u + ch_on[ti] * 7u + hp_last[ti] * 131u + ch_pos[ti] * 977u, i;
    for (i = 0; i < KX_N; i++)
        h = (h ^ (uint32_t)kx[ti][i]) * 16777619u;
    if (cur_page()->graph == GR_FOLLOW)
        h ^= (uint32_t)ch_pcs[0] * 40503u + ch_on[0] * 3u + hc.ref * 7919u + hc.ped[0] * 13u + hc.ped[2] * 17u;
    return h;
}
/* a chord's numeral and name, centred on cx at size sc: "vi  Am9" */
static void chord_line(int32_t cx, int32_t y, uint32_t sc, const char *num, const char *nm, uint16_t c)
{
    int32_t w = hm_tw(num, sc) + 16 * (int32_t)sc + hm_tw(nm, sc), x = cx - w / 2;
    x = hm_text(x, y, sc, num, c);
    hm_text(x + 16 * (int32_t)sc - (int32_t)sc, y, sc, nm, c);
}

/* KEY, KEY 2: the chord the voice sounds (or sounded last, grey), top right, over the sound's name's line */
static void graph_scale_chord(const track_t *t)
{
    uint32_t ti = song.sel % NPART;
    char num[8], nm[10];
    if (is_drum(t) || !(t->p[P_CHORD] || kx[ti][KX_KEYS]) || !ch_pcs[ti])
        return;
    chord_words(t, ch_pcs[ti], ch_lo[ti], num, nm);
    {
        int32_t w = hm_tw(num, 1) + 16 + hm_tw(nm, 1), x = 236 - w;
        cv_rect(x - 4, 0, 240 - x + 4, 18, C_BLACK);
        x = hm_text(x, 2, 1, num, ch_on[ti] ? C_WHITE : TE_G3);
        hm_text(x + 15, 2, 1, nm, ch_on[ti] ? TE_COL[ti] : TE_G3);
    }
}

/* PROG: the progression, its chords as tiles (one row up to five, else two), the one playing lit, its name large under them */
static void graph_prog(const track_t *t)
{
    uint32_t ti = song.sel % NPART, minor, ped, n, j, cols, pos, lo, pcs;
    uint8_t c[HP_MAXN];
    uint16_t col = TE_COL[ti];
    char num[8], nm[10];
    int32_t tw, th, y0;
    n = hp_get((uint32_t)kx[ti][KX_PROG], (uint32_t)kx[ti][KX_BSIDE], c, &minor, &ped);
    if (kx[ti][KX_BSIDE]) {
        cv_text(4, 2, &FONT_S, hbs_why((uint32_t)kx[ti][KX_BSIDE], minor), col);
    } else {
        const char *g = HG_NAME[HPROG[kx[ti][KX_PROG] % NHPROG].grp % HG_N];
        cv_text(4, 2, &FONT_S, N_PROG[kx[ti][KX_PROG] % NHPROG], col);
        cv_text(236 - text_w(&FONT_S, g), 2, &FONT_S, g, TE_G3);
    }
    if (!kx[ti][KX_KEYS] && !t->p[P_CHORD])            /* (the strip's place: what turns the keys to it) */
        te_text_c(120, 22, "KNOB 1 KEYS: PROG PLAYS IT", TE_G3);
    pos = prog_pos(ti, n);
    cols = n <= 5u ? n : (n + 1u) / 2u;
    th = n <= 5u ? 22 : 16;
    tw = (232 - ((int32_t)cols - 1) * 4) / (int32_t)cols;
    y0 = n <= 5u ? 52 : 46;
    for (j = 0; j < n; j++) {
        int32_t x = 4 + (int32_t)(j % cols) * (tw + 4), y = y0 + (int32_t)(j / cols) * (th + 3);
        int on = j == pos && kx[ti][KX_KEYS];
        pcs = prog_pcs(t, ti, j, &lo);
        chord_words(t, pcs, lo, num, nm);
        cv_rect(x, y, tw, th, on ? col : TE_G1);
        hm_text(x + (tw - hm_tw(num, 1)) / 2, y + (th - 16) / 2 - 1, 1, num, on ? C_BLACK : j == pos ? col : TE_G4);
    }
    if (ch_on[ti] && !kx[ti][KX_KEYS]) {                /* (KEYS OPEN: what the keys sound) */
        chord_words(t, ch_pcs[ti], ch_lo[ti], num, nm);
    } else {
        pcs = prog_pcs(t, ti, pos, &lo);
        chord_words(t, pcs, lo, num, nm);
    }
    chord_line(120, 80, 2, num, nm, ch_on[ti] ? C_WHITE : TE_G3);
}

/* FOLLOW: voice 1's chord, the one written over, and where this voice's notes may land */
static void graph_follow(const track_t *t)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    uint32_t ti = song.sel % NPART, j, R = (uint32_t)t->p[P_ROOT] % 12u, ok, bass;
    char num[8], nm[10], b[32];
    int32_t x;
    if (!kx[ti][KX_FOLLOW]) {
        cv_text(4, 2, &FONT_S, "OFF: PLAYS AS WRITTEN", TE_G3);
    } else {
        cv_text(4, 2, &FONT_S, "FOLLOWS", TE_G4);
        cv_text(68, 2, &FONT_S, "VOICE 1", TE_COL[0]);
    }
    if (!hc.valid) {
        te_text_c(120, 56, "VOICE 1 PLAYS NO CHORD YET", TE_G3);
        return;
    }
    chord_words(&trk[0], hc.rtones, hc.ref, num, nm);
    str_cpy(b, "WRITE OVER ", 32);
    x = hm_text(4, 22, 1, b, TE_G3);
    x = hm_text(x, 22, 1, nm, TE_G4);
    x = hm_text(x + 8, 22, 1, "(", TE_G3);
    x = hm_text(x, 22, 1, num, TE_G3);
    hm_text(x, 22, 1, ")", TE_G3);
    chord_words(&trk[0], hc.tones, hc.root, num, nm);
    chord_line(120, 46, 2, num, nm, ch_on[0] ? TE_COL[0] : te_dim_of(TE_COL[0]));
    ok = fol_ok(t, ti);
    bass = kx[ti][KX_BASS] ? fol_bass(t, ti) : 12u;
    for (j = 0; j < 12u; j++) {
        uint32_t pc = (R + j) % 12u, chord = (hc.tones >> pc) & 1u, may = (ok >> pc) & 1u;
        int32_t xx = 2 + (int32_t)j * 20;
        cv_rect(xx, 84, 18, 16, chord ? TE_COL[0] : may ? TE_G2 : TE_G1);
        te_text_c(xx + 9, 84, NN[pc], chord ? C_BLACK : may ? TE_G4 : TE_G3);
        if (pc == bass)
            cv_rect(xx, 102, 18, 3, C_WHITE);
    }
}
