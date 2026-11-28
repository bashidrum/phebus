/* SPDX-License-Identifier: GPL-3.0-only */
/* The firmware in the browser: its UI and its audio as the host tests run them (tests/ui_pages_test.c: the
 * real ui*.c, sequencer, voices, engines and FX on a framebuffer, panel and storage doubles), compiled to
 * WebAssembly and run in an AudioWorklet. The exports are those of Felucca's browser build
 * (web/emu/felucca_web.c of hugelton/Felucca, GPL-3.0, itself after charlesvestal/fm1-x0x), so its page and
 * its worklet drive this one: the device's clock advances with the audio the worklet asks for.
 *   - the panel: buttons and encoders by their printed labels, the keys as fm1_in.notes, the LEDs read back
 *     through the FM-1's key matrix;
 *   - the screen: the harness's 240 x 240 RGB565 frame.
 * Not here (the harness has doubles for them): the flash (projects, user presets and settings are not
 * kept), USB, TRS MIDI, the boot and the power-on LED sweep.
 *   web/emu/build.sh  ->  build/emu/{sloop.wasm, worklet.js, index.html} */
#include <stdint.h>
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {      /* as hal/fm1_input.h: key id at (column, row bit) */
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};
#define UI_PAGES_HARNESS_ONLY 1
#include "../../tests/ui_pages_test.c"

#define EXPORT __attribute__((used, visibility("default")))
#undef __attribute__

/* output ring, stereo float: a frame of the device (16 ms: 22 blocks of audio, then the UI) at a time */
#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r, web_booted;
static float out_l[1024], out_r[1024];

static void web_frame(void)
{
    static int32_t o[CTL * 2];
    uint32_t q, i;
    for (q = 0; q < 22u; q++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            uint32_t k = (ring_w++ % RING) * 2u;
            ring[k] = (float)o[2u * i] / 32768.0f;
            ring[k + 1] = (float)o[2u * i + 1u] / 32768.0f;
        }
        for (i = 1; i < CTL; i += 2u) {              /* the scope, as audio.c fills it (the visualiser) */
            scope_bufr[scope_w & (SCOPE_N - 1u)] = vis_tap[2u * i + 1u];
            scope_buf[scope_w++ & (SCOPE_N - 1u)] = vis_tap[2u * i];
        }
    }
    ui_input();
    ui_leds();
    ui_draw();
    fm1_ms += 16;
}

EXPORT float *web_out_l(void) { return out_l; }
EXPORT float *web_out_r(void) { return out_r; }
/* n frames (<= 1024) into out_l / out_r: the device runs until they exist */
EXPORT void web_render(uint32_t n)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    while (web_booted && ring_w - ring_r < n)
        web_frame();
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = ring[i];
        out_r[k] = ring[i + 1];
    }
}

/* the flash: none (the page's saved sectors go nowhere; nothing is written) */
static uint8_t nor[0x100000];
EXPORT uint8_t *web_nor(void) { return nor; }
EXPORT uint32_t web_nor_size(void) { return sizeof nor; }
EXPORT void web_nor_erase(void) { memset(nor, 0xFF, sizeof nor); }
EXPORT uint32_t web_flash_writes_count(void) { return 0; }

static int sim_bank_hook(uint32_t op);                /* (the bank, below) */
/* power on: the factory sounds on the three synth tracks, the default kit, empty patterns, TRACKS */
EXPORT void web_boot(void)
{
    uint32_t i;
    if (web_booted)
        return;
    bank_resolve();
    panel = PANEL_DEFAULT;
    layers_init();
    settings.palette = 4;
    palette_set(4);
    host_tracks_init();
    song.g[G_BPM] = 90;                               /* (as SLOOP powers on) */
    song.g[G_ROUTE] = (int16_t)lights_min;            /* (as main.c: the FM-1's settings, CH 1 follows the selection */
    song.g[G_KNOBS] = (int16_t)midi_knobs;            /* and a controller's knobs 70-77 are the EDIT knobs) */
    for (i = 0; i < NPART; i++) {
        set_engine_of(&trk[i], TRK_DEF[i][0]);
        apply_preset_to(&trk[i], TRK_DEF[i][1]);
        trk[i].engine = trk[i].eng_req;
    }
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    go_home();
    ui.force = 1;
    boot_t = 0;                                       /* (KARMA 3.0: the boot animation) */
    bank_hook = sim_bank_hook;                        /* (the bank: in this page's memory) */
    web_booted = 1;
}

