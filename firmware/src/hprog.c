/* SPDX-License-Identifier: GPL-3.0-only */
/* (29 Nov 2026) THE PROGRESSIONS KEYS PROG plays, and the B-SIDE suggestions made from them (harmony.c uses them; included by
 * params.c, for the PROG knob's names) */
/* ---- the library */
enum { HX_T, HX_7, HX_9, HX_A9, HX_S4, HX_S2, HX_6, HX_11, HX_N };   /* a chord's extension: its scale degrees */
static const int8_t HX_DEG[HX_N][4] = {
    {0, 2, 4, -1},                                      /* T    1 3 5 */
    {0, 2, 4, 6},                                       /* 7    1 3 5 7 */
    {0, 2, 6, 8},                                       /* 9    1 3 7 9 (as CHORD 9TH) */
    {0, 2, 4, 8},                                       /* A9   1 3 5 9 */
    {0, 3, 4, -1},                                      /* S4   1 4 5 */
    {0, 1, 4, -1},                                      /* S2   1 2 5 */
    {0, 2, 4, 5},                                       /* 6    1 3 5 6 */
    {0, 2, 6, 10},                                      /* 11   1 3 7 11 */
};
#define HPC(d, e) ((uint8_t)((d) | (e) << 4))           /* a chord: its degree from the tonic (0 = I), extension; | HPB: borrowed */
#define HPB 8u
typedef struct {
    uint8_t grp, minor, n;                              /* its group (HG_NAME), its home (0 major, 1 minor), chords */
    uint8_t c[10];
} hprog_t;
enum { HG_FLOAT, HG_DISCO, HG_MELAN, HG_PEDAL, HG_LONG, HG_N };
static const char *const HG_NAME[HG_N] = {"FLOAT", "DISCO", "MELANCHOLY", "PEDAL", "LONG"};
/* written in the conventions of French house and filter disco: sevenths and ninths, loops that end on IV, ii, V or bVII so they
 * turn round instead of landing, the borrowed iv, bVI and bVII, ii-V movement, lines that step down, chords sharing a note.
 * /tmp/chords/library.md (for Ben) spells each one out in C major or A minor */
