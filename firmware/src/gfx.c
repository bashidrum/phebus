/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Small-canvas renderer (no full framebuffer). Draw text/lines into
 * an off-screen strip, then blit it in one DMA transfer. Pixels are stored
 * byte-swapped (the panel takes RGB565 big-endian). */
typedef struct {               /* proportional, see tools/gen_font.py */
    uint8_t h;
    uint8_t pad;               /* bitmap starts this many pixels left of the pen */
    uint8_t first, last;
    uint8_t sh;                /* 1: the bitmaps are another font's, drawn at 2x (L = S at 2x, no copy); 2: at 4x (XL) */
    const uint8_t *adv;        /* advance per glyph */
    const uint8_t *bw;         /* bitmap width per glyph (starts FONT_PAD left of the pen) */
    const uint16_t *off;       /* byte offset of each glyph */
    const uint8_t *data;
    uint8_t bits;              /* SLOOP 2.6: 1 = 1 bit a pixel (a pixel font: glyph rows one after the other, high
                                * bit first, each glyph from a whole byte); 0 = 2 pixels a byte, alpha 0..15 */
} felucca_font_t;
#include "felucca_font.h"

#define CV_MAX (240u * 124u)      /* the graph strip is 240 x 124 */
static uint16_t cv_px[CV_MAX] __attribute__((section(".pool")));
static uint32_t cv_w, cv_h;
static int32_t cv_oy;            /* y offset for graph drawing */

#define RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define C_BLACK 0x0000u
#define C_WHITE 0xFFFFu              /* accent only: what is being touched / where we are */
/* The screen is five steps of grey, darkest to brightest, plus white (the voices' colours are their own): one ramp for every
 * screen (review of 1.0.15, Ben 4 Dec 2026: "one 5-step grey ramp"; ui_studio.c's TE_G1..TE_G4 and ui_op.c's line-art greys
 * are these). Steps 1 and 2 are for boxes, rules and tracks only, never for text: text is step 3 or brighter (4.5:1 or more on
 * black; the label grey 7:1) */
#define G_1 RGB(32, 32, 36)          /* 1 rules, tiles, separators */
#define G_2 RGB(60, 60, 66)          /* 2 empty steps, dial tracks, outlines of what is off (never text) */
#define G_3 RGB(150, 150, 158)       /* 3 labels, what is off or unused (the dimmest text) */
#define G_4 RGB(196, 196, 204)       /* 4 secondary text */
#define G_5 RGB(232, 232, 238)       /* 5 values, curves */
#define C_LINE G_1
#define C_DIM G_2
#define C_GRAY G_3
#define C_AMB G_4
#define C_HI G_5

static inline uint16_t swap16(uint32_t c) { return (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8)); }

static uint8_t cv_dimmed;                /* (wave 12) the canvas dimmed already (QUIET: gfx.c cv_dim) */
static void cv_begin(uint32_t w, uint32_t h, uint16_t bg)
{
    uint32_t i, n;
    if (w * h > CV_MAX)
        h = CV_MAX / w;
    lcd_sync();                     /* the last blit may still read cv_px */
    cv_w = w;
    cv_h = h;
    cv_dimmed = 0;
    n = w * h;
    for (i = 0; i < n; i++)
        cv_px[i] = swap16(bg);
}

/* (wave 12, Ben 23 Nov 13:35: "QUIET also dims the screen") the screen dimmed in software: every pixel of a canvas scaled to
 * 9/16 of its level (about -5 dB) as it goes to the panel, here, where every band of the screen passes. The FM-1's LCD
 * backlight is a plain GPIO (PA2, on or off: hal/fm1_lcd_hw.h), so the light itself cannot be dimmed without a hal change;
 * this lowers what the panel shows instead (the backlight's own current is unchanged: no battery saved). The panel's own
 * brightness register is asked too (lcd.c lcd_brightness), in case a module honours it */
