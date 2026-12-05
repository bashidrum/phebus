/* SPDX-License-Identifier: GPL-3.0-only */
/* SPICE (Ben, 29 Nov 2026: "as you turn spice, the notes get displaced and octaved or additional scale appropriate notes
 * added and even extra faster notes or rolls added, to make it feel even wilder as you go up to 100% spice... then you can
 * turn it down to 0% spice and it's your original pattern again"). One knob a voice, 0..100 %: the three synth voices
 * (mxt_t.spice) and the drums (drum_spice), each pattern its own. Nothing is ever written: each step is worked out from the
 * written pattern as it plays, so 0 % is the pattern exactly as written, the same SPICE is the same variation every loop,
 * and turning back down gives back exactly what was there. The layers, each taking more as SPICE rises:
 *   from 1 %   velocity and length vary (every note, a little more each percent)
 *   from 4 %   notes nudged a step onto an empty neighbour: a note off the 8ths onto an 8th (from 40 % one on an 8th off it)
 *   from 18 %  octave jumps, inside the part's register (an octave around its lowest and highest notes; a bass part never
 *              more than an octave over its top note)
 *   from 33 %  notes added on empty steps, from the voice's scale (KEY's SCALE and ROOT; on CHR, the pattern's own notes),
 *              near the note before, on the 8ths (from 50 % some on the 16th offbeats, never more than 3 for 7 on 8ths);
 *              from 70 % some run up or down the scale from it (fills)
 *   from 52 %  a ratchet of 2 hits in each bar of 16 steps, two from 70 % (no more)
 *   from 75 %  wider leaps: two octaves and wider steps
 * The drums, on each sound: velocity (1 %), a hit nudged a step (4 %), ghost notes on the snares, rim and hats (18 %), extra
 * hits on the sounds the beat uses and their neighbours in the kit, hats and percussion mostly (33 %), the 8ths first as
 * above (offbeat ghosts from 40 %, extras from 55 %); a flam or a 2-hit roll in each bar (52 %, two from 70 %, no
 * more, every sound together). The kick stays where it is, and none is added, below 80 %.
 * Which steps a layer takes: a fixed order over the steps that count for it (a permutation from the voice and the layer);
 * the layer takes the first k of them, k growing with SPICE (sp_in), so every few percent changes something, spread over the
 * bar, and what one setting adds stays added above it. Worked out once a step as it plays (and for the screen), never per
 * sample. The seed is the voice's own (not the pattern slot's: storing a pattern into another slot keeps its sound) */
static uint8_t drum_spice;                              /* the drum track's SPICE, 0..100 (a synth voice's: mxt_t.spice) */
#define SP_PCT_MARK 0x3FFFu                             /* (project.c mx_pack) in the old DICE bits: SPICE is in percent */
#define SP_NONE 0xFFFFu
static uint32_t spice_pct(const track_t *t)
{
    uint32_t ti = trk_index(t), v = ti < NPART ? mxt[ti].spice : ti == TRK_DRUM ? drum_spice : 0u;
    return v > 100u ? 100u : v;
}
enum { SPL_VEL = 1, SPL_GATE, SPL_DISP, SPL_DIR, SPL_OCT, SPL_ODIR, SPL_ADD, SPL_DEG, SPL_RAT, SPL_HITS, SPL_RUN, SPL_GHOST, SPL_XTRA, SPL_FLAM };
static uint32_t __attribute__((noinline)) sp_hash(uint32_t ti, uint32_t i, uint32_t salt)
{
    uint32_t h = (ti * 0x51ED27u + 0x2545F491u) * 0x9E3779B1u ^ (i + 0x7F4A7C15u) * 0x85EBCA77u ^ (salt + 0x165667B1u) * 0xC2B2AE3Du;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}
static int sp_note(const step_t *s) { return s->time == ST_NOTE && s->n; }
/* which steps count for a layer (sp_in): cheap, a few reads each */
typedef int (*sp_el_t)(const track_t *t, uint32_t j, uint32_t l);
/* step i's place (of len; drums: of sound l) in the voice's fixed order for a layer, among the steps that count for it (el;
 * par: 0 all, 1 the even steps only, the 8ths, 2 the odd ones, the 16th offbeats): a permutation, a prime over 64 steps being
 * coprime to any pattern length. *k: how many the layer takes at SPICE p, n x most % x f (3 - f) / 2, f = (p - from) /
 * (100 - from), rounded up (n: how many count, *n): the first just over `from`, then more and more, quicker at first (a layer
 * is heard soon after its point), `most` % of them at 100 */
