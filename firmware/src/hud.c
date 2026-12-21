/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DEAF contributors */
/* DEAF "BUNKER HUD" chrome helpers (see hud.h). They draw into the canvas begun with cv_begin() (gfx.c), in
 * canvas coordinates, from the theme tokens (palette_set), and are cheap enough for the layout pass; none is
 * meant for a per-frame full-screen redraw (draw them once per layout change, as the screens do their frames).
 * Not yet called: the screens are wired to them in a later step (ui_draw.c draw_frame / draw_head / draw_column,
 * the beat grid, the mixer, the chop list, the chord view, the splash). */
#include "hud.h"
#include "deaf_logo.h"                     /* generated: tools/gen_deaf_logo.py */

static hud_tones_t hud;

/* the HUD tones of the palette in use (recomputed when palette_set bumps ux.gen) */
static const hud_tones_t *hud_tones(void)
{
    if (hud.gen != ux.gen || !hud.gen) {
        hud.plate = ux.surf;
        hud.edge_lt = ux_mix(ux.surf, ux.text, 38);
        hud.edge_dk = ux_mix(ux.bg, ux.text, 10);
        hud.rivet = ux_mix(ux.surf, ux.text, 55);
        hud.rivet_dk = ux_mix(ux.bg, ux.surf, 50);
        hud.well = ux.bg;
        hud.seg_off = ux_mix(ux.bg, ux.text, 16);
        hud.header = ux_mix(ux.surf, ux.accent, 14);
        hud.stripe = ux.theme;
        hud.gen = ux.gen ? ux.gen : 1u;
    }
    return &hud;
}

/* a 2 x 2 rivet, its top-left pixel lit and a shadow pixel below right */
static void hud_rivet(int32_t x, int32_t y)
{
    const hud_tones_t *t = hud_tones();
    cv_rect(x, y, 2, 2, t->rivet);
    cv_pset(x, y, t->edge_lt);
    cv_pset(x + 2, y + 2, t->rivet_dk);
}

/* a bevelled panel: fill, 1 px light / dark edges (swapped for HUD_INSET), optional VOID outline and rivets */
static void hud_panel(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t flags)
{
    const hud_tones_t *t = hud_tones();
    uint16_t tl = flags & HUD_INSET ? t->edge_dk : t->edge_lt, br = flags & HUD_INSET ? t->edge_lt : t->edge_dk;
    if (w < 4 || h < 4)
        return;
    if (flags & HUD_OUTLINE) {
        cv_frame(x, y, w, h, ux.bg);
        x++; y++; w -= 2; h -= 2;
    }
    GFX_HOOK_CELL(x, y + cv_oy, x + w, y + h + cv_oy);
    if (!(flags & HUD_NOFILL))
        cv_rect(x + 1, y + 1, w - 2, h - 2, flags & HUD_INSET ? t->well : t->plate);
    cv_rect(x, y, w - 1, 1, tl);                 /* top */
    cv_rect(x, y + 1, 1, h - 2, tl);             /* left */
    cv_rect(x + 1, y + h - 1, w - 1, 1, br);     /* bottom */
    cv_rect(x + w - 1, y, 1, h - 1, br);         /* right */
    cv_pset(x + w - 1, y, ux_mix(tl, br, 50));   /* the two mitred corners */
    cv_pset(x, y + h - 1, ux_mix(tl, br, 50));
    if ((flags & HUD_RIVETS) && w >= 12 && h >= 12) {
        hud_rivet(x + 3, y + 3);
        hud_rivet(x + w - 5, y + 3);
        hud_rivet(x + 3, y + h - 5);
        hud_rivet(x + w - 5, y + h - 5);
    }
}

/* a band of 45-degree stripes, `pitch` px of each colour (4: the warning band), shifted by phase (an animated
 * band: phase + 1 per frame, small regions only) */
