/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Physical panel: which matrix button / encoder carries which printed label.
 * The default table can be overridden by HARDWARE CALIBRATION (hold OCT- and
 * OCT+ while powering on), which asks for each label in turn. The learned
 * table lives in .noinit and, with FELUCCA_FLASH, in flash with the settings
 * (project.c). */
/* (B_SCL: the button printed SEL, the key / scale button between FX and ENV) */
enum { B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC,
       B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
static const char *const B_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE",
                                        "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"};
static const char *const E_NAME[NE] = {"SELECT", "ALGORITHM", "PRESETS", "KNOB 1", "KNOB 2",
                                        "KNOB 3", "KNOB 4"};
#define PANEL_MAGIC 0x50414E35u          /* "PAN5": bump when PANEL_DEFAULT changes */

typedef struct {
    uint32_t magic;
    uint8_t btn[NB];             /* matrix button id (0..13) per label */
    uint8_t enc[NE];             /* matrix encoder (0..6) per role */
    int8_t dir[NE];              /* +1 / -1 so that clockwise is + */
} panel_t;
panel_t panel __attribute__((section(".noinit")));

static const panel_t PANEL_DEFAULT = {
    PANEL_MAGIC,
    {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1},   /* PLAY = 12, REC = 13 */
    {0, 1, 6, 2, 3, 4, 5},                           /* SELECT = enc 0, ALGORITHM = enc 1, PRESETS = enc 6 */
    {1, 1, 1, 1, 1, 1, 1},
};

static void panel_init(void)                     /* also after a flash load: ids are used as array indexes and shifts */
{
    uint32_t i, ok = panel.magic == PANEL_MAGIC;
    for (i = 0; ok && i < NB; i++)
        ok = panel.btn[i] < 14u;
    for (i = 0; ok && i < NE; i++)
        ok = panel.enc[i] < 7u && (panel.dir[i] == 1 || panel.dir[i] == -1);
    if (!ok)
        panel = PANEL_DEFAULT;
}

static uint32_t panel_btn_of(uint32_t matrix_id)        /* label of a matrix button, NB if none */
{
    uint32_t b;
    for (b = 0; b < NB; b++)
        if (panel.btn[b] == matrix_id)
            return b;
    return NB;
}

static void panel_led(uint32_t label, int on) { fm1_led_key(panel.btn[label], on); }

/* steps of a role, + = clockwise */
static uint32_t ui_input_ms;                    /* the last button, key or knob turn (ui_input.c; autosave) */
static uint32_t home_ret;                       /* (Ben, 26 Nov 2026) where leaving HOME's screensaver goes back to, taken at the
                                                 * first HOME of a run of HOME presses: 0 none; bit 0 set, 1 ui.home, 2 the
                                                 * STUTTER lane's screen, 3..4 drum_keys, 8..15 ui.page, 16..19 the layer kept
                                                 * open. Anything else touched (a button, a key, a knob) drops it (ui_nav.c) */
/* the knobs (roles, bit per EN_*) not to be read again in this UI pass (ui_input: a layer took them, #102 of
 * Felucca): panel_enc returns 0 and leaves their detents for the next pass */
static uint32_t enc_hold;
static void knob_touched(int32_t phys);                /* (ui_lights.c: a knob turned; phys: the panel's own, not MIDI's) */
static void big_touch(uint32_t role);                  /* (ui_big.c: the big overlay goes; the turn does its job) */
static int32_t panel_enc(uint32_t role)
{
    int32_t s, phys;
    if ((enc_hold >> role) & 1u)
        return 0;
    s = phys = fm1_enc_take(panel.enc[role]) * panel.dir[role];
    if (role < NE && midi_enc[role]) {                  /* a MIDI controller's knob as this rotary (seq.c, KNOBS PANEL) */
        fm1_irq_off();
        s += midi_enc[role];
        midi_enc[role] = 0;
        fm1_irq_on();
    }
    if (s) {
        ui_input_ms = fm1_ms, home_ret = 0;        /* a knob turning is not idle either: autosave waits */
        knob_touched(phys);
        big_touch(role);
    }
    return s;
}