static const uint8_t SP_PR[8] = {67, 71, 73, 79, 83, 89, 97, 101};   /* (primes over 64: coprime to any length here) */
static uint32_t __attribute__((noinline)) sp_rank(const track_t *t, uint32_t p, uint32_t salt, uint32_t from, uint32_t most, uint32_t i, uint32_t l,
                        uint32_t len, sp_el_t el, uint32_t par, uint32_t *k, uint32_t *np)
{
    uint32_t h, a, pos, pi, j, n = 0, r = 0, dd = 100u - from, x = p - from;
    *k = 0;
    if (np)
        *np = 0;
    if (p <= from || !len)
        return 0;
    h = sp_hash(trk_index(t) * 16u + l, 0x55u, salt);
    a = SP_PR[h & 7u] % len;
    pos = (h >> 8) % len;
    pi = (pos + i * a) % len;
    for (j = 0; j < len; j++) {
        if ((!par || (j & 1u) == par - 1u) && el(t, j, l)) {
            n++;
            r += pos < pi;
        }
        pos += a;
        if (pos >= len)
            pos -= len;
    }
    *k = (n * most * x * (3u * dd - x) + 200u * dd * dd - 1u) / (200u * dd * dd);
    if (np)
        *np = n;
    return r;
}
static int sp_in(const track_t *t, uint32_t p, uint32_t salt, uint32_t from, uint32_t most, uint32_t i, uint32_t l,
                 uint32_t len, sp_el_t el)
{
    uint32_t k, r = sp_rank(t, p, salt, from, most, i, l, len, el, 0, &k, 0);
    return r < k;
}
/* the same on the 8ths first (Ben, 29 Nov 2026: "preferring 1/8 note steps, then 16ths"): the steps of the first kind (odd1
 * 0: the even steps, the 8ths; 1: the odd ones, which a move puts on an 8th) from `from`, the others from `from2`, never
 * more than 3 of them for every 7 of the first kind (a third as many, when the layer has none of the first kind to take) */
static int sp_in8(const track_t *t, uint32_t p, uint32_t salt, uint32_t from, uint32_t from2, uint32_t most, uint32_t i,
                  uint32_t l, uint32_t len, sp_el_t el, uint32_t odd1)
{
    uint32_t k1, k2, n1, r = sp_rank(t, p, salt, from, most, i, l, len, el, 1u + odd1, &k1, &n1);
    if ((i & 1u) == odd1)
        return r < k1;
    r = sp_rank(t, p, salt + 0x40u, from2, most, i, l, len, el, 2u - odd1, &k2, 0);
    if (n1 && k2 > (3u * k1 + 3u) / 7u)
        k2 = (3u * k1 + 3u) / 7u;
    else if (!n1)
        k2 /= 3u;
    return r < k2;
}
/* a note's velocity change (SPL_VEL: up or down, by half to all of 3 at 1 %, of 40 at 100 %) or length change (SPL_GATE: in
 * 1/SP_G1 of its length, of 0.2 at 1 %, of 0.4 at 100 %): each note's grows with every percent */
#define SP_G1 128u
static int32_t __attribute__((noinline)) sp_vary(uint32_t ti, uint32_t p, uint32_t key, uint32_t salt)
{
    uint32_t h = sp_hash(ti, key, salt);
    int32_t v = (int32_t)((salt == SPL_VEL ? 300u + p * 37u : p * 51u) * (32768u + (h & 0x7FFFu)) / 6553600u);
    return !p ? 0 : (h >> 31) ? -v : v;
}
/* a ratchet (synth) or a roll or flam (drums) on written step i (sound l): 0, or 2 hits. Sparingly (Ben, 29 Nov 2026: "the
 * current 60% feels like the limit for ratchets, that level is what 100% should feel like"; then, by picker, "Cap at 2"):
 * 2 hits each; a voice has none below 52 %, then at most one in each bar of 16 steps, two from 70 %, never more, and never
 * more than one for every 3 notes (hits) the bar has (the drums: every sound together), the
 * bar's written notes (hits) in a fixed order */
