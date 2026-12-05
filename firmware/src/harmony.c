/* SPDX-License-Identifier: GPL-3.0-only */
/* THE CHORD TOOLS (29 Nov 2026). Ben: "a feature that helps me write good Daft Punky / french touch chord sequences is always a
 * bonus, also great if it could teach me how to write them". Included by seq.c, before the chord mode that uses it.
 *
 *   the library  27 progressions of 4 to 10 chords (KEYS PROG plays them on the white keys from C4), as scale degrees with an
 *                extension and a borrowed flag, so they play in any ROOT and SCALE; in five groups (the list's headings)
 *   B-SIDE       five suggestions for a B section made from the chosen one by rules: the loop a third away (RELATV), its
 *                borrowed colours (BORROW), a pivot to the IV area (PIVOT), a walk of fifths back into it (CIRCLE), the loop
 *                over one held bass note (PEDAL)
 *   the context  the chord voice 1 sounds now (found from its notes: the pattern, the keys, the arp's chord), and the chord the
 *                follower's lines are written over (the first of voice 1's progression or pattern, else the key's I)
 *   FOLLOW       voices 2 and 3 moved by it (voice.c trk_note_on): each note moved in the scale by the step from that chord to
 *                the one sounding, then CLASH: CHORD (to the nearest chord note), NICE (chord notes and the good tensions: 9,
 *                11 on minor, 13; a note a semitone above a chord note goes to the nearest chord note), SCALE (the scale's
 *                notes), FREE (moved only); then BASS: the notes on the chord's root play its 3RD, 5TH, 7TH or the PEDAL note
 *                (Ben's "magic pedal": COMMON, the note the chords share most; 5TH, the key's 5th; 3RD, the 3rd of the first
 *                chord). A note keeps what it started as until it ends; a chord change moves the notes still held
 *   names        a chord's numeral (from the major scale of the key: bVI, iv) and its name (Am9), for the screen
 * Runs per note event and once a block when something changed, never per sample. */
#define HM_MAJ 0xAB5u                                   /* 0 2 4 5 7 9 11 (bit i: i semitones above the tonic) */
#define HM_MIN 0x5ADu                                   /* 0 2 3 5 7 8 10 */
static uint32_t hm_pop(uint32_t m)
{
    uint32_t n = 0;
    for (m &= 0xFFFu; m; m &= m - 1u)
        n++;
    return n;
}
static uint32_t hm_rot(uint32_t m, uint32_t s)          /* m, its tonic moved s semitones up */
{
    s %= 12u;
    return s ? ((m >> s) | (m << (12u - s))) & 0xFFFu : m & 0xFFFu;
}
static int hm_minor(uint32_t m) { return (m & 8u) && !(m & 16u); }
static uint32_t hm_par(uint32_t m) { return hm_pop(m) == 7u ? (hm_minor(m) ? HM_MAJ : HM_MIN) : m; }   /* the parallel mode */
static uint32_t hm_in(uint32_t m, uint32_t tp, int32_t n) { return (m >> (uint32_t)((n - (int32_t)tp + 1200) % 12)) & 1u; }
static int32_t hm_up(uint32_t m, uint32_t tp, int32_t n, int32_t deg)   /* deg degrees of m above n */
{
    int32_t guard = 120;
    while (deg > 0 && guard--)
        if (hm_in(m, tp, ++n))
            deg--;
    return n;
}
static uint32_t hm_nth(uint32_t m, uint32_t i)          /* the semitone of m's degree i */
{
    uint32_t s;
    for (s = 0; s < 12u; s++)
        if ((m >> s) & 1u && !i--)
            return s;
    return 0;
}
/* note n as a degree of m (tonic tp), counted from far below, and how far above that degree it is (not in m: the one under) */
static int32_t hm_deg(uint32_t m, uint32_t tp, int32_t n, int32_t *ch)
{
    int32_t rel = n - (int32_t)tp + 120, oct, pc;
    uint32_t cnt = hm_pop(m);
    *ch = 0;
    if (!cnt)
        return 0;
    while (!hm_in(m, tp, n - *ch))
        (*ch)++;
    rel -= *ch;
    oct = rel / 12, pc = rel % 12;
    return oct * (int32_t)cnt + (int32_t)hm_pop(m & ((1u << (uint32_t)pc) - 1u));
}
static int32_t hm_note(uint32_t m, uint32_t tp, int32_t d)   /* .. and back */
{
    int32_t cnt = (int32_t)hm_pop(m);
    if (!cnt)
        return d;
    return (int32_t)tp - 120 + 12 * (d / cnt) + (int32_t)hm_nth(m, (uint32_t)(d % cnt));
}