static void hud_hazard(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t a, uint16_t b, int32_t pitch,
                       int32_t phase)
{
    int32_t i, j;
    uint16_t sa = swap16(a), sb = swap16(b);
    if (pitch < 1)
        pitch = 4;
    for (j = 0; j < h; j++) {
        int32_t py = y + j + cv_oy;
        uint16_t *row;
        if ((uint32_t)py >= cv_h)
            continue;
        row = cv_px + (uint32_t)py * cv_w;
        for (i = 0; i < w; i++) {
            int32_t px = x + i;
            if ((uint32_t)px < cv_w)
                row[px] = (((uint32_t)(px + py + phase) / (uint32_t)pitch) & 1u) ? sb : sa;
        }
    }
}

/* corner brackets around (x, y, w, h): arms `len` px long, 2 px thick, in c -- the selection mark of the HUD
 * (in place of a filled selection) */
static void hud_brackets(int32_t x, int32_t y, int32_t w, int32_t h, int32_t len, uint16_t c)
{
    if (len * 2 > w) len = w / 2;
    if (len * 2 > h) len = h / 2;
    if (len < 2)
        len = 2;
    cv_rect(x, y, len, 2, c);              cv_rect(x, y, 2, len, c);
    cv_rect(x + w - len, y, len, 2, c);    cv_rect(x + w - 2, y, 2, len, c);
    cv_rect(x, y + h - 2, len, 2, c);      cv_rect(x, y + h - len, 2, len, c);
    cv_rect(x + w - len, y + h - 2, len, 2, c); cv_rect(x + w - 2, y + h - len, 2, len, c);
}

/* a segmented gauge in (x, y, w, h): n segments with 1 px gaps, `lit` of them on (0..n). HUD_VERT: a fuel gauge
 * filling upward; HUD_PEAK: the last lit segment in REC; HUD_HOT: lit in ACCENT, else THEME. Returns the segment
 * pitch (px) */
static int32_t hud_gauge(int32_t x, int32_t y, int32_t w, int32_t h, int32_t n, int32_t lit, uint32_t flags)
{
    const hud_tones_t *t = hud_tones();
    int32_t len = flags & HUD_VERT ? h : w, i, pitch, seg;
    uint16_t on = flags & HUD_HOT ? ux.accent : ux.theme, shade;
    if (n < 1)
        return 0;
    if (lit > n) lit = n;
    pitch = (len + 1) / n;                       /* each segment pitch - 1 px, the gap 1 px */
    seg = pitch - 1;
    if (seg < 1)
        return pitch;
    shade = ux_mix(on, ux.bg, 30);               /* the segment's lower / right edge: the second tone */
    for (i = 0; i < n; i++) {
        uint16_t c = i < lit ? on : t->seg_off;
        if (i < lit && (flags & HUD_PEAK) && i == lit - 1)
            c = ux.rec;
        if (flags & HUD_VERT) {
            int32_t sy = y + h - (i + 1) * pitch + 1;
            cv_rect(x, sy, w, seg, c);
            if (i < lit && seg > 2)
                cv_rect(x, sy + seg - 1, w, 1, c == on ? shade : ux_mix(c, ux.bg, 30));
        } else {
            int32_t sx = x + i * pitch;
            cv_rect(sx, y, seg, h, c);
            if (i < lit && seg > 2)
                cv_rect(sx + seg - 1, y, 1, h, c == on ? shade : ux_mix(c, ux.bg, 30));
        }
    }
    return pitch;
}

/* segments lit for a level in whole dB: n segments span HUD_DB_MIN..0 dB, the bar height is proportional to the
 * number shown (floor: -6 dB of 10 segments over -60 lights 9; 0 dB lights all n). Level below the floor: 0 */
static int32_t hud_db_lit(int32_t db, int32_t n)
{
    if (db >= 0)
        return n;
    if (db <= HUD_DB_MIN)
        return 0;
    return (db - HUD_DB_MIN) * n / -HUD_DB_MIN;
}

