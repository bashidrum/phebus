/* SPDX-License-Identifier: GPL-3.0-only */
/* (5 Dec 2026, Ben: "The filter value 0-100 is meaningless. Would be much preferred if it showed an actual hz value") every
 * filter cutoff the screen shows reads as the frequency its own engine makes at that setting, within 5 %, at several settings:
 *   the voice filter's CUTOFF on each engine and TYPE (ACID LP 24: the 303's own law, acid303.c bass303_set; JUNO LP 24: the
 *   Juno's ladder, juno_dsp.c jn_vcf_coef, its TPT gain at RESO 0 and 100; every other: vfilt.c vf_gain), HOME's CUTOFF knob,
 *   a lock of it, the drums' FLTR (HEX: lxr_dsp.c lx_svf_set; CLASSIC: CUTOFF_HZ, drum_synth.c), CLASSIC's HPF, the kit's
 *   FILTER and HOME FX's FILTER (the DJ filter, fx.c djf_block then dsp.c tsvf_coef's SVF_G, settled), an INSERT slot's
 *   TONE (CUTOFF_HZ), PERFORM's ranges (KK_CUT) and the isolator's crossovers (punch.c PL_X1HZ, PL_X2HZ) */
#define UI_PAGES_HARNESS_ONLY 1
#include "ui_pages_test.c"
#include <math.h>

static uint32_t fails_hz, checks_hz;
static double shown_hz(const char *s)                   /* "80 HZ", "850 HZ", "1.2K", "12K", "LP 1.2K", "HP 300" */
{
    double v;
    char *e;
    while (*s && (*s < '0' || *s > '9'))
        s++;
    v = strtod(s, &e);
    return *e == 'K' ? v * 1000.0 : v;
}
static void near(const char *what, int32_t setting, const char *shown, double hz)
{
    double got = shown_hz(shown), err = hz > 0 ? fabs(got - hz) / hz : fabs(got);
    checks_hz++;
    if (err > 0.05 && fabs(got - hz) > 1.0) {
        printf("hz: %-34s at %4d shows %-8s engine %8.1f Hz (%.1f %% off) FAIL\n", what, (int)setting, shown, hz, err * 100.0);
        fails_hz++;
    }
}
static double tpt_hz(double G) { return atan(G / (1.0 - G)) * (double)FS / M_PI; }   /* G = g / (1 + g), g = tan(pi f / fs) */

