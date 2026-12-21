/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DEAF contributors */
/* DEAF "BUNKER HUD" chrome (hud.c): original panel shapes drawn into the canvas (gfx.c cv_*) from the theme
 * tokens, so every palette (BUNKER, NIGHTSCOPE, DUSTBOWL and Felucca's own) gets them. Nothing here is a game's
 * asset or layout: bevels, rivets, hazard stripes, corner brackets, segment gauges, scanlines are genre shapes
 * (research/05-ui-retro-reskin.md 4.3). Included by felucca.c after gfx.c (a unity build: all static). */
#pragma once
#include <stdint.h>

/* hud_panel flags */
#define HUD_RAISED  0u          /* a plate: light top-left edge, dark bottom-right */
#define HUD_INSET   1u          /* a well (values, scopes): the edges swapped, VOID fill */
#define HUD_RIVETS  2u          /* a 2 x 2 rivet 3 px in from each corner */
#define HUD_OUTLINE 4u          /* a 1 px VOID line around it (a plate on a plate) */
#define HUD_NOFILL  8u          /* the edges only (the fill drawn by the caller) */

/* hud_gauge flags */
#define HUD_VERT    1u          /* segments stacked bottom -> top (a fuel gauge), else left -> right */
#define HUD_PEAK    2u          /* the last lit segment in REC (a peak / clip) */
#define HUD_HOT     4u          /* lit segments in ACCENT (the one active thing), else THEME */

/* hud_playhead flags */
#define HUD_PLAY_FILL 1u       /* the playing step is lit: its face in ACCENT */

/* hud_gauge_db: the meter floor, in whole dB (hud_db_lit: n segments span HUD_DB_MIN..0) */
#define HUD_DB_MIN (-60)

/* the extra tones of the BUNKER HUD, derived from the palette's tokens at hud_tones() (cached per ux.gen) */
typedef struct {
    uint16_t plate;             /* panel fill (SURF) */
    uint16_t edge_lt;           /* bevel highlight (SURF -> TEXT 38 %) */
    uint16_t edge_dk;           /* bevel shadow (BG -> TEXT 10 %) */
    uint16_t rivet;             /* rivet head (SURF -> TEXT 55 %) */
    uint16_t rivet_dk;          /* rivet's shadow pixel */
    uint16_t well;              /* inset well fill (BG) */
    uint16_t seg_off;           /* an unlit gauge segment (BG -> TEXT 16 %) */
    uint16_t header;            /* a header plate (SURF -> ACCENT 14 %: olive on BUNKER) */
    uint16_t stripe;            /* hazard stripe ink (THEME) */
    uint32_t gen;
} hud_tones_t;

/* the DEAF splash logo (tools/gen_deaf_logo.py -> build/gen/deaf_logo.h): 1 bit per pixel, MSB first, rows
 * DEAF_LOGO_W / 8 bytes each; hud_logo draws it with a drop shade */