static uint32_t sp_rat(const track_t *t, uint32_t p, uint32_t i, uint32_t l, uint32_t len)
{
    uint32_t b0 = i / 16u * 16u, w = len - b0 < 16u ? len - b0 : 16u, dr = is_drum(t), sh = dr ? 4u : 0u, nn = w << sh;
    uint32_t k = p < 52u ? 0u : p < 70u ? 1u : 2u, h, a, pos, pm, c, r = 0, n = 0;
    if (!k || i >= len)
        return 0;
    h = sp_hash(trk_index(t), b0, SPL_RAT);
    a = SP_PR[h & 7u] % nn;
    pos = (h >> 8) % nn;
    pm = (pos + ((i - b0) << sh | (dr ? l : 0u)) * a) % nn;
    for (c = 0; c < nn; c++) {
        uint32_t j = b0 + (c >> sh), m = dr ? c & 15u : 0u;
        if (dr ? dt_vel(j, m) && (m >= 2u || p >= 80u) : sp_note(&t->step[j]))
            r += pos < pm, n++;
        pos += a;
        if (pos >= nn)
            pos -= nn;
    }
    return r < k && r < (n + 2u) / 3u ? 2u : 0u;          /* (and one for every 3 notes the bar has) */
}
/* ---- the synth voices */
/* (the hook for the chord tools) the pitch classes of the chord under track t (bit k: C + k), 0 = none: SPICE's added notes
 * then land on its tones. Voices 2 and 3 with FOLLOW on: the chord their lines are written over (harmony.c hc.rtones), since
 * FOLLOW then moves every note they play, an added one too, from that chord to the one voice 1 sounds: so an added note lands
 * on a tone of the chord playing. Only read here (the screen asks too); hc_block works it out once a block */
static uint32_t spice_chord_pcs(const track_t *t)
{
    uint32_t ti = trk_index(t);
    return ti >= 1u && ti < NPART && kx[ti][KX_FOLLOW] ? (uint32_t)hc.rtones & 0xFFFu : 0u;
}
typedef struct { int32_t lo, hi; uint32_t mask, root, len; uint8_t bass; } spinf_t;
static int sp_el_note(const track_t *t, uint32_t j, uint32_t l) { (void)l; return sp_note(&t->step[j]); }
static int sp_el_rest(const track_t *t, uint32_t j, uint32_t l) { (void)l; return t->step[j].time != ST_TIE && !sp_note(&t->step[j]); }
/* the part's register and scale, from its written steps */
static int sp_info(const track_t *t, uint32_t p, spinf_t *f)
{
    uint32_t i, k, pcs = 0, len = trk_len(t) < NSTEP ? trk_len(t) : NSTEP;
    int32_t lo = 127, hi = 0;
    for (i = 0; i < len; i++)
        if (sp_note(&t->step[i]))
            for (k = 0; k < t->step[i].n && k < 4u; k++) {
                int32_t n = t->step[i].note[k];
                lo = n < lo ? n : lo;
                hi = n > hi ? n : hi;
                pcs |= 1u << (n % 12);
            }
    if (hi < lo)
        return 0;                                       /* (no note: nothing to spice) */
    f->len = len;
    f->bass = (uint8_t)(hi < 52);                       /* (a bass part: its top note under E3) */
    f->lo = lo - 12 < 24 ? 24 : lo - 12;
    f->hi = hi + (f->bass || p < 75u ? 12 : 24);
    if (f->hi > 108)
        f->hi = 108;
    if (spice_chord_pcs(t) & (spice_chord_pcs(t) - 1u)) {
        f->mask = spice_chord_pcs(t), f->root = 0;
    } else if (t->p[P_SCALE]) {
        f->mask = scale_mask(t), f->root = (uint32_t)t->p[P_ROOT] % 12u;
    } else {                                            /* CHR: the pattern's own notes, and the fifth of its lowest */
        f->mask = pcs | (pcs & (pcs - 1u) ? 0u : 1u << ((lo + 7) % 12));
        f->root = 0;
    }
    return 1;
}
/* the drums: a hit is (step i, sound l); the synth voices' steps are sound 0 */
static int dsp_trig(uint32_t i, uint32_t l) { return dt_vel(i, l) != 0u; }
static int dsp_el_trig(const track_t *t, uint32_t j, uint32_t l) { (void)t; return dt_vel(j, l) != 0u; }
static int dsp_el_empty(const track_t *t, uint32_t j, uint32_t l) { (void)t; return !dt_vel(j, l); }
/* step j (sound l) of len takes a note moved in. A synth step: empty, no condition, the step after it no TIE (it would hold
 * the note on); a drum place: no trig, no extras */