/* user settings that survive a reset */
#define SETTINGS_MAGIC 0x53455433u              /* "SET3" */
struct { uint32_t magic, palette, lowcut, zoom; } settings __attribute__((section(".noinit")));

/* the lights (menu LIGHTS / KEYS / NOTES), for playing in the dark: kept in flash with the settings
 * (project.c persist_t.lights), read at every boot; not in .noinit, so nothing there moves. The same
 * word keeps SYNC and the REC screen's START (seq.c rec_count; bit 9 was KARMA's MODE, free take: written 0, ignored) and, in
 * LIGHTS' spare top bit 3, SCREEN > SAVER OFF (Ben, 26 Nov 2026) */
enum { LIGHTS_OFF, LIGHTS_LOW, LIGHTS_MID, LIGHTS_HIGH, LIGHTS_N };
enum { KEYS_OFF, KEYS_C, KEYS_WHITE, KEYS_ALL, KEYS_N };   /* (ALL: SLOOP 2.4; an older SLOOP reads it as OFF) */
static uint8_t lights_lvl, lights_keys;
static uint8_t lights_notes;                   /* 1: on a synth track the sounding notes light their keys */
/* (wave 11, Ben 23 Nov 2026, 10:46: "We should have settings for how much of a disco you can put on in the global settings. For
 * example, it might be a dick move to have it flashing for 11hrs on a flight to Mexico. But I'd want it flashing if I was ever
 * shooting some content with it") GLO > DEVICE > LIGHTS > DISCO: QUIET (only what is needed to work, dim, nothing moves),
 * NORMAL (as before), SHOW (everything moves). A ceiling over LIGHTS, KEYS and NOTES (ui_lights.c). Kept in the settings'
 * word, bits 30..31 (as disco ^ 1: an older word's 0 reads NORMAL) */
enum { DISCO_QUIET, DISCO_NORMAL, DISCO_SHOW, DISCO_N };
static uint8_t disco = DISCO_NORMAL;
static uint8_t lights_sync;                    /* GLO > SYSTEM > SYNC (G_SYNC), kept here: 0 INT, 1 USB, 2 TRS */
static uint8_t lights_mout;                    /* GLO > SYSTEM > MIDI (G_MIDI): 1 = the sequencer goes to MIDI OUT too */
static uint8_t lights_min = 2;                 /* GLO > SYSTEM > IN (G_ROUTE): 0 NOTES, 1 CLOCK only, 2..17 (2.6) CH 1..16
                                                * (2026-10-20: that channel follows the selected track; the default) */
static uint8_t midi_knobs = 4;                 /* GLO > MIDI 3 > KNOBS (G_KNOBS): 0 GM, 1 CC 70-77, 2 CC 1-8, 3 AUTO (both)
                                                * = the EDIT knobs, 4 PANEL (both: the panel's rotaries) */
/* 2.6: GLO > MIDI CH1 CH2 CH3, GLO > DRUMS > CH, GLO > MIDI > OTHER: settings of the FM-1 (kept with the MIDI LEARN map
 * after the SYN kits: project.c midi_part), mirrored in song.g (felucca_init) */
#define MIDI_SET_DEF {1, 2, 3, 10, 0, 2}            /* CH1 CH2 CH3, drums, OTHER, (2.6) BEND */
static uint8_t midi_set[6] = MIDI_SET_DEF;
static const uint16_t LIGHTS_NS[LIGHTS_N] = {0u, 500u, 1000u, 2000u};   /* the backlight pulse a frame (ns): a lit
                                                * LED ~95 us, the glow (landmarks) 4 us (fm1_input.h) */