static uint16_t cm_mask = 0xFFFu;                       /* the scale the chord being built is in (seq.c chord_play_notes) */
static uint8_t cm_tonic;

/* ---- the library: hprog.c (params.c includes it: the PROG knob's names) */
/* the scale a progression plays in on track t: its mask from the tonic (*tp: the tonic's pitch class; *off: the tonic above
 * ROOT). In the major scale's modes (MAJ MIN DOR MIX PHRY LYD) the voice's own scale, a minor progression in a major-type key on
 * its relative minor (vi) and a major one in a minor-type key on its relative major (bIII); other scales: plain major or minor
 * on ROOT */
static uint32_t hp_scale(const track_t *t, uint32_t minor, uint32_t *tp, uint32_t *off)
{
    static const uint16_t MODES = 1u << 1 | 1u << 2 | 1u << 3 | 1u << 4 | 1u << 8 | 1u << 9;
    uint32_t sc = (uint32_t)clamp(t->p[P_SCALE], 0, NSCALES - 1), m = SCALE_MASK[sc], r = (uint32_t)t->p[P_ROOT] % 12u;
    *off = 0;
    if ((MODES >> sc) & 1u) {
        if ((uint32_t)hm_minor(m) != minor) {
            *off = minor ? 9u : 3u;
            m = hm_rot(m, *off);
        }
    } else {
        m = minor ? HM_MIN : HM_MAJ;
    }
    *tp = (r + *off) % 12u;
    return m;
}
/* chord j of c[] (the progression on t) from base (C4 with the octave and TRN), BORROW flipped if flip: its notes into out[4];
 * the count. Leaves its scale in cm_mask / cm_tonic (the modifiers build in it) */
static uint32_t hp_build(const track_t *t, const uint8_t *c, uint32_t minor, uint32_t j, int32_t base, uint32_t flip, uint8_t *out)
{
    uint32_t tp, off, m = hp_scale(t, minor, &tp, &off), e = (c[j] >> 4) % HX_N, k, i;
    int32_t ton, r;
    if ((c[j] & HPB) ^ (flip ? HPB : 0u))
        m = hm_par(m);
    ton = base + t->p[P_ROOT] % 12 + (int32_t)off - (off > 6u ? 12 : 0);
    r = hm_up(m, tp, ton, c[j] & 7);
    cm_mask = (uint16_t)m;
    cm_tonic = (uint8_t)tp;
    for (k = 0, i = 0; i < 4u && HX_DEG[e][i] >= 0; i++) {
        int32_t v = hm_up(m, tp, r, HX_DEG[e][i]);
        if (v >= 0 && v < 128)
            out[k++] = (uint8_t)v;
    }
    return k;
}
/* the pitch classes of the chords of c[] (n of them), counted: the pedal note they share most (COMMON); ties: the tonic's 5th,
 * the tonic, then upward */
static uint32_t hm_common(const uint16_t *cnt_pc, uint32_t tp, uint32_t five)
{
    static const uint8_t ORD[12] = {7, 0, 3, 4, 2, 5, 9, 10, 8, 11, 1, 6};
    uint32_t i, best = (tp + five) % 12u, bc = 0;
    for (i = 0; i < 12u; i++) {
        uint32_t pc = (tp + (i ? ORD[i] : five)) % 12u;
        if (cnt_pc[pc] > bc)
            bc = cnt_pc[pc], best = pc;
    }
    return best;
}
/* the progression KEYS PROG plays on t (its PROG and B-SIDE): chord j (j < its count, else nothing) at the octave oct, BORROW
 * flipped if flip; *ped: the pedal's pitch class under it (PEDAL B-SIDE) or 0xFF */