static int __attribute__((noinline)) sp_free(const track_t *t, uint32_t j, uint32_t l, uint32_t len)
{
    const step_t *s = &t->step[j];
    if (is_drum(t))
        return !dsp_trig(j, l) && dt_x(j, l) < 0;
    return s->time != ST_TIE && !sp_note(s) && !step_fill(t, j) && t->step[(j + 1u) % len].time != ST_TIE;
}
/* step i's note (sound l's hit) stays where it is whatever SPICE: none there; a synth step with a slide into or out of it, a
 * TIE after it, a condition or a nudge; a drum trig nudged or retrigged, or the kick below 80 % */
static int sp_stays(const track_t *t, uint32_t p, uint32_t i, uint32_t l, uint32_t len)
{
    const step_t *s = &t->step[i], *pv = &t->step[(i + len - 1u) % len];
    int x;
    if (is_drum(t))
        return !dsp_trig(i, l) || (l < 2u && p < 80u) ||
               ((x = dt_x(i, l)) >= 0 && (dpat.x[x].micro || dpat.x[x].rrate));
    return !sp_note(s) || (s->flags & SF_SLIDE) || step_fill(t, i) || t->micro[i] ||
           t->step[(i + 1u) % len].time == ST_TIE || (sp_note(pv) && (pv->flags & SF_SLIDE));
}
/* where step i's note (sound l's hit) plays (i: where it is): a step later or earlier, onto a free place; two moving onto
 * one: the one moving later. late: only a move later is looked at */
static uint32_t sp_move(const track_t *t, uint32_t p, uint32_t i, uint32_t l, uint32_t len, int late)
{
    uint32_t nx = (i + 1u) % len, pv = (i + len - 1u) % len, d, k, dr = is_drum(t);
    if (len < 3u || sp_stays(t, p, i, l, len) ||   /* (a note off the 8ths moves onto one first; one on an 8th from 40 %) */
        !sp_in8(t, p, SPL_DISP, 4, 40, dr ? 40u : 50u, i, l, len, dr ? dsp_el_trig : sp_el_note, 1))
        return i;
    d = sp_hash(trk_index(t), i * 16u + l, SPL_DIR) & 1u;
    for (k = 0; k < 2u; k++, d ^= 1u) {
        if (d && sp_free(t, nx, l, len))
            return nx;
        if (!d && !late && sp_free(t, pv, l, len) && sp_move(t, p, (pv + len - 1u) % len, l, len, 1) != pv)
            return pv;
    }
    return i;
}
/* the step whose note (sound l's hit) moved onto free step j (SP_NONE: none) */
static uint32_t sp_from(const track_t *t, uint32_t p, uint32_t j, uint32_t l, uint32_t len)
{
    uint32_t pv = (j + len - 1u) % len, nx = (j + 1u) % len;
    if (len < 3u || !sp_free(t, j, l, len))
        return SP_NONE;
    if (sp_move(t, p, pv, l, len, 0) == j)
        return pv;
    if (sp_move(t, p, nx, l, len, 0) == j)
        return nx;
    return SP_NONE;
}
/* written step i's octave jump, in semitones (its whole chord stays inside lo..hi) */
static int32_t sp_oct(const track_t *t, uint32_t ti, uint32_t p, uint32_t i, const spinf_t *f)
{
    const step_t *s = &t->step[i];
    uint32_t h, k, a;
    int32_t sh;
    if (!sp_in(t, p, SPL_OCT, 18, 55, i, 0, f->len, sp_el_note))
        return 0;
    h = sp_hash(ti, i, SPL_ODIR);
    sh = (h & 1u) ? 12 : -12;
    if (p > 75u && !f->bass && ((h >> 8) & 0xFFu) * 25u < (p - 75u) * 128u)
        sh *= 2;                                        /* (wild: some leap two octaves) */
    for (a = 0; a < 3u; a++, sh = a == 1u ? -sh : sh / 2) {   /* that way, the other way, (two octaves) one octave */
        for (k = 0; k < s->n && k < 4u; k++)
            if ((int32_t)s->note[k] + sh < f->lo || (int32_t)s->note[k] + sh > f->hi)
                break;
        if (k == s->n || k == 4u)
            return sh;
    }
    return 0;
}
/* n moved deg notes of the scale (f) up or down */
static int32_t sp_walk(int32_t n, int32_t deg, const spinf_t *f)
{
    int32_t g = 48;
    while (deg && g--) {
        n += deg > 0 ? 1 : -1;
        if ((f->mask >> (uint32_t)((n - (int32_t)f->root + 120) % 12)) & 1u)
            deg += deg > 0 ? -1 : 1;
    }
    return n;
}
/* a note added on empty step j: 1, its note and velocity */
static int sp_add(const track_t *t, uint32_t ti, uint32_t p, uint32_t j, const spinf_t *f, uint8_t *note, uint8_t *vel)
{
    uint32_t len = f->len, k, a = 0, h, r, ra;
    int32_t deg, n;
    const step_t *as;
    if (!sp_free(t, j, 0, len) || !sp_in8(t, p, SPL_ADD, 33, 50, 70, j, 0, len, sp_el_rest, 0))
        return 0;
    for (k = 1; k < len; k++)                           /* the note before it (the pattern looping) */
        if (sp_note(&t->step[a = (j + len - k) % len]))
            break;
    if (k == len)
        return 0;
    as = &t->step[a];
    h = sp_hash(ti, j, SPL_DEG);
    r = 1u + (p - 33u) * 4u / 67u + (p > 75u ? 2u : 0u);   /* how far it may go: 1 scale step at 33 %, 7 at 100 % */
    ra = sp_hash(ti, a, SPL_RUN);
    if (p > 70u && (ra & 0xFFu) * 30u < (p - 70u) * 160u) {   /* a run on from the note before */
        deg = (int32_t)(k < r + 2u ? k : r + 2u);
        deg = (ra >> 8) & 1u ? deg : -deg;
    } else {
        deg = (int32_t)(h % (2u * r + 1u)) - (int32_t)r;
        if (!deg)
            deg = (h >> 16) & 1u ? 1 : -1;
    }
    n = sp_walk(as->note[0], deg, f);
    while (n > f->hi)
        n -= 12;
    while (n < f->lo)
        n += 12;
    if (n > f->hi || n < 1 || n > 127)
        return 0;
    *note = (uint8_t)n;
    k = (as->flags & SF_ACCENT) ? 127u : (as->vel ? as->vel : 96u);
    *vel = (uint8_t)(k * (66u + (h >> 20) % 28u) / 100u);
    if (!*vel)
        *vel = 1;
    return 1;
}
/* written step j of synth track t as SPICE plays it: 0 as written; 1 varied (its own notes), 2 another step's or new notes:
 * *c, its length factor *glen (SP_G1: x1) */