static const hprog_t HPROG[] = {
    {HG_FLOAT, 0, 4, {HPC(0, HX_7), HPC(2, HX_7), HPC(5, HX_7), HPC(3, HX_7)}},
    {HG_FLOAT, 0, 4, {HPC(3, HX_7), HPC(4, HX_T), HPC(2, HX_7), HPC(5, HX_9)}},
    {HG_FLOAT, 0, 4, {HPC(1, HX_9), HPC(2, HX_7), HPC(3, HX_7), HPC(4, HX_S4)}},
    {HG_FLOAT, 0, 4, {HPC(5, HX_9), HPC(3, HX_7), HPC(0, HX_A9), HPC(4, HX_S4)}},
    {HG_FLOAT, 0, 4, {HPC(3, HX_7), HPC(2, HX_7), HPC(0, HX_7), HPC(4, HX_A9)}},
    {HG_FLOAT, 0, 4, {HPC(5, HX_9), HPC(2, HX_7), HPC(3, HX_7), HPC(0, HX_A9)}},
    {HG_DISCO, 0, 4, {HPC(1, HX_7), HPC(4, HX_7), HPC(2, HX_7), HPC(5, HX_7)}},
    {HG_DISCO, 0, 4, {HPC(5, HX_7), HPC(1, HX_7), HPC(4, HX_7), HPC(0, HX_7)}},
    {HG_DISCO, 1, 4, {HPC(0, HX_9), HPC(6, HX_T), HPC(5, HX_7), HPC(6, HX_T)}},
    {HG_DISCO, 0, 4, {HPC(0, HX_7), HPC(5, HX_7), HPC(1, HX_7), HPC(4, HX_S4)}},
    {HG_DISCO, 0, 4, {HPC(1, HX_9), HPC(4, HX_7), HPC(0, HX_7), HPC(5, HX_9)}},
    {HG_DISCO, 0, 4, {HPC(3, HX_7), HPC(2, HX_7), HPC(1, HX_7), HPC(2, HX_7)}},
    {HG_DISCO, 0, 4, {HPC(0, HX_6), HPC(1, HX_7), HPC(2, HX_7), HPC(1, HX_7)}},
    {HG_MELAN, 1, 4, {HPC(0, HX_9), HPC(5, HX_7), HPC(2, HX_7), HPC(6, HX_T)}},
    {HG_MELAN, 0, 4, {HPC(0, HX_A9), HPC(5, HX_7), HPC(3, HX_7), HPC(3, HX_7) | HPB}},
    {HG_MELAN, 1, 6, {HPC(0, HX_7), HPC(3, HX_7), HPC(6, HX_7), HPC(2, HX_7), HPC(5, HX_7), HPC(4, HX_T) | HPB}},
    {HG_MELAN, 1, 4, {HPC(0, HX_9), HPC(4, HX_7), HPC(5, HX_7), HPC(3, HX_9)}},
    {HG_MELAN, 1, 4, {HPC(5, HX_7), HPC(6, HX_T), HPC(0, HX_9), HPC(4, HX_7)}},
    {HG_MELAN, 0, 4, {HPC(0, HX_7), HPC(5, HX_7) | HPB, HPC(6, HX_T) | HPB, HPC(3, HX_7)}},
    {HG_PEDAL, 0, 4, {HPC(0, HX_A9), HPC(5, HX_7), HPC(2, HX_7), HPC(2, HX_7) | HPB}},
    {HG_PEDAL, 1, 4, {HPC(0, HX_T), HPC(5, HX_7), HPC(3, HX_9), HPC(2, HX_T)}},
    {HG_PEDAL, 0, 4, {HPC(3, HX_A9), HPC(0, HX_A9), HPC(4, HX_S4), HPC(5, HX_7)}},
    {HG_LONG, 0, 8, {HPC(0, HX_7), HPC(2, HX_7), HPC(3, HX_7), HPC(2, HX_7), HPC(1, HX_7), HPC(0, HX_7), HPC(3, HX_7),
                                  HPC(4, HX_S4)}},
    {HG_LONG, 0, 7, {HPC(5, HX_7), HPC(1, HX_7), HPC(4, HX_7), HPC(0, HX_7), HPC(3, HX_7), HPC(6, HX_7), HPC(2, HX_7)}},
    {HG_LONG, 0, 10, {HPC(3, HX_7), HPC(4, HX_T), HPC(2, HX_7), HPC(5, HX_9), HPC(1, HX_7), HPC(2, HX_7), HPC(3, HX_7),
                                   HPC(4, HX_S4), HPC(5, HX_7) | HPB, HPC(6, HX_T) | HPB}},
    {HG_LONG, 1, 8, {HPC(0, HX_9), HPC(6, HX_T), HPC(5, HX_7), HPC(4, HX_7), HPC(3, HX_9), HPC(2, HX_7), HPC(5, HX_7),
                                  HPC(4, HX_T) | HPB}},
    {HG_LONG, 0, 6, {HPC(0, HX_7), HPC(1, HX_9), HPC(2, HX_7), HPC(3, HX_7), HPC(3, HX_7) | HPB, HPC(6, HX_T) | HPB}},
};
static const char *const N_PROG[] = {"FLOAT 4", "SUNRISE", "DRIFT UP", "GLIDE", "STEP DOWN", "AIRLOCK", "DISCO II-V",
                                      "STRUT", "BOOGIE", "ROLLER", "SATURDAY", "HUSTLE", "MIRROR", "SAD ROBOT",
                                      "BITTERSWEET", "NIGHT DRIVE", "TEARDROP", "RAINY", "COLD STAR", "FIFTH PIN",
                                      "PIN DOWN", "TWO TONE", "LONG WALK", "CIRCLE 7", "SUNSET 10", "SLOW BURN",
                                      "BACKDOOR"};