static uint32_t hp_chord(const track_t *t, uint32_t ti, uint32_t j, int32_t oct, uint32_t flip, uint8_t *out, uint32_t *ped)
{
    uint8_t c[HP_MAXN], tmp[4];
    uint32_t minor, pf, n = hp_get((uint32_t)kx[ti % NPART][KX_PROG], (uint32_t)kx[ti % NPART][KX_BSIDE], c, &minor, &pf), k, i, q;
    int32_t base = 60 + 12 * oct + t->p[P_TRANS];
    *ped = 0xFFu;
    if (j >= n)
        return 0;
    if (pf) {                                           /* (PEDAL: the note the A chords share most, under each) */
        uint16_t cnt[12];
        uint32_t tp, off, m = hp_scale(t, minor, &tp, &off);
        memset(cnt, 0, sizeof cnt);
        for (i = 0; i < n; i++)
            for (k = hp_build(t, c, minor, i, base, flip, tmp), q = 0; q < k; q++)
                cnt[tmp[q] % 12u]++;
        *ped = hm_common(cnt, tp, hm_nth(m, 4u));
    }
    return hp_build(t, c, minor, j, base, flip, out);
}

/* ---- names: a chord's quality from its notes over its root (pitch-class masks), its numeral, its name */
enum { HQ_MAJ, HQ_MIN, HQ_DIM, HQ_AUG, HQ_HDIM, HQ_DIM7, HQ_SUS };
/* the root of the notes pcs (lo: the lowest's pitch class): each one tried as the root, its third and fifth counting most */
static uint32_t hm_root(uint32_t pcs, uint32_t lo)
{
    uint32_t r, best = lo % 12u;
    int32_t bs = -99;
    for (r = 0; r < 12u; r++) {
        uint32_t iv;
        int32_t s;
        if (!((pcs >> r) & 1u))
            continue;
        iv = hm_rot(pcs, r);
        s = 2 * ((iv & 0x18u ? 4 : 0) + (iv & 0x80u ? 3 : iv & 0x40u && iv & 8u ? 2 : 0) + (iv & 0xC00u ? 1 : 0) -
                 (iv & 2u ? 2 : 0) - ((iv & 0x18u) == 0x18u ? 3 : 0)) +
            (iv & 0x20u && iv & 0x80u && !(iv & 0x18u) ? 2 : 0) + (r == lo % 12u);   /* (a sus4 over a sus2; then the bass) */
        if (s > bs)
            bs = s, best = r;
    }
    return best;
}
static uint32_t hm_quality(uint32_t iv)                 /* iv: the notes over the root */
{
    if (iv & 8u && !(iv & 16u))
        return iv & 0x40u && !(iv & 0x80u) ? (iv & 0x400u ? HQ_HDIM : iv & 0x200u ? HQ_DIM7 : HQ_DIM) : HQ_MIN;
    if (iv & 16u)
        return iv & 0x100u && !(iv & 0x80u) && !(iv & 0x400u) ? HQ_AUG : HQ_MAJ;
    return HQ_SUS;
}
/* the numeral of root r in the key (ROOT kr, scale mask km): from the major scale of the key's tonic (b and # where it is not in
 * it), lower case for minor and diminished, with o or a slashed o; into b (8) */