static uint8_t scr_dim;
static void cv_dim(uint16_t *p, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        uint32_t c = swap16(p[i]), r = ((c >> 11) * 9u) >> 4, g = (((c >> 5) & 63u) * 9u) >> 4, b = ((c & 31u) * 9u) >> 4;
        p[i] = swap16(r << 11 | g << 5 | b);
    }
}
static void scr_set_dim(uint32_t on)                    /* (ui: DISCO QUIET on, off) */
{
    scr_dim = (uint8_t)(on != 0);
#ifdef LCD_HAS_BRIGHTNESS
    lcd_brightness(on ? 0x60u : 0xFFu);
#endif
}
static void cv_blit(uint32_t x, uint32_t y)
{
    if (scr_dim && !cv_dimmed)
        cv_dim(cv_px, cv_w * cv_h), cv_dimmed = 1;
    lcd_blit(x, y, cv_w, cv_h, cv_px);
}

/* canvas rows r0 .. cv_h-1 only, to screen row y + r0 */
static void cv_blit_from(uint32_t x, uint32_t y, uint32_t r0)
{
    if (scr_dim && !cv_dimmed)
        cv_dim(cv_px, cv_w * cv_h), cv_dimmed = 1;
    if (r0 < cv_h)
        lcd_blit(x, y + r0, cv_w, cv_h - r0, cv_px + r0 * cv_w);
}

/* (the screen's cues, 5 Dec 2026) the 2 x 2 checker of a dissolve: while cv_msk is set, only the 2 x 2 cells whose phase
 * ((x / 2 + y / 2) & cv_msk_m) == cv_msk_v take paint, the rest keep what is under them (what goes, half of it, then a quarter:
 * no blending maths). 0: every pixel (the usual) */
static uint8_t cv_msk, cv_msk_m, cv_msk_v;
static inline int cv_msk_off(int32_t x, int32_t y)
{
    return cv_msk && ((((uint32_t)x >> 1) + ((uint32_t)y >> 1) * (cv_msk_m == 3u ? 2u : 1u)) & cv_msk_m) != cv_msk_v;
}
static inline void cv_pset(int32_t x, int32_t y, uint16_t c)
{
    y += cv_oy;
    if ((uint32_t)x < cv_w && (uint32_t)y < cv_h && !cv_msk_off(x, y))
        cv_px[(uint32_t)y * cv_w + (uint32_t)x] = swap16(c);
}

static void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t x1 = x + w, y1 = y + h + cv_oy, i;
    uint16_t sc = swap16(c);
    y += cv_oy;                             /* clipped once, then filled row by row */
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x1 > (int32_t)cv_w)
        x1 = (int32_t)cv_w;
    if (y1 > (int32_t)cv_h)
        y1 = (int32_t)cv_h;
    if (cv_msk) {                           /* (a dissolve: its checker) */
        for (; y < y1; y++)
            for (i = x; i < x1; i++)
                if (!cv_msk_off(i, y))
                    cv_px[(uint32_t)y * cv_w + (uint32_t)i] = sc;
        return;
    }
    for (; y < y1; y++)
        for (i = x; i < x1; i++)
            cv_px[(uint32_t)y * cv_w + (uint32_t)i] = sc;
}