/* the project, as the FM-1 saves one (project.c, format 8 since PHEBUS wave 2: tracks, steps, locks, conditions, the
 * drum trigs, the globals a project holds; since wave 3 its own kit too): the page keeps it in the browser (a reload brings it back) and in a file (SAVE / OPEN PATTERN).
 * web_proj_get: what plays now into the buffer; web_proj_put: the buffer's n bytes loaded (any format the FM-1 reads),
 * 0 = not a project */
#define PROJ_HOST 1                                  /* project.c: the format, capture and apply (the flash is none) */
#include "../../firmware/src/project.c"
static project_t web_proj;
EXPORT uint32_t web_proj_size(void) { return sizeof web_proj; }
EXPORT uint8_t *web_proj_buf(void) { return (uint8_t *)&web_proj; }
EXPORT uint8_t *web_proj_get(void)
{
    proj_capture(&web_proj);
    return (uint8_t *)&web_proj;
}
EXPORT uint32_t web_proj_put(uint32_t n)
{
    static proj_core_t q;
    uint32_t i;
    if (n > sizeof web_proj || !proj_import(&q, &web_proj, (int)n, PROJ_V7_TMP))   /* (an older one: through format 7) */
        return 0;
    proj_kit_take((const uint8_t *)&web_proj, (int)n, &q); /* (PHEBUS wave 3: the project's own kit, in its ext) */
    proj_apply(&q, 1);
    song.sel = (uint8_t)(q.sel < NTRK ? q.sel : 0u);
    for (i = 0; i < NPART; i++)
        trk[i].engine = trk[i].eng_req;
    ui.force = 1;
    return 1;
}

/* (the bank, Ben 22:45) SAVE > PROJECT in the simulator: the bank is a project kept in this page's memory (as project.c keeps
 * one in flash): KEEP copies what plays into it, SWAP exchanges the two, NEW starts afresh. A reload of the page empties it
 * (the simulator keeps nothing, as before). The patterns A to D are the harness's stand-in here (A and B always "stored"),
 * so the bank keeps the working project only */
static project_t sim_bank, sim_live;
static void sim_bank_sum(void)
{
    uint32_t r = arrangement_ready();
    for (bank_np = 0; r; r &= r - 1u)
        bank_np++;
    bank_bpm = sim_bank.c.g[G_BPM];
}
static int sim_bank_hook(uint32_t op)
{
    if (op == 0u) {
        proj_capture(&sim_bank);
        drum_kit_name(bank_kit, sizeof bank_kit);
        bank_has = 1;
        sim_bank_sum();
    } else if (op == 1u) {
        char k[9];
        drum_kit_name(k, sizeof k);
        proj_capture(&sim_live);
        memcpy(&web_proj, &sim_bank, sizeof web_proj);
        if (!web_proj_put(sizeof web_proj))
            return -3;
        transport_req = 2;
        sim_bank = sim_live;
        str_cpy(bank_kit, k, sizeof bank_kit);
        sim_bank_sum();
    } else {
        project_new();
    }
    return 0;
}

/* a short pattern on the four tracks, to hear and to look at (the page's DEMO button); PLAY is the page's */
EXPORT void web_demo(void)
{
    static const uint8_t BEAT[16] = {0x11, 0x10, 0x10, 0x10, 0x14, 0x10, 0x10, 0x21, 0x11, 0x10, 0x01, 0x10, 0x1C, 0x10, 0x10, 0x20};
    static const uint8_t BASS[16] = {36, 0, 0, 36, 0, 0, 39, 0, 36, 0, 0, 43, 0, 41, 0, 0};
    static const uint8_t LEAD[16] = {0, 0, 72, 0, 75, 0, 0, 79, 0, 77, 0, 0, 75, 0, 72, 0};
    uint32_t j;
    for (j = 0; j < NTRK; j++) {
        steps_clear(&trk[j]);
        trk[j].p[P_SLEN] = 16;
    }
    for (j = 0; j < 16u; j++) {
        if (BEAT[j] & 1u) dtest_set(j, 0, LV_HARD, 0);   /* (the drum trigs: a level's velocity, a ratchet's retrig) */
        if (BEAT[j] & 4u) dtest_set(j, 2, LV_NORM, 0);
        if (BEAT[j] & 8u) dtest_set(j, 3, LV_GHOST, 0);
        if (BEAT[j] & 0x10u) dtest_set(j, 4, j % 4u ? LV_SOFT : LV_NORM, j == 14u ? 2u : 0u);
        if (BEAT[j] & 0x20u) dtest_set(j, 5, LV_NORM, 0);
        if (BASS[j]) { trk[1].step[j].n = 1; trk[1].step[j].note[0] = BASS[j]; trk[1].step[j].time = ST_NOTE; }   /* (voice 2 the bass) */
        if (LEAD[j]) { trk[2].step[j].n = 1; trk[2].step[j].note[0] = LEAD[j]; trk[2].step[j].time = ST_NOTE; }
    }
    for (j = 0; j < 16u; j += 8u) {
        trk[0].step[j].n = 3; trk[0].step[j].note[0] = 60; trk[0].step[j].note[1] = 63; trk[0].step[j].note[2] = 67;
        trk[0].step[j].time = ST_NOTE;                   /* (voice 1 the chords) */
    }
    for (j = 0; j < NTRK; j++)
        trk[j].seq_active = 1;
    song.g[G_BPM] = 120;
    ui.force = 1;
}