static uint32_t spice_step(const track_t *t, uint32_t j, step_t *c, uint8_t *glen)
{
    uint32_t ti = trk_index(t), p = spice_pct(t), src, h;
    const step_t *w;
    int32_t dv, sh;
    spinf_t f;
    if (!p || ti >= NPART || j >= NSTEP || t->step[j].time == ST_TIE || !sp_info(t, p, &f) || j >= f.len)
        return 0;
    w = &t->step[j];
    *glen = SP_G1;
    if (sp_note(w)) {
        if (sp_move(t, p, j, 0, f.len, 0) != j) {      /* moved a step: a rest here */
            *c = *w;
            c->time = ST_REST, c->n = 0, c->rat = 0;
            return 2;
        }
        src = j;
    } else if ((src = sp_from(t, p, j, 0, f.len)) == SP_NONE) {
        uint8_t n, v;
        if (!sp_add(t, ti, p, j, &f, &n, &v))
            return 0;
        memset(c, 0, sizeof *c);
        c->time = ST_NOTE, c->n = 1, c->note[0] = n, c->vel = v;
        *glen = (uint8_t)(SP_G1 + sp_vary(ti, p, j, SPL_GATE));
        return 2;
    }
    *c = t->step[src];
    sh = sp_oct(t, ti, p, src, &f);
    for (h = 0; h < c->n && h < 4u; h++)
        c->note[h] = (uint8_t)((int32_t)c->note[h] + sh);
    if ((dv = sp_vary(ti, p, src, SPL_VEL)) != 0) {
        uint32_t base = (c->flags & SF_ACCENT) ? 127u : (c->vel ? c->vel : 96u);
        c->vel = (uint8_t)clamp((int32_t)base + dv, 1, 127);
        c->flags &= (uint8_t)~SF_ACCENT;
    }
    if (!c->rat && !st_played(c) && (h = sp_rat(t, p, src, 0, f.len)) != 0)   /* (a played step has no ratchet) */
        c->rat = (uint8_t)((h - 1u) * 0x55u);           /* (each note: 2 bits) */
    *glen = (uint8_t)(SP_G1 + sp_vary(ti, p, src, SPL_GATE));
    return src == j ? 1u : 2u;
}