/* a level meter in dB: hud_gauge with the bar from hud_db_lit; the top segment (>= 0 dB, a clip) in REC (HUD_PEAK) */
static int32_t hud_gauge_db(int32_t x, int32_t y, int32_t w, int32_t h, int32_t n, int32_t db, uint32_t flags)
{
    int32_t lit = hud_db_lit(db, n);
    return hud_gauge(x, y, w, h, n, lit, lit >= n ? flags | HUD_PEAK : flags);
}

/* the sequencer playhead on a step cell (x, y, w, h): a 2 px ACCENT bar 3 px above the cell with a 3-row arrow under
 * it, and, with HUD_PLAY_FILL, the cell's face filled in ACCENT (the playing step is lit). The edit cursor is a
 * different mark (hud_brackets, in TEXT), so cursor, playhead and active steps never look alike. */
static void hud_playhead(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t flags)
{
    int32_t cx = x + w / 2, i;
    if (flags & HUD_PLAY_FILL) {
        cv_rect(x + 1, y + 1, w - 2, h - 2, ux.accent);
        cv_rect(x + 3, y + h / 2 - 1, w - 6, 1, ux_mix(ux.accent, ux.bg, 30));
    }
    cv_rect(x, y - 4, w, 2, ux.accent);
    for (i = 0; i < 2; i++)
        cv_rect(cx - 2 + i, y - 2 + i, 5 - 2 * i, 1, ux.accent);
}

/* CRT scanlines: every second row of (x, y, w, h) moved `pct` % toward BG. Static areas only (drawn once) */
static void hud_scanlines(int32_t x, int32_t y, int32_t w, int32_t h, int32_t pct)
{
    int32_t i, j;
    for (j = (y + cv_oy) & 1 ? 1 : 0; j < h; j += 2) {
        int32_t py = y + j + cv_oy;
        uint16_t *row, last = 0, lastv = 0;
        if ((uint32_t)py >= cv_h)
            continue;
        row = cv_px + (uint32_t)py * cv_w;
        for (i = 0; i < w; i++) {
            int32_t px = x + i;
            uint16_t s;
            if ((uint32_t)px >= cv_w)
                continue;
            s = row[px];
            if (s != last || !i) {               /* (runs of one colour: one blend) */
                last = s;
                lastv = swap16(ux_mix(swap16(s), ux.bg, pct));
            }
            row[px] = lastv;
        }
    }
}

/* the DEAF logo at (x, y), each logo pixel a scale x scale block, in ink with a drop shade 1 block down-right */
static void hud_logo(int32_t x, int32_t y, int32_t scale, uint16_t ink, uint16_t shade)
{
    int32_t pass, i, j;
    const uint32_t stride = (DEAF_LOGO_W + 7u) / 8u;
    if (scale < 1)
        scale = 1;
    for (pass = 0; pass < 2; pass++) {           /* the shade first, the ink over it */
        int32_t o = pass ? 0 : scale;
        uint16_t c = pass ? ink : shade;
        for (j = 0; j < (int32_t)DEAF_LOGO_H; j++)
            for (i = 0; i < (int32_t)DEAF_LOGO_W; i++)
                if (DEAF_LOGO[(uint32_t)j * stride + ((uint32_t)i >> 3)] & (0x80u >> (i & 7)))
                    cv_rect(x + i * scale + o, y + j * scale + o, scale, scale, c);
    }
}

/* TODO(DEAF wiring, phase 3b): call hud_logo from ui_draw.c's splash (draw_splash / splash_band): VOID canvas,
 * hud_logo(HALF_UP(240 - DEAF_LOGO_W * 1), 64, 1, T_THEME, hud_tones()->edge_dk), the credits line
 * "BASED ON FELUCCA - PIGEON - CORALFLOWER" in AF_S / T_MID under it, then a hud_hazard loading bar. The
 * splash streams in bands through the canvas (124 rows max), so draw the logo in the band that holds it. */