static void cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy, guard = 2000;
    while (guard--) {                       /* bounded: a line is never longer than 480 px */
        int32_t e2 = 2 * err;               /* both tests use the same error value */
        cv_pset(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

/* glyph index of a character: the screen shows capitals only (SLOOP 2.6: bold capitals read better on the
 * small screen), so lower case folds to upper case, Latin-1 too (\xfc -> \xdc; not the division sign, nor sharp
 * s and y diaeresis, which have none); anything missing (and C1 controls) draws as '?' */
static uint32_t glyph(const felucca_font_t *f, uint32_t ch)
{
    if ((ch >= 'a' && ch <= 'z') || (ch >= 0xE0u && ch <= 0xFEu && ch != 0xF7u))
        ch -= 32u;
    if (ch < f->first || ch > f->last || (ch >= 127u && ch < 160u))
        ch = '?';
    return ch - f->first;
}

/* (the screen's cues, 5 Dec 2026: nothing he must read under 32 px tall at rest) the host tests count the text drawn in a face
 * under 32 px tall outside the places that may (the track strip, the settings' rows, LOAD, ABOUT); nothing on the device */
#ifdef CUE_TEXT_AUDIT
static uint32_t cv_small_n;
static uint8_t cv_small_ok;
#define CV_SMALL(f) do { if ((f)->h < 32u && !cv_small_ok) cv_small_n++; } while (0)
#define CV_SMALL_OK(on) (cv_small_ok = (uint8_t)(on))
#else
#define CV_SMALL(f) ((void)0)
#define CV_SMALL_OK(on) ((void)0)
#endif
/* text, alpha-blended onto black with colour c; returns the end x */
static int32_t cv_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    uint16_t ramp[16];
    uint32_t r = c >> 11, g = (c >> 5) & 63u, b = c & 31u, a;
    for (a = 0; a < 16u; a++)
        ramp[a] = (uint16_t)(((r * a / 15u) << 11) | ((g * a / 15u) << 5) | (b * a / 15u));
    if (*s)
        CV_SMALL(f);
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), gx, gy, w, bpr;
        const uint8_t *gd;
        w = f->bw[gi];
        gd = f->data + f->off[gi];
        if (f->bits == 1u) {                           /* on / off pixels: full colour where a bit is set */
            uint32_t sw = w >> f->sh;
            for (gy = 0; gy < f->h; gy++)
                for (gx = 0; gx < w; gx++) {
                    uint32_t i = (gy >> f->sh) * sw + (gx >> f->sh);
                    if ((gd[i >> 3] >> (7u - (i & 7u))) & 1u)
                        cv_pset(x - f->pad + (int32_t)gx, y + (int32_t)gy, ramp[15]);
                }
            x += f->adv[gi];
            continue;
        }
        bpr = ((w >> f->sh) + 1u) / 2u;
        for (gy = 0; gy < f->h; gy++)
            for (gx = 0; gx < w; gx++) {
                uint32_t sx = gx >> f->sh, v = gd[(gy >> f->sh) * bpr + sx / 2u];
                v = (sx & 1u) ? (v & 15u) : (v >> 4);
                if (v)
                    cv_pset(x - f->pad + (int32_t)gx, y + (int32_t)gy, ramp[v]);
            }
        x += f->adv[gi];
    }
    return x;
}

/* (the screen's cues) the tall face: FONT_S at 1 x 2, adv a letter (8: the font's own); knob names, long values */
static int32_t cv_text_tall_n(int32_t x, int32_t y, const char *s, uint16_t c, int32_t adv)
{
    const felucca_font_t *f = &FONT_S;
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), gx, gy, w = f->bw[gi];
        const uint8_t *gd = f->data + f->off[gi];
        for (gy = 0; gy < f->h * 2u; gy++)
            for (gx = 0; gx < w; gx++) {
                uint32_t i = (gy >> 1) * w + gx;
                if ((gd[i >> 3] >> (7u - (i & 7u))) & 1u)
                    cv_pset(x - f->pad + (int32_t)gx, y + (int32_t)gy, c);
            }
        x += adv;
    }
    return x;
}
static int32_t cv_text_tall(int32_t x, int32_t y, const char *s, uint16_t c) { return cv_text_tall_n(x, y, s, c, 8); }

static int32_t text_w(const felucca_font_t *f, const char *s)
{
    int32_t w = 0;
    for (; *s; s++)
        w += f->adv[glyph(f, (uint8_t)*s)];
    return w;
}

/* one-shot: text in a box, cleared to black, blitted */
static void draw_text_box(uint32_t x, uint32_t y, uint32_t w, const felucca_font_t *f, const char *s,
                          uint16_t c, int align)
{
    int32_t tw = text_w(f, s), tx = 0;
    cv_begin(w, f->h, C_BLACK);
    if (align == 1)
        tx = ((int32_t)w - tw) / 2;
    else if (align == 2)
        tx = (int32_t)w - tw;
    cv_text(tx, 0, f, s, c);
    cv_blit(x, y);
    lcd_sync();                     /* one-shots (boot, crash, UBOOT, update) finish here */
}