static void hm_numeral(uint32_t r, uint32_t q, uint32_t kr, char *b)
{
    static const char *const RN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
    uint32_t rel = (r + 12u - kr % 12u) % 12u, k = 0, d;
    const char *s;
    if (!((HM_MAJ >> rel) & 1u)) {
        b[k++] = rel == 6u ? '#' : 'b';
        rel = rel == 6u ? 5u : rel + 1u;
    }
    d = hm_pop(HM_MAJ & ((1u << rel) - 1u));
    for (s = RN[d % 7u]; *s; s++)
        b[k++] = (char)(q == HQ_MIN || q == HQ_DIM || q == HQ_HDIM || q == HQ_DIM7 ? *s + 32 : *s);
    if (q == HQ_DIM || q == HQ_DIM7)
        b[k++] = (char)0xB0;
    else if (q == HQ_HDIM)
        b[k++] = (char)0xF8;
    else if (q == HQ_AUG)
        b[k++] = '+';
    b[k] = 0;
}
/* the chord's name (C, Am9, Bbmaj7, F#m7b5, Gsus4) into b (10); flats in flat keys and for a flattened degree */
static void hm_name(uint32_t pcs, uint32_t r, uint32_t kr, uint32_t kminor, char *b)
{
    static const char *const SH[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char *const FL[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
    uint32_t iv = hm_rot(pcs, r), q = hm_quality(iv), rel = (r + 12u - kr % 12u) % 12u, flat;
    const char *x;
    flat = kminor ? (0x4ADu >> (kr % 12u)) & 1u : (0x52Au >> (kr % 12u)) & 1u;   /* (minor C D F G A# D#, major C# D# F G# A#) */
    flat |= !((HM_MAJ >> rel) & 1u) && rel != 6u;
    str_cpy(b, (flat ? FL : SH)[r % 12u], 4);
    switch (q) {
    case HQ_MIN:
        x = iv & 0x400u ? (iv & 4u ? "m9" : iv & 0x20u ? "m11" : "m7") : iv & 0x800u ? "mmaj7" : iv & 0x200u ? "m6"
            : iv & 4u ? "madd9" : "m";
        break;
    case HQ_MAJ:
        x = iv & 0x800u ? (iv & 4u ? "maj9" : "maj7") : iv & 0x400u ? (iv & 4u ? "9" : "7") : iv & 0x200u ? (iv & 4u ? "6/9" : "6")
            : iv & 4u ? "add9" : "";
        break;
    case HQ_DIM: x = "dim"; break;
    case HQ_DIM7: x = "dim7"; break;
    case HQ_HDIM: x = "m7b5"; break;
    case HQ_AUG: x = "+"; break;
    default:
        x = iv & 0x20u ? (iv & 0x400u ? "7sus4" : "sus4") : iv & 4u ? "sus2" : iv & 0x80u ? "5" : "";
        break;
    }
    str_cpy(b + str_len(b), x, 7);
}

/* ---- the context: the chord voice 1 sounds, and the chord written over */
static struct {
    uint8_t dirty, valid, root, gen;                    /* gen: changes with the chord */
    uint16_t tones;                                     /* its pitch classes */
    uint8_t ref;                                        /* the root the followers' lines are written over */
    uint16_t rtones;                                    /* .. and that chord's notes */
    uint8_t ped[3];                                     /* the pedal notes: COMMON, 5TH, 3RD */
} hc;
static uint8_t hc_frozen;                               /* (4 Dec 2026) a library fill plays: voice 1's chord stays as it was (fills.c) */
static int hc_wanted(void) { return kx[1][KX_FOLLOW] || kx[2][KX_FOLLOW]; }
/* the triad of the key on root r: one note sounding (a MONO voice 1) still names a chord */
static uint32_t hc_triad(const track_t *t, uint32_t r)
{
    uint32_t m = scale_mask(t), tp = (uint32_t)t->p[P_ROOT] % 12u, pcs = 1u << r, i;
    int32_t n = 60 + (int32_t)r;
    if (!hm_in(m, tp, n) || hm_pop(m) < 7u)
        m = hm_minor(hm_rot(m, 0)) ? HM_MIN : HM_MAJ;
    if (!hm_in(m, tp, n))
        return pcs | 1u << (r + 7u) % 12u;
    for (i = 2; i <= 4u; i += 2u)
        pcs |= 1u << (uint32_t)(hm_up(m, tp, n, (int32_t)i) % 12);
    return pcs;
}
static void hc_chord(const track_t *t, const uint8_t *nt, uint32_t n, uint32_t *root, uint32_t *pcs)
{
    uint32_t i, lo = 127;
    *pcs = 0;
    for (i = 0; i < n; i++) {
        *pcs |= 1u << (nt[i] % 12u);
        lo = nt[i] < lo ? nt[i] : lo;
    }
    *root = hm_root(*pcs, lo);
    if (hm_pop(*pcs) == 1u)
        *pcs = hc_triad(t, *root);
}
static uint32_t hc_steps_pc(const track_t *t, uint16_t *cnt)   /* voice 1's steps: each pitch class counted once a step */
{
    uint32_t i, j, len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, any = 0;
    for (i = 0; i < len && i < NSTEP; i++) {
        const step_t *s = &t->step[i];
        uint32_t m = 0;
        if (s->time != ST_NOTE || !s->n)
            continue;
        for (j = 0; j < s->n && j < 4u; j++)
            m |= 1u << (s->note[j] % 12u);
        for (j = 0; j < 12u; j++)
            cnt[j] += (m >> j) & 1u;
        any = 1;
    }
    return any;
}
/* what voice 1 sounds now (its arp's chord while it arps), and what the lines are written over (its progression's first chord,
 * its pattern's first step, else the key's I), and the three pedal notes */
static void hc_resolve(void)
{
    const track_t *t = &trk[0];
    uint8_t nt[NVOICE + 16];
    uint32_t n = 0, i, root, pcs, tp = (uint32_t)t->p[P_ROOT] % 12u, m = scale_mask(t);
    uint16_t cnt[12];
    if (hc_frozen)
        return;                                         /* (looked at when the fill is over: still dirty) */
    hc.dirty = 0;
    if (t->p[P_AMODE] && t->nheld) {
        for (i = 0; i < t->nheld && i < 16u; i++)
            nt[n++] = t->held[i];
    } else if (t->p[P_AMODE] && t->seq_arp) {           /* (30 Nov 2026) a sequenced chord the arp plays: the chord, not its note */
        for (i = 0; i < t->seq_n && i < 4u; i++)
            nt[n++] = t->seq_notes[i];
    } else {
        for (i = 0; i < NVOICE; i++)
            if (t->v[i].active && t->v[i].gate)
                nt[n++] = t->v[i].note;
    }
    if (n) {
        hc_chord(t, nt, n, &root, &pcs);
        if (!hc.valid || root != hc.root || pcs != hc.tones)
            hc.gen++;
        hc.valid = 1, hc.root = (uint8_t)root, hc.tones = (uint16_t)pcs;
    }
    memset(cnt, 0, sizeof cnt);
    hc.ref = (uint8_t)tp;
    hc.rtones = (uint16_t)hc_triad(t, tp);
    if (kx[0][KX_KEYS]) {                               /* its progression */
        uint8_t c[HP_MAXN], o[4];
        uint32_t minor, pf, np = hp_get((uint32_t)kx[0][KX_PROG], (uint32_t)kx[0][KX_BSIDE], c, &minor, &pf), j, k;
        for (j = 0; j < np; j++) {
            for (k = hp_build(t, c, minor, j, 60, 0, o), i = 0, pcs = 0; i < k; i++)
                pcs |= 1u << (o[i] % 12u);
            if (!j && k) {
                hc_chord(t, o, k, &root, &pcs);
                hc.ref = (uint8_t)root, hc.rtones = (uint16_t)pcs;
            }
            for (i = 0; i < 12u; i++)
                cnt[i] += (pcs >> i) & 1u;
        }
    } else if (hc_steps_pc(t, cnt)) {                   /* its pattern */
        for (i = 0; i < NSTEP && i < (uint32_t)(t->p[P_SLEN] > 0 ? t->p[P_SLEN] : 1); i++)
            if (t->step[i].time == ST_NOTE && t->step[i].n) {
                hc_chord(t, t->step[i].note, t->step[i].n < 4u ? t->step[i].n : 4u, &root, &pcs);
                hc.ref = (uint8_t)root, hc.rtones = (uint16_t)pcs;
                break;
            }
    } else if (hc.valid) {
        for (i = 0; i < 12u; i++)
            cnt[i] = (hc.tones >> i) & 1u;
    }
    hc.ped[1] = (uint8_t)((tp + (hm_pop(m) == 7u ? hm_nth(m, 4u) : 7u)) % 12u);
    hc.ped[0] = (uint8_t)hm_common(cnt, tp, (hc.ped[1] + 12u - tp) % 12u);
    {
        uint32_t iv = hm_rot(hc.rtones, hc.ref);
        hc.ped[2] = (uint8_t)((hc.ref + (iv & 16u ? 4u : iv & 8u ? 3u : iv & 32u ? 5u : 4u)) % 12u);
    }
}
/* note n moved to the nearest pitch class of set (12 bits; ties: down) */
static int32_t hm_snap(int32_t n, uint32_t set)
{
    int32_t d;
    if (!(set & 0xFFFu))
        return n;
    for (d = 0; d < 7; d++) {
        if ((set >> (uint32_t)((n - d + 1200) % 12)) & 1u)
            return n - d;
        if ((set >> (uint32_t)((n + d + 1200) % 12)) & 1u)
            return n + d;
    }
    return n;
}
static int32_t hm_near(int32_t n, uint32_t pc)          /* pitch class pc in the octave nearest n (ties: below) */
{
    int32_t d = ((int32_t)pc - n % 12 + 1200 + 6) % 12 - 6;   /* (-6 .. 5) */
    return n + d;
}
/* FOLLOW's scale over the chord voice 1 sounds: the key's (from ROOT), or its parallel mode's when the chord is borrowed */
static uint32_t fol_scale(const track_t *t)
{
    uint32_t R = (uint32_t)t->p[P_ROOT] % 12u, M = scale_mask(t);
    if ((hc.tones & ~hm_rot(M, (12u - R) % 12u) & 0xFFFu) && hm_pop(M) == 7u &&
        !(hc.tones & ~hm_rot(hm_par(M), (12u - R) % 12u) & 0xFFFu))
        return hm_par(M);
    return M;
}
/* the pitch classes a note may land on at voice ti's CLASH (12 bits from C): CHORD the chord's; NICE and its good tensions (9
 * and 13, 11 on a minor chord; in the scale, and not a semitone above a chord note); SCALE the scale's; FREE every one */
static uint32_t fol_ok(const track_t *t, uint32_t ti)
{
    static const uint8_t TEN[3] = {2, 9, 5};
    uint32_t cl = (uint32_t)kx[ti % NPART][KX_CLASH] & 3u, R = (uint32_t)t->p[P_ROOT] % 12u, Sa = hm_rot(fol_scale(t), (12u - R) % 12u);
    uint32_t iv = hm_rot(hc.tones, hc.root), ok = hc.tones, x;
    if (cl == 3u)
        return 0xFFFu;
    if (cl == 2u)
        return Sa | hc.tones;
    for (x = 0; cl == 1u && x < 3u; x++) {
        uint32_t pc = (hc.root + TEN[x]) % 12u;
        if ((x < 2u || (iv & 8u && !(iv & 16u))) && (Sa >> pc) & 1u && !((hc.tones >> ((pc + 11u) % 12u)) & 1u))
            ok |= 1u << pc;
    }
    return ok;
}
/* the pitch class voice ti's notes on the chord's root play (BASS): ROOT, the chord's 3RD, 5TH or 7TH (the scale's where the
 * chord has none), or the PEDAL note (COMMON, 5TH, 3RD) */
static uint32_t fol_bass(const track_t *t, uint32_t ti)
{
    uint32_t iv = hm_rot(hc.tones, hc.root), b = (uint32_t)kx[ti % NPART][KX_BASS], S = fol_scale(t), R = (uint32_t)t->p[P_ROOT] % 12u;
    int32_t ch, dd = hm_deg(S, R, 60 + (int32_t)hc.root, &ch);
    if (b == 1u)
        return (hc.root + (iv & 16u ? 4u : iv & 8u ? 3u : iv & 32u ? 5u : iv & 4u ? 2u : 4u)) % 12u;
    if (b == 2u)
        return iv & 0x80u ? (hc.root + 7u) % 12u : iv & 0x40u ? (hc.root + 6u) % 12u : iv & 0x100u ? (hc.root + 8u) % 12u
               : (uint32_t)(hm_note(S, R, dd + 4) + ch + 1200) % 12u;
    if (b == 3u)
        return iv & 0x400u ? (hc.root + 10u) % 12u : iv & 0x800u ? (hc.root + 11u) % 12u
               : (uint32_t)(hm_note(S, R, dd + 6) + ch + 1200) % 12u;
    if (b == 4u)
        return hc.ped[(uint32_t)kx[ti % NPART][KX_PEDAL] % 3u] % 12u;
    return hc.root;
}
/* FOLLOW: where note n of follower t (voice ti) plays over the chord voice 1 sounds now: moved in the scale by the step from the
 * chord it was written over to this one (the nearer way round), then CLASH, then BASS */
static uint32_t fol_note(const track_t *t, uint32_t ti, uint32_t n)
{
    uint32_t R = (uint32_t)t->p[P_ROOT] % 12u, M = scale_mask(t), S, cnt, ok, cl = (uint32_t)kx[ti][KX_CLASH] & 3u;
    int32_t dc, d0, oc, o0, ds, os, step, out;
    if (hc.dirty)
        hc_resolve();
    if (!hc.valid)
        return n;
    S = fol_scale(t);
    cnt = hm_pop(S);
    dc = hm_deg(S, R, 60 + (int32_t)hc.root, &oc);
    d0 = hm_deg(M, R, 60 + (int32_t)hc.ref, &o0);
    step = dc - d0;
    while (step > (int32_t)cnt / 2)
        step -= (int32_t)cnt;
    while (step < -(int32_t)(cnt - 1u) / 2)
        step += (int32_t)cnt;
    ds = hm_deg(M, R, (int32_t)n, &os);
    out = hm_note(S, R, ds + step) + os + oc - o0;
    ok = fol_ok(t, ti);
    if (!((ok >> (uint32_t)(out % 12)) & 1u))           /* (CHORD, NICE: to the nearest chord note; SCALE: into the scale) */
        out = hm_snap(out, cl == 2u ? hm_rot(S, (12u - R) % 12u) : hc.tones);
    if ((uint32_t)(out % 12) == hc.root && kx[ti][KX_BASS])
        out = hm_near(out, fol_bass(t, ti));
    return (uint32_t)clamp(out, 0, 127);
}

/* ---- the notes each follower started: what it was asked for (src) and what it plays (dst), so its note-off ends what sounds
 * and a chord change moves what is held (voice.c trk_note_on / trk_note_off) */
#define FOLN 8u
static struct {
    uint8_t n, gen;
    uint8_t src[FOLN], dst[FOLN], vel[FOLN];
} fol[2];
static void trk_note_on_(track_t *t, uint32_t note, uint32_t vel);
static void trk_note_off_(track_t *t, uint32_t note);
static int fol_shared(uint32_t f, uint32_t dst, uint32_t skip)   /* another held note plays dst */
{
    uint32_t i;
    for (i = 0; i < fol[f].n; i++)
        if (i != skip && fol[f].dst[i] == dst)
            return 1;
    return 0;
}
/* a note-on on t: the note it plays (and kept, to end and move it) */
static uint32_t fol_on(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t ti = (uint32_t)(t - trk), f, dst, i;
    if (!ti)
        hc.dirty = 1;
    if (ti < 1u || ti >= NPART || !kx[ti][KX_FOLLOW])
        return note;
    f = ti - 1u;
    dst = fol_note(t, ti, note);
    for (i = 0; i < fol[f].n && fol[f].src[i] != note; i++)
        ;
    if (i == fol[f].n) {
        if (fol[f].n >= FOLN)                           /* (full: as it is, ended as it is) */
            return note;
        fol[f].n++;
    } else if (fol[f].dst[i] != dst && !fol_shared(f, fol[f].dst[i], i)) {
        trk_note_off_(t, fol[f].dst[i]);                /* (the same note again, now elsewhere: the old one ends) */
    }
    fol[f].src[i] = (uint8_t)note, fol[f].dst[i] = (uint8_t)dst, fol[f].vel[i] = (uint8_t)vel;
    return dst;
}
/* a note-off on t: the note to end (0xFFFF: none, another held note still plays it) */
static uint32_t fol_off(track_t *t, uint32_t note)
{
    uint32_t ti = (uint32_t)(t - trk), f, i, dst;
    if (!ti)
        hc.dirty = 1;
    if (ti < 1u || ti >= NPART)
        return note;
    f = ti - 1u;
    for (i = 0; i < fol[f].n && fol[f].src[i] != note; i++)
        ;
    if (i == fol[f].n)
        return note;
    dst = fol[f].dst[i];
    fol[f].n--;
    fol[f].src[i] = fol[f].src[fol[f].n], fol[f].dst[i] = fol[f].dst[fol[f].n], fol[f].vel[i] = fol[f].vel[fol[f].n];
    return fol_shared(f, dst, 0xFFu) ? 0xFFFFu : dst;
}
static void fol_all_off(const track_t *t)               /* (voice.c trk_all_off) */
{
    uint32_t ti = (uint32_t)(t - trk);
    if (ti >= 1u && ti < NPART)
        fol[ti - 1u].n = 0;
}
/* once a block: voice 1's chord changed: the followers' held notes move to where they play now */
static void hc_block(void)
{
    uint32_t f, i;
    if (!hc_wanted())
        return;
    if (hc.dirty)
        hc_resolve();
    for (f = 0; f < 2u; f++) {
        track_t *t = &trk[f + 1u];
        if (fol[f].gen == hc.gen)
            continue;
        fol[f].gen = hc.gen;
        if (!kx[f + 1u][KX_FOLLOW])
            continue;
        for (i = 0; i < fol[f].n; i++) {
            uint32_t was = fol[f].dst[i], now = fol_note(t, f + 1u, fol[f].src[i]);
            if (now == was)
                continue;
            fol[f].dst[i] = (uint8_t)now;
            if (!fol_shared(f, was, i))
                trk_note_off_(t, was);
            trk_note_on_(t, now, fol[f].vel[i]);
        }
    }
}
