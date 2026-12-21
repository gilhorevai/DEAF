/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DEAF contributors */
/* Host renderer for the RANGE FX: runs the REAL firmware/src/hud_fx.c (with gfx.c, hud.c) against a fake LCD and a
 * fake clock, feeds it a 2-bar boom-bap at 90 BPM through the event ring, and dumps frames to a raw file
 * (tools/preview_deaf_fx.py turns them into GIFs). It also checks the dirty-rectangle drawing: after every frame
 * whose rectangles were all flushed, a full repaint must equal what the strips left on the "LCD".
 *   hud_fx_render <range|grid> <palette index> <out.raw> [every-n-th tick = 2]
 * Build (see docs/DEAF-FX.md): python -m ziglang cc -Wall -O1 -I<gen dir> -Ifirmware/src tests/hud_fx_render.c */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __attribute__(x)
static uint16_t lcd_screen[240 * 240];
static void lcd_sync(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t j;
    for (j = 0; j < h; j++)
        memcpy(&lcd_screen[(y + j) * 240 + x], p + j * w, w * 2);
}
#include "../firmware/src/gfx.c"
#include "../firmware/src/hud.c"
#include "../firmware/src/hud_fx.c"

typedef struct { uint32_t ms; uint8_t kind, vel, arg; } sched_t;
static sched_t sched[600];
static uint32_t nsched;

static void add(uint32_t ms, uint32_t kind, uint32_t vel, uint32_t arg)
{
    sched[nsched].ms = ms; sched[nsched].kind = (uint8_t)kind; sched[nsched].vel = (uint8_t)vel; sched[nsched].arg = (uint8_t)arg;
    nsched++;
}

int main(int argc, char **argv)
{
    /* two bars of boom-bap, 16 steps each, 90 BPM: a step is 166.67 ms */
    static const char *kick[2]  = { "x.....x...x.....", "x..x....x.x....." };
    static const char *snare[2] = { "....x.......x...", "....x.......x..." };
    static const char *hat[2]   = { "x.x.x.x.x.x.x.xx", "x.x.x.x.x.x.x.xx" };
    static const char *clap[2]  = { "................", "............x..." };
    static const char *perc[2]  = { ".......x........", "..............x." };
    uint32_t grid = argc > 1 && !strcmp(argv[1], "grid"), pal = argc > 2 ? (uint32_t)atoi(argv[2]) : 0, every = argc > 4 ? (uint32_t)atoi(argv[4]) : 2;
    FILE *f = argc > 3 ? fopen(argv[3], "wb") : 0;
    uint32_t t, s, k, bad = 0, checked = 0, frames = 0, tot_px = 0, next = 0, total_ms = 33u * 167u + 700u;
    static uint16_t ref[240 * 240];
    palette_set(pal);
    hud_fx_view(grid ? HFX_VIEW_GRID : HFX_VIEW_RANGE);
    for (s = 0; s < 240 * 240; s++) lcd_screen[s] = swap16(hud_tones()->plate);
    if (!grid) hud_range_draw();
    for (s = 0; s < 33; s++) {                                          /* 32 steps, then step 0 again: the bar-end reset */
        uint32_t ms = (s * 500u) / 3u, b = (s >> 4) & 1u, st = s & 15u;
        add(ms, HFX_STEP, 0, st);
        if (s == 32) break;
        if (st == 0 && b == 1) add(ms, HFX_CHORD, 90, 7);
        if (kick[b][st] == 'x') add(ms, HFX_KICK, st == 0 ? 118 : 96, st);
        if (snare[b][st] == 'x') add(ms, HFX_SNARE, 120, st);
        if (hat[b][st] == 'x') add(ms, HFX_HAT, st & 2 ? 44 : 78, st);
        if (clap[b][st] == 'x') add(ms, HFX_CLAP, 100, st);
        if (perc[b][st] == 'x') add(ms, HFX_PERC, 84, st);
    }
    for (t = 0; t < total_ms; t += HFX_TICK_MS) {
        while (next < nsched && sched[next].ms <= t) { hud_fx_push(sched[next].kind, sched[next].vel, sched[next].arg); next++; }
        tot_px += hud_fx_frame(t + 1000u);
        if (!grid && hfx_ndirty == 0 && (frames & 3u) == 0) {           /* the check: the strips == a full repaint */
            memcpy(ref, lcd_screen, sizeof ref);
            hud_range_draw();
            { uint32_t x0 = 999, y0 = 999, x1 = 0, y1 = 0; for (k = 0; k < 240 * 240; k++) if (ref[k] != lcd_screen[k]) { uint32_t X = k % 240, Y = k / 240; if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y; } if (x1 >= x0) printf("bbox %u,%u-%u,%u t=%u\n", x0, y0, x1, y1, t); }
            for (k = 0; k < 240 * 240; k++)
                if (ref[k] != lcd_screen[k]) { if (bad++ < 12) printf("bad px %u,%u t=%u ref %04x new %04x\n", k % 240, k / 240, t, ref[k], lcd_screen[k]); }
            checked++;
        }
        if (f && (frames++ % every) == 0) fwrite(lcd_screen, 2, 240 * 240, f);
        else if (!f) frames++;
    }
    if (f) fclose(f);
    printf("%s: %u ticks, %u events, px/frame avg %u max %u, deferred %u, dropped pool %u behind %u ring %u, "
           "repaint check %u frames, %u bad px\n", grid ? "grid" : "range", (unsigned)hfx_st.frames, (unsigned)hfx_st.events,
           (unsigned)(tot_px / (hfx_st.frames ? hfx_st.frames : 1)), (unsigned)hfx_st.px_max, (unsigned)hfx_st.deferred,
           (unsigned)hfx_st.dropped_pool, (unsigned)hfx_st.dropped_behind, (unsigned)hfx_st.dropped_ring, (unsigned)checked, (unsigned)bad);
    return bad != 0;
}