/* input, by the printed labels: buttons bit b = B_FX .. B_OCTUP (panel.c), keys bit k = key k (F3 .. G5),
 * encoders by role (EN_SELECT .. EN_K4), MASTER 0..1023 */
EXPORT void web_buttons(uint32_t labels)
{
    uint32_t m = 0, b, old = fm1_in.buttons;
    for (b = 0; b < NB; b++)
        if ((labels >> b) & 1u)
            m |= 1u << panel.btn[b];
    edges_btn |= m & ~old;
    fm1_in.buttons = m;
}
EXPORT void web_keys(uint32_t mask) { fm1_in.notes = mask & ((1u << 27) - 1u); }
EXPORT void web_enc(uint32_t role, int32_t n)
{
    if (role < NE)
        encs[panel.enc[role] % 7u] += n * panel.dir[role];
}
EXPORT void web_master(uint32_t v)                    /* (wave 10: as main.c, the pot through ui_master.c: the volume, or with a
                                                       * button held its pair, relative) */
{
    master_in((int32_t)(v > 1023u ? 1023u : v));
}
/* a channel message from Web MIDI, as a USB-MIDI packet arrives (usb.c): 0 = the ring was full */
EXPORT uint32_t web_midi(uint32_t status, uint32_t d1, uint32_t d2)
{
    if (status < 0x80u || status >= 0xF0u)
        return 1;
    if (mi_w - mi_r >= MQ)
        return 0;
    midi_in_q[mi_w % MQ] = (status >> 4) | status << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24;
    mi_w++;
    return 1;
}

/* the LEDs: bit b = the button labelled b lit, keys bit k; the glow (and the backlight) as dim */
static uint32_t led_on(const uint8_t *l, uint32_t id)
{
    uint32_t c, r;
    for (c = 0; c < FM1_NCOL; c++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][c] == (int8_t)id)
                return (l[c] >> r) & 1u;
    return 0;
}
static uint32_t led_buttons(const uint8_t *l)
{
    uint32_t b, m = 0;
    for (b = 0; b < NB; b++)
        m |= led_on(l, panel.btn[b]) << b;
    return m;
}
static uint32_t led_keys(const uint8_t *l)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++)
        m |= led_on(l, 14u + k) << k;
    return m;
}
EXPORT uint32_t web_lit_buttons(void) { return led_buttons(fm1_led); }
EXPORT uint32_t web_lit_keys(void) { return led_keys(fm1_led); }
EXPORT uint32_t web_dim_buttons(void) { return led_buttons(fm1_led_dim); }   /* the glow */
EXPORT uint32_t web_dim_keys(void) { return led_keys(fm1_led_dim); }
/* (wave 11) the backlight, a third level (the lights of a hold in QUIET, the menu's LIGHTS and KEYS), 0 when its pulse is 0 */
EXPORT uint32_t web_bg_buttons(void) { return fm1_led_bg_ns ? led_buttons(fm1_led_bg) : 0u; }
EXPORT uint32_t web_bg_keys(void) { return fm1_led_bg_ns ? led_keys(fm1_led_bg) : 0u; }
EXPORT uint32_t web_dim_level(void) { return 0; }
EXPORT uint32_t web_breath_buttons(void) { return 0; }
EXPORT uint32_t web_breath_keys(void) { return 0; }

EXPORT uint16_t *web_screen(void) { return screen; }
EXPORT uint32_t web_screen_draws(void) { return fm1_ms; }     /* (a frame drawn: sent again) */
EXPORT uint32_t web_now_ms(void) { return fm1_ms; }
EXPORT uint32_t web_playing(void) { return song.playing; }
EXPORT uint32_t web_sample_rate(void) { return FS; }