/* ---- the drums */
/* the sounds next to each in the kit (drums.c LANE_*): what an extra hit may land on */
static const uint16_t DSP_NB[DRUM_LANES] = {
    0, 0, 1u << 3 | 1u << 7, 1u << 2 | 1u << 7, 1u << 6 | 1u << 13, 1u << 4, 1u << 4, 1u << 2,
    1u << 7 | 1u << 3, 1u << 10, 1u << 9, 1u << 12, 1u << 4, 1u << 4, 1u << 15 | 1u << 13, 1u << 14};
#define DSP_GHOST (1u << 2 | 1u << 4 | 1u << 7 | 1u << 8 | 1u << 13)   /* snare, hat, rim, snare 2, shaker */
/* a hit SPICE adds on empty place (j, l): its velocity, 0 = none */
static uint32_t dsp_add(uint32_t p, uint32_t j, uint32_t l, uint32_t len, uint32_t used)
{
    uint32_t key = j * 16u + l, h, l2, near = used;
    if (!sp_free(TDRUM, j, l, len) || sp_from(TDRUM, p, j, l, len) != SP_NONE)
        return 0;
    for (l2 = 0; l2 < DRUM_LANES; l2++)
        if ((used >> l2) & 1u)
            near |= DSP_NB[l2];
    h = sp_hash(TRK_DRUM, key, SPL_XTRA);
    if (((used & DSP_GHOST) >> l) & 1u && sp_in8(TDRUM, p, SPL_GHOST, 18, 40, 30, j, l, len, dsp_el_empty, 0))
        return 22u + (h >> 8) % 20u;                    /* a ghost note */
    if (l < 2u && (p < 80u || !((used >> l) & 1u) || j % 4u == 0u))
        return 0;                                       /* (a kick: only from 80 %, off the beat, where the beat has one) */
    if (((near >> l) & 1u) && sp_in8(TDRUM, p, SPL_XTRA, 33, 55, l < 2u ? 15 : 25, j, l, len, dsp_el_empty, 0))
        return 55u + (h >> 16) % 41u;
    return 0;
}
/* a roll or a flam on the hit of (i, l) at vel: its sound's retrig for the step (its next trig ends it) */
static void __attribute__((noinline)) dsp_roll(uint32_t p, uint32_t i, uint32_t l, uint32_t vel, uint32_t slen, uint32_t late, uint32_t len)
{
    uint32_t hits, flam;
    if ((l < 2u && p < 80u) || slen < 64u || !(hits = sp_rat(TDRUM, p, i, l, len)))
        return;                                         /* (the kick: none below 80 %) */
    flam = hits == 2u && (sp_hash(TRK_DRUM, i * 16u + l, SPL_FLAM) & 1u);
    drt[l].per = flam ? slen / 8u : slen / hits;
    drt[l].len = flam ? slen / 8u + 1u : slen;
    drt[l].el = late;
    drt[l].nx = drt[l].per;
    drt[l].vel = (uint8_t)(flam ? vel * 3u / 4u : vel);
    drt[l].fade = (int8_t)(flam ? 0 : -48);
    drt[l].step = (uint8_t)i;
    drt[l].on = 1;
    drt[l].now = 1;
}
/* trig (i, l) about to play at vel (seq.c dtrig): its velocity as SPICE plays it, and a roll or flam if it has no retrig */
static uint32_t __attribute__((noinline)) dsp_hit(const track_t *t, uint32_t i, uint32_t l, uint32_t vel, uint32_t slen,
                                                  uint32_t late, uint32_t roll)
{
    uint32_t p = spice_pct(t);
    int32_t v = (int32_t)vel + sp_vary(TRK_DRUM, p, i * 16u + l, SPL_VEL) * 3 / 4;
    v = v < 1 ? 1 : v > 127 ? 127 : v;
    if (roll)
        dsp_roll(p, i, l, (uint32_t)v, slen, late, trk_len(t) < NSTEP ? trk_len(t) : NSTEP);
    return (uint32_t)v;
}