static uint8_t usb_serial;                      /* menu USB SERIAL: 1 = the serial console presented (usb.c) */
static uint8_t usb_stems_set;                   /* menu USB AUDIO = STEMS: the 6 channels at the next start (usb.c) */
#ifndef USB_STEMS_NOW
#define USB_STEMS_NOW 0                         /* (a build without usb.c: the host tests of the UI) */
#endif
#define VIS_N 5u                                /* the screensavers: FLOW, EYES, DESERT, THIRD EYE, BEACH (ui_vis.c) */
static uint8_t vis_style;                       /* the screensaver shown, 0..VIS_N-1 (ui_vis.c) */
static uint32_t saver_off_get(void);            /* (Ben, 26 Nov 2026) GLO > DEVICE > SCREEN > SAVER OFF: bit 3 (ui_input.c) */
static void saver_off_set(uint32_t off);
static uint32_t lights_word(void)
{
    return (uint32_t)lights_lvl | (uint32_t)lights_keys << 4 | (uint32_t)(lights_notes != 0u) << 8 |
           saver_off_get() << 3 |                                                      /* SAVER OFF: LIGHTS' spare top bit
                                                * (four levels: 0 in every older word, so 30 S) */
           (uint32_t)(rec_count != 0u) << 10 | (uint32_t)(usb_full != 0u) << 11 |
           (uint32_t)(lights_sync % 3u) << 12 | (uint32_t)(lights_mout != 0u) << 14 | (uint32_t)(lights_min == 1u) << 15 |
           (uint32_t)(usb_serial != 0u) << 16 | (uint32_t)(vis_style % VIS_N) << 17 |
           (uint32_t)(lights_min >= 2u && lights_min <= 17u ? lights_min - 1u : 0u) << 21 |  /* 2.6: CH n (n 1..16; 0 none) */
           (uint32_t)((midi_knobs ^ 4u) & 7u) << 26 |                                  /* KNOBS (2026-10-20; 0: PANEL) */
           (uint32_t)(usb_stems_set != 0u) << 29 |                                     /* USB AUDIO = STEMS (KARMA 3.0) */
           (uint32_t)((disco ^ 1u) & 3u) << 30;                                        /* (wave 11) DISCO, 0: NORMAL */
}
static void lights_from_word(uint32_t w)
{
    lights_lvl = (uint8_t)((w & 7u) < LIGHTS_N ? (w & 7u) : LIGHTS_OFF);
    saver_off_set((w >> 3) & 1u);
    lights_keys = (uint8_t)(((w >> 4) & 15u) < KEYS_N ? ((w >> 4) & 15u) : KEYS_OFF);
    lights_notes = (uint8_t)((w >> 8) & 1u);
    disco = (uint8_t)(((w >> 30) ^ 1u) & 3u);
    if (disco >= DISCO_N)
        disco = DISCO_NORMAL;
    rec_count = (uint8_t)((w >> 10) & 1u);
    usb_full = (uint8_t)((w >> 11) & 1u);       /* menu USB AUDIO (fx.c) */
    lights_sync = (uint8_t)(((w >> 12) & 3u) % 3u);
    lights_mout = (uint8_t)((w >> 14) & 1u);    /* GLO > SYSTEM > MIDI (seq.c) */
    lights_min = (uint8_t)((w >> 15) & 1u);     /* GLO > SYSTEM > IN (seq.c) */
    if (((w >> 21) & 31u) >= 1u && ((w >> 21) & 31u) <= 16u)
        lights_min = (uint8_t)(((w >> 21) & 31u) + 1u);   /* 2.6: CH n (an older SLOOP reads NOTES) */
    midi_knobs = (uint8_t)(((w >> 26) & 7u) ^ 4u);
    if (midi_knobs > 4u)
        midi_knobs = 4u;
    usb_serial = (uint8_t)((w >> 16) & 1u);
    usb_stems_set = (uint8_t)((w >> 29) & 1u);
    if (usb_stems_set)
        usb_full = 0;
    vis_style = (uint8_t)(((w >> 17) & 15u) % VIS_N);   /* the screensaver (ui_vis.c) */     /* menu USB SERIAL (usb.c usb_cdc_on, at the next start); 0 in 2.3 = OFF */
}

static void settings_save(void);              /* project.c: flash copy (FELUCCA_FLASH) */
static uint8_t settings_later;                 /* changed while playing: saved once stopped (project.c) */

static void settings_init(void)
{
    if (settings.magic != SETTINGS_MAGIC || settings.palette >= NPALETTES) {
        settings.magic = SETTINGS_MAGIC;
        settings.palette = 4;                  /* MONO (default) */
        settings.lowcut = 0;
        settings.zoom = 0;                     /* large readout of the touched value: off */
    }
    palette_set(settings.palette);
    fx_lowcut = (uint8_t)(settings.lowcut != 0);
}