int main(void)
{
    static const int32_t V[] = {0, 10, 25, 40, 55, 64, 80, 96, 110, 120, 127};
    static const uint32_t ENG[] = {ENGI_ACID, ENGI_JUNO, ENGI_PRISM, ENGI_ELEM};
    uint32_t i, e, ty, k;
    char b[24];
    const char *u;
    bank_resolve();
    panel = PANEL_DEFAULT;
    layers_init();
    host_tracks_init();
    for (i = 0; i < NPART; i++) { trk_def_sound(&trk[i], i); trk[i].engine = trk[i].eng_req; }
    kit_set((uint32_t)(DRUM_DEFAULT_KIT));
    go_home();
    frames(4);
    song.sel = 0;
    for (e = 0; e < NELEM(ENG); e++)
        for (ty = 0; ty < VF_NTYPE; ty++)
            for (k = 0; k < 2u; k++)
                for (i = 0; i < NELEM(V); i++) {
                    track_t *t = &trk[0];
                    int32_t v = V[i];
                    double hz;
                    char what[40];
                    t->eng_req = (uint8_t)ENG[e];       /* (what the screen reads: the engine asked for) */
                    t->p[P_FTYPE] = (int16_t)ty;
                    t->p[P_FRES] = (int16_t)(k ? 100 : 0);
                    param_format(track_desc(t, P_FCUT), v, b, &u);
                    if (ty == VF_LP24 && ENG[e] == ENGI_ACID) {
                        static bass303_t B;
                        bass303_set(&B, BASS303_CUTOFF, v);
                        hz = B.cutoff;
                    } else if (ty == VF_LP24 && ENG[e] == ENGI_JUNO) {
                        jn_coef_t c;
                        jn_vcf_coef(&c, (uint32_t)(v << 8) >> 1, (uint32_t)t->p[P_FRES]);
                        hz = tpt_hz((double)c.g1 / 32768.0);
                    } else {
                        hz = tpt_hz((double)vf_gain(v << 8));
                    }
                    snprintf(what, sizeof what, "CUTOFF eng %u type %u res %d", (unsigned)ENG[e], (unsigned)ty, (int)t->p[P_FRES]);
                    near(what, v, b, hz);
                    if (!k && ty == 0u && i == 5u) {    /* HOME's CUTOFF knob, a lock's value: the same words */
                        const char *lab;
                        int32_t r;
                        char h[12];
                        t->p[P_FCUT] = (int16_t)v;
                        home_dial(0, &lab, h, &r);
                        near("HOME CUTOFF", v, h, hz);
                        param_format(lock_desc(t, P_FCUT), v, h, &u);
                        near("lock of CUTOFF", v, h, hz);
                    }
                }
    for (i = 0; i < NELEM(V); i++) {                    /* the drums: HEX, CLASSIC, CLASSIC's HPF */
        lx_par_t p;
        lx_svf_t c;
        memset(&p, 0, sizeof p);
        p.fcut = (uint8_t)V[i];
        p.ftype = LF_LP;
        lx_svf_set(&c, &p);
        dsp_format(DSP_CUT, dsp_desc(0, 0, DSP_CUT), V[i], b, &u);
        near("drum HEX CUTOFF", V[i], b, c.f * (double)LX_FS);
        dsp_format(DSP_S0 + DS_FREQ, dsp_desc(1, 0, DSP_S0 + DS_FREQ), V[i], b, &u);
        near("drum CLASSIC CUTOFF", V[i], b, CUTOFF_HZ[V[i]]);
        if (V[i]) {
            dsp_format(DSP_S0 + DS_HPF, dsp_desc(1, 0, DSP_S0 + DS_HPF), V[i], b, &u);
            near("drum CLASSIC HPF", V[i], b, CUTOFF_HZ[V[i]]);
        }
        param_format(&XS_DESC[XT_SOFT][0], V[i], b, &u);
        near("FX slot TONE", V[i], b, CUTOFF_HZ[V[i]]);
    }
    {   /* the DJ filter (the kit's FILTER, HOME FX's FILTER): settled at the knob, its SVF's own frequency */
        static const int32_t D[] = {-64, -50, -32, -16, -4, -1, 1, 4, 16, 32, 50, 63};
        for (i = 0; i < NELEM(D); i++) {
            djf_t f;
            tsvf_t c;
            int32_t n, g, ix;
            memset(&f, 0, sizeof f);
            for (n = 0; n < 400; n++)
                djf_block(&f, D[i], &c);
            ix = f.cut >> 8;
            g = SVF_G[ix] + (ix < 127 ? ((SVF_G[ix + 1] - SVF_G[ix]) * (f.cut & 255)) >> 8 : 0);
            param_format(&TP[P_TFLT], D[i], b, &u);
            near("kit FILTER (DJ)", D[i], b, atan((double)g / 4096.0) * (double)FS / M_PI);
            param_format(&GP[G_FILT], D[i], b, &u);
            near("HOME FX FILTER (DJ)", D[i], b, atan((double)g / 4096.0) * (double)FS / M_PI);
        }
        param_format(&TP[P_TFLT], 0, b, &u);
        checks_hz++, fails_hz += strcmp(b, "OFF") != 0;
    }
    {   /* PERFORM: every knob in Hz (KK_CUT: CUTOFF_HZ, punch.c px_hz's scale) */
        uint32_t p;
        for (p = 0; p < PF_NPAD; p++)
            for (k = 0; k < 4u; k++)
                if (PFD[p].k[k].kind == KK_CUT)
                    for (i = 0; i < NELEM(V); i++) {
                        int32_t r, v = clamp(V[i], PFD[p].k[k].lo, PFD[p].k[k].hi);
                        pf_knob_fmt(p, k, v, b, &r);
                        near("PERFORM RANGE", v, b, CUTOFF_HZ[v]);
                    }
    }
    for (i = 0; i < 12u; i++) {                         /* the isolator's crossovers */
        near("ISO LOW X", (int32_t)i, PL_X1[i], PL_X1HZ[i]);
        near("ISO HIGH X", (int32_t)i, PL_X2[i], PL_X2HZ[i]);
    }
    printf("hz: %u cutoffs shown in Hz within 5 %% of their engines' %s\n", (unsigned)checks_hz, fails_hz ? "FAIL" : "ok");
    return fails_hz != 0;
}