#define NHPROG (sizeof HPROG / sizeof HPROG[0])
_Static_assert(sizeof N_PROG / sizeof N_PROG[0] == NHPROG, "a name a progression");
#define HP_MAXN 10u
/* the B-SIDE knob: A (the progression as it is), then the five suggestions; and what each does, for the screen */
enum { HBS_A, HBS_REL, HBS_BOR, HBS_PIV, HBS_CIR, HBS_PED, HBS_N };
static const char *const N_BSIDE[HBS_N] = {"A", "RELATV", "BORROW", "PIVOT", "CIRCLE", "PEDAL"};
static const char *hbs_why(uint32_t b, uint32_t minor)
{
    static const char *const W[HBS_N * 2] = {"", "", "B: SAME LOOP A THIRD DOWN", "B: SAME LOOP A THIRD UP",
                                             "B: MINOR COLOURS BORROWED", "B: MAJOR COLOURS BORROWED",
                                             "B: PIVOT TO THE IV AREA", "B: PIVOT TO THE IV AREA",
                                             "B: FIFTHS WALK BACK TO A", "B: FIFTHS WALK BACK TO A",
                                             "B: A OVER ONE BASS NOTE", "B: A OVER ONE BASS NOTE"};
    return W[(b % HBS_N) * 2u + (minor & 1u)];
}
/* progression p as B-SIDE b makes it: its chords into c[HP_MAXN], its home (*minor), PEDAL (*ped); the count */
static uint32_t hp_get(uint32_t p, uint32_t b, uint8_t *c, uint32_t *minor, uint32_t *ped)
{
    const hprog_t *h = &HPROG[p % NHPROG];
    uint32_t n = h->n, j, d0 = h->c[0] & 7u, dim = h->minor ? 1u : 6u;   /* (dim: the key's diminished degree) */
    *minor = h->minor;
    *ped = b == HBS_PED;
    memcpy(c, h->c, HP_MAXN);
    switch (b) {
    case HBS_REL:                                       /* every chord a third away: two notes of three kept (the key's
                                                         * diminished chord borrowed: bVII, minor ii) */
        for (j = 0; j < n; j++) {
            uint32_t d = ((c[j] & 7u) + (h->minor ? 2u : 5u)) % 7u;
            c[j] = (uint8_t)((c[j] & 0xF0u) | d | (d == dim ? HPB : (c[j] & HPB)));
        }
        break;
    case HBS_BOR:                                       /* the chords the parallel key colours: major iii IV vi vii, minor i
                                                         * iv v (a borrowed bVII stays: unborrowed it is the diminished vii) */
        for (j = 0; j < n; j++)
            if (((h->minor ? 0x19u : 0x6Cu) >> (c[j] & 7u)) & 1u && !((c[j] & 7u) == dim && (c[j] & HPB)))
                c[j] ^= HPB;
        break;
    case HBS_PIV:                                       /* a fourth up, in the key: the IV area (vii: bVII; minor ii: ii) */
        for (j = 0; j < n; j++) {
            uint32_t d = ((c[j] & 7u) + 3u) % 7u;
            c[j] = (uint8_t)((c[j] & 0xF0u) | d | (d == dim ? HPB : (c[j] & HPB)));
        }
        break;
    case HBS_CIR:                                       /* fifths down to the V of the first chord: 4 or 6, sevenths */
        n = n <= 5u ? 4u : 6u;
        for (j = n; j-- > 0;) {
            uint32_t d = (d0 + 4u + 4u * (n - 1u - j)) % 7u;
            c[j] = HPC(d, HX_7);
        }
        if (h->minor)
            c[n - 1u] = HPC((d0 + 4u) % 7u, HX_T) | HPB;  /* (minor: the major V pulls back in) */
        break;
    default:
        break;
    }
    if (b == HBS_REL || b == HBS_PIV)                   /* (never a bare diminished triad: the key's dim borrowed, the
                                                         * parallel mode's dim not) */
        for (j = 0; j < n; j++)
            if ((c[j] & 7u) == (h->minor ? 6u : 1u) && (c[j] & HPB))
                c[j] &= (uint8_t)~HPB;
    return n;
}

