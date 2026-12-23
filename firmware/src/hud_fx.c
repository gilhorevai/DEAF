/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DEAF contributors */
/* DEAF "RANGE" FX: the effect pool, the per-frame update and the dirty-rectangle drawing (see hud_fx.h and
 * docs/DEAF-FX.md). Everything here runs in the UI loop; the audio side only pushes events (hud_fx.h).
 *
 * The simulation (pool, targets, crosshair, ring drain, dirty rectangles) is plain C and is unit-tested on the host
 * (tests/hud_fx_test.c, -DHFX_NO_GFX); the drawing needs gfx.c / hud.c. Original art only (tools/gen_deaf_fx.py).
 * Not yet called: the wiring step adds hud_fx_frame() to the UI loop and hud_range_draw() to the view switch. */
#include "hud_fx.h"
#include "deaf_fx.h"                       /* generated: tools/gen_deaf_fx.py */

/* ---------------------------------------------------------------- geometry (screen px) */
#define RX_MUZ_X   120                      /* the muzzle: where the flash and the tracers start */
#define RX_MUZ_Y   170
#define RX_EJ_X    138                      /* the ejection port */
#define RX_EJ_Y    184
#define RX_TGT_N   8                        /* pop-up targets, two steps each */
#define RX_TGT_CX(i) (22 + 28 * (i))
#define RX_TGT_Y   104                      /* top of a target's 16 x 26 box (its base is at y 130) */
#define RX_XH_Y    117                      /* the crosshair's centre */
#define RX_SCOPE_X 190                      /* the radar scope 48 x 48 */
#define RX_SCOPE_Y 176
#define RX_SCOPE_CX 214
#define RX_SCOPE_CY 200
#define GR_X 46                             /* the beat grid's header window 36 x 20 */
#define GR_Y 3
#define GR_W 36
#define GR_H 20

typedef struct { int16_t x, y, w, h; } hfx_rect_t;
typedef struct {
    uint8_t kind, age, life, vel, arg, on;
    int16_t x, y, a, b;                     /* position (1/16 px for the shell), velocity / the tracer's end */
    hfx_rect_t bb;                          /* the box last marked (screen px) */
} hfx_t;

typedef struct {                            /* counters for tests and tuning (never reset by the frame) */
    uint32_t events, dropped_behind, dropped_pool, dropped_ring, frames, behind_frames, px_last, px_max, deferred;
} hfx_stats_t;

#define HFX_DIRTY 16
static hfx_t hfx_pool[HFX_POOL];
static hfx_rect_t hfx_dirty[HFX_DIRTY];
static uint32_t hfx_ndirty;
static uint8_t hfx_view, hfx_set;           /* hfx_set: HFX_AUTO .. HFX_FULL (the FX setting) */
static uint8_t hfx_zw;                                  /* the zombies' shamble frame: flips every two steps, on the beat */
static uint8_t hfx_tst[RX_TGT_N], hfx_ttt[RX_TGT_N];   /* a target: 0 up, 1..3 falling, 4 down, 5..7 rising, 8 waits to rise */
static uint8_t hfx_xh, hfx_xh_fire, hfx_kick, hfx_step, hfx_lastring;
static uint32_t hfx_last_ms, hfx_started;
static hfx_stats_t hfx_st;

static uint32_t hfx_level(void)
{
    if (hfx_set == HFX_AUTO)
        return hfx_view == HFX_VIEW_RANGE ? HFX_FULL : HFX_LOW;
    return hfx_set;
}

/* ---------------------------------------------------------------- dirty rectangles */
static int32_t hfx_imin(int32_t a, int32_t b) { return a < b ? a : b; }
static int32_t hfx_imax(int32_t a, int32_t b) { return a > b ? a : b; }

static void hfx_screen(hfx_rect_t *r)       /* clip to the view's drawing area */
{
    int32_t x0 = hfx_view == HFX_VIEW_GRID ? GR_X : 0, y0 = hfx_view == HFX_VIEW_GRID ? GR_Y : 0;
    int32_t x1 = hfx_view == HFX_VIEW_GRID ? GR_X + GR_W : 240, y1 = hfx_view == HFX_VIEW_GRID ? GR_Y + GR_H : 240;
    int32_t ax = hfx_imax(r->x, x0), ay = hfx_imax(r->y, y0);
    int32_t bx = hfx_imin(r->x + r->w, x1), by = hfx_imin(r->y + r->h, y1);
    r->x = (int16_t)ax; r->y = (int16_t)ay;
    r->w = (int16_t)(bx > ax ? bx - ax : 0); r->h = (int16_t)(by > ay ? by - ay : 0);
}

static hfx_rect_t hfx_union(hfx_rect_t a, hfx_rect_t b)
{
    hfx_rect_t u;
    int32_t x1 = hfx_imax(a.x + a.w, b.x + b.w), y1 = hfx_imax(a.y + a.h, b.y + b.h);
    u.x = (int16_t)hfx_imin(a.x, b.x); u.y = (int16_t)hfx_imin(a.y, b.y);
    u.w = (int16_t)(x1 - u.x); u.h = (int16_t)(y1 - u.y);
    return u;
}

static int32_t hfx_touch(hfx_rect_t a, hfx_rect_t b)
{
    return a.x <= b.x + b.w && b.x <= a.x + a.w && a.y <= b.y + b.h && b.y <= a.y + a.h;
}

/* mark a screen box for redraw: merged with an overlapping one while the union stays <= 48 x 48 */
static void hfx_mark(int32_t x, int32_t y, int32_t w, int32_t h)
{
    hfx_rect_t r = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h };
    uint32_t i, best = 0;
    int32_t grow, bestg = 0x7fffffff;
    hfx_screen(&r);
    if (r.w <= 0 || r.h <= 0)
        return;
    for (i = 0; i < hfx_ndirty; i++) {
        hfx_rect_t u;
        if (!hfx_touch(hfx_dirty[i], r))
            continue;
        u = hfx_union(hfx_dirty[i], r);
        if (u.w <= HFX_MAX_RECT && u.h <= HFX_MAX_RECT) {
            hfx_dirty[i] = u;
            return;
        }
    }
    if (hfx_ndirty < HFX_DIRTY) {
        hfx_dirty[hfx_ndirty++] = r;
        return;
    }
    for (i = 0; i < hfx_ndirty; i++) {          /* full: grow the cheapest one (it is painted in tiles) */
        hfx_rect_t u = hfx_union(hfx_dirty[i], r);
        grow = u.w * u.h - hfx_dirty[i].w * hfx_dirty[i].h;
        if (grow < bestg) { bestg = grow; best = i; }
    }
    hfx_dirty[best] = hfx_union(hfx_dirty[best], r);
}

static void hfx_mark_r(hfx_rect_t r) { hfx_mark(r.x, r.y, r.w, r.h); }

/* ---------------------------------------------------------------- targets, crosshair */
#define TGT_BOX_W 16
#define TGT_BOX_H 26

static void hfx_mark_tgt(uint32_t i) { hfx_mark(RX_TGT_CX(i) - 8, RX_TGT_Y, TGT_BOX_W, TGT_BOX_H); }
static void hfx_mark_xh(uint32_t i) { hfx_mark(RX_TGT_CX(i) - 8, RX_XH_Y - 8, 16, 16); }
static void hfx_mark_step(void) { hfx_mark(8, 194, 84, 14); }
static void hfx_mark_kick(void)             /* the four corner brackets and the barrel */
{
    hfx_mark(4, 50, 20, 20); hfx_mark(216, 50, 20, 20); hfx_mark(4, 152, 20, 20); hfx_mark(216, 152, 20, 20);
    hfx_mark(104, 172, 32, 28);
}

static void hfx_targets_reset(void)         /* a new bar: the fallen pop back up, one after another */
{
    uint32_t i;
    for (i = 0; i < RX_TGT_N; i++)
        if (hfx_tst[i]) {
            hfx_tst[i] = 8;
            hfx_ttt[i] = (uint8_t)i;
        }
}

static void hfx_hit(uint32_t step, uint32_t lv)
{
    uint32_t i = (step & 15u) >> 1;
    (void)lv;
    if (hfx_view != HFX_VIEW_RANGE)
        return;
    if (hfx_xh != i) {
        hfx_mark_xh(hfx_xh);
        hfx_xh = (uint8_t)i;
    }
    hfx_xh_fire = 4;
    hfx_mark_xh(i);
    if (hfx_tst[i] == 0) {
        hfx_tst[i] = 1;
        hfx_ttt[i] = 3;                                     /* the hit frame holds for 4 ticks, so the fall can be seen */
        hfx_mark_tgt(i);
    }
}

/* ---------------------------------------------------------------- the pool */
static const uint8_t hfx_prio[HFX_KIND_N] = { 0, 5, 4, 2, 3, 3, 1, 0 };

static void hfx_bbox(const hfx_t *e, hfx_rect_t *r)
{
    int32_t x = e->x >> 4, y = e->y >> 4;
    switch (e->kind) {
    case HFX_KICK: {
        uint32_t f = e->arg + (uint32_t)(e->age >> 1);
        int32_t s = f == 0 ? 24 : f == 1 ? 16 : 10;
        r->x = (int16_t)(RX_MUZ_X - s / 2); r->y = (int16_t)(RX_MUZ_Y - 4 - s / 2); r->w = (int16_t)s; r->h = (int16_t)s;
        if (hfx_view == HFX_VIEW_GRID) { r->x = (int16_t)(GR_X + GR_W / 2 - s / 2); r->y = (int16_t)(GR_Y + GR_H / 2 - s / 2); }
        break; }
    case HFX_SNARE:
        if (hfx_view == HFX_VIEW_GRID) { r->x = (int16_t)(x - 4); r->y = (int16_t)(y - 4); r->w = 9; r->h = 9; }
        else { r->x = (int16_t)(x - 8); r->y = (int16_t)(y - 8); r->w = 17; r->h = 17; }
        break;
    case HFX_HAT: {                         /* the line from the tail to the head, +-1 px */
        int32_t x0 = e->x, y0 = e->y, dx = e->a - x0, dy = e->b - y0, L = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        int32_t hd = (int32_t)(e->age + 1u) * L / 3, hx, hy, tx, ty, tl;
        if (L < 1) L = 1;
        if (hd > L) hd = L;
        tl = hd - (12 + (e->vel >> 3)); if (tl < 0) tl = 0;
        if (e->age >= 3u) tl = L - (12 + (e->vel >> 3)) + (int32_t)(e->age - 2u) * 8;
        if (tl > L) tl = L;
        hx = x0 + dx * hd / L; hy = y0 + dy * hd / L; tx = x0 + dx * tl / L; ty = y0 + dy * tl / L;
        r->x = (int16_t)(hfx_imin(hx, tx) - 1); r->y = (int16_t)(hfx_imin(hy, ty) - 1);
        r->w = (int16_t)(hfx_imax(hx, tx) - hfx_imin(hx, tx) + 4); r->h = (int16_t)(hfx_imax(hy, ty) - hfx_imin(hy, ty) + 4);
        break; }
    case HFX_CLAP: case HFX_PERC:
        r->x = (int16_t)(e->x - 20); r->y = (int16_t)(e->y - 20); r->w = 40; r->h = 40;
        break;
    default:                                /* HFX_CHORD: the scope */
        r->x = RX_SCOPE_X; r->y = RX_SCOPE_Y; r->w = 48; r->h = 48;
        break;
    }
}

static void hfx_kill(hfx_t *e)
{
    hfx_mark_r(e->bb);
    e->on = 0;
}

static hfx_t *hfx_alloc(uint32_t kind, uint32_t cap)
{
    uint32_t i, alive = 0, fr = HFX_POOL, v = HFX_POOL;
    for (i = 0; i < HFX_POOL; i++) {
        if (hfx_pool[i].on)
            alive++;
        else if (fr == HFX_POOL)
            fr = i;
    }
    if (alive < cap && fr != HFX_POOL)
        return &hfx_pool[fr];
    for (i = 0; i < HFX_POOL; i++)          /* full: steal from the lowest priority, the oldest of them, if lower than ours */
        if (hfx_pool[i].on && hfx_prio[hfx_pool[i].kind] < hfx_prio[kind] &&
            (v == HFX_POOL || hfx_prio[hfx_pool[i].kind] < hfx_prio[hfx_pool[v].kind] ||
             (hfx_prio[hfx_pool[i].kind] == hfx_prio[hfx_pool[v].kind] && hfx_pool[i].age > hfx_pool[v].age)))
            v = i;
    hfx_st.dropped_pool++;                  /* either the new event or the victim is lost */
    if (v == HFX_POOL)
        return 0;
    hfx_kill(&hfx_pool[v]);
    return &hfx_pool[v];
}

static void hfx_spawn(uint32_t kind, uint32_t vel, uint32_t arg, uint32_t lv)
{
    hfx_t *e = hfx_alloc(kind, lv == HFX_FULL ? HFX_POOL : 2u);
    uint32_t grid = hfx_view == HFX_VIEW_GRID;
    if (!e)
        return;
    e->kind = (uint8_t)kind; e->vel = (uint8_t)vel; e->arg = (uint8_t)arg; e->age = 0; e->on = 1;
    switch (kind) {
    case HFX_KICK:                          /* arg: the first flash frame (0 big .. 2 small) from the velocity */
        e->life = 6;
        e->arg = (uint8_t)(vel >= 96u ? 0u : vel >= 48u ? 1u : 2u);
        if (grid && e->arg == 0) e->arg = 1;
        break;
    case HFX_SNARE:
        e->life = grid ? 16 : 30;
        e->x = (int16_t)((grid ? GR_X + 26 : RX_EJ_X) * 16); e->y = (int16_t)((grid ? GR_Y + 11 : RX_EJ_Y) * 16);
        e->a = (int16_t)(grid ? 8 + (vel >> 5) : 12 + (vel >> 4));
        e->b = (int16_t)(grid ? -20 : -(44 + (vel >> 4)));
        break;
    case HFX_HAT:
        e->life = 5;
        e->x = RX_MUZ_X; e->y = RX_MUZ_Y - 6;
        e->a = (int16_t)RX_TGT_CX((arg & 15u) >> 1); e->b = RX_XH_Y;
        break;
    case HFX_CLAP: case HFX_PERC:
        e->life = 6;
        e->x = (int16_t)RX_TGT_CX((arg & 15u) >> 1); e->y = RX_XH_Y;
        break;
    default:                                /* HFX_CHORD: arg = the root, the blip's clock position */
        e->life = 36;
        break;
    }
    hfx_bbox(e, &e->bb);
    hfx_mark_r(e->bb);
}

static void hfx_event(const hfx_evt_t *ev, uint32_t lv)
{
    uint32_t full = lv == HFX_FULL, range = hfx_view == HFX_VIEW_RANGE;
    hfx_st.events++;
    switch (ev->kind) {
    case HFX_STEP:
        if (!range) break;
        if (hfx_xh != (ev->arg & 15u) >> 1) { hfx_mark_xh(hfx_xh); hfx_xh = (uint8_t)((ev->arg & 15u) >> 1); hfx_mark_xh(hfx_xh); }
        hfx_step = (uint8_t)(ev->arg & 15u);
        hfx_mark_step();
        if (((hfx_step >> 1) & 1u) != hfx_zw) {         /* the zombies lurch to their other frame */
            uint32_t z;
            hfx_zw = (uint8_t)((hfx_step >> 1) & 1u);
            for (z = 0; z < RX_TGT_N; z++)                  /* (a fallen one changes its kind too: all are drawn again) */
                hfx_mark_tgt(z);
        }
        if (hfx_step == 0) hfx_targets_reset();
        break;
    case HFX_KICK:
        hfx_hit(ev->arg, lv);
        hfx_spawn(HFX_KICK, ev->vel, ev->arg, lv);
        if (full && range) { hfx_kick = 3; hfx_mark_kick(); }
        break;
    case HFX_SNARE:
        hfx_hit(ev->arg, lv);
        hfx_spawn(HFX_SNARE, ev->vel, ev->arg, lv);
        break;
    case HFX_HAT:
        hfx_hit(ev->arg, lv);
        if (full && range) hfx_spawn(HFX_HAT, ev->vel, ev->arg, lv);
        break;
    case HFX_CLAP: case HFX_PERC:
        hfx_hit(ev->arg, lv);
        if (full && range) hfx_spawn(ev->kind, ev->vel, ev->arg, lv);
        break;
    case HFX_CHORD:
        if (full && range) hfx_spawn(HFX_CHORD, ev->vel, ev->arg, lv);
        break;
    default:
        break;
    }
}

/* the reader: take what the audio side pushed. Behind (a backlog above HFX_BEHIND): the older events that are not
 * HFX_STEP are dropped, only the newest HFX_KEEP are played */
static void hfx_drain(uint32_t lv)
{
    hfx_evt_t ev;
    uint32_t n = hfx_ring_count(&hfx_ring), i = 0, skip = n > HFX_BEHIND ? n - HFX_KEEP : 0;
    uint8_t d = hfx_ring.dropped;
    hfx_st.dropped_ring += (uint8_t)(d - hfx_lastring);
    hfx_lastring = d;
    while (hfx_ring_pop(&hfx_ring, &ev)) {
        if (lv == HFX_OFF)
            continue;
        if (i++ < skip && ev.kind != HFX_STEP) {
            hfx_st.dropped_behind++;
            continue;
        }
        hfx_event(&ev, lv);
    }
}

static void hfx_tick(uint32_t lv)           /* one 15 ms step of everything that moves */
{
    uint32_t i;
    (void)lv;
    for (i = 0; i < HFX_POOL; i++) {
        hfx_t *e = &hfx_pool[i];
        if (!e->on)
            continue;
        e->age++;
        if (e->age >= e->life) {
            hfx_kill(e);
            continue;
        }
        if (e->kind == HFX_SNARE) {
            e->x = (int16_t)(e->x + e->a);
            e->y = (int16_t)(e->y + e->b);
            e->b = (int16_t)(e->b + (hfx_view == HFX_VIEW_GRID ? 3 : 4));
        }
        hfx_mark_r(e->bb);
        hfx_bbox(e, &e->bb);
        hfx_mark_r(e->bb);
    }
    if (hfx_view != HFX_VIEW_RANGE)
        return;
    for (i = 0; i < RX_TGT_N; i++) {
        uint8_t s = hfx_tst[i];
        if (s == 0 || s == 4)
            continue;
        if ((s == 8 || s < 4) && hfx_ttt[i]) { hfx_ttt[i]--; continue; }
        hfx_tst[i] = s == 7 ? 0 : s == 8 ? 5 : (uint8_t)(s + 1);
        if (hfx_tst[i] < 4u) hfx_ttt[i] = 3;                /* hit, reel and fall: 4 ticks (60 ms) each */
        hfx_mark_tgt(i);
    }
    if (hfx_xh_fire && --hfx_xh_fire == 0)
        hfx_mark_xh(hfx_xh);
    if (hfx_kick) {
        hfx_kick--;
        hfx_mark_kick();
    }
}

/* ---------------------------------------------------------------- drawing */
#ifndef HFX_NO_GFX
typedef struct { uint32_t gen; uint16_t flash[3], casing[3], spark[3], perc[3], paper[3], steel[3], gore[3], xh[3], xhf[3]; } hfx_tones_t;
static hfx_tones_t hft;
static int32_t fx_tx, fx_ty, fx_tw, fx_th;          /* the screen rect being painted (canvas 0,0 = its top-left) */

static const hfx_tones_t *hfx_tones(void)
{
    if (hft.gen != ux.gen || !hft.gen) {
        hft.flash[0] = ux.text;  hft.flash[1] = ux.theme;  hft.flash[2] = ux_mix(ux.theme, ux.rec, 55);
        hft.casing[0] = ux.text; hft.casing[1] = ux.theme; hft.casing[2] = ux_mix(ux.theme, ux.bg, 55);
        hft.spark[0] = ux.text;  hft.spark[1] = ux.theme;  hft.spark[2] = ux.rec;
        hft.perc[0] = ux.text;   hft.perc[1] = ux.accent;  hft.perc[2] = ux_mix(ux.accent, ux.bg, 50);
        hft.paper[0] = ux_mix(ux.bg, ux.text, 90); hft.paper[1] = ux_mix(ux.bg, ux.text, 46); hft.paper[2] = ux_mix(ux.bg, ux.text, 9);
        hft.steel[0] = ux.mid;   hft.steel[1] = ux_mix(ux.bg, ux.mid, 50);  hft.steel[2] = ux_mix(ux.bg, ux.mid, 10);
        hft.gore[0] = ux_mix(ux.rec, ux.text, 30); hft.gore[1] = ux.rec; hft.gore[2] = ux_mix(ux.rec, ux.bg, 55);
        hft.xh[0] = ux.accent;   hft.xh[1] = ux.text;      hft.xh[2] = ux_mix(ux.accent, ux.bg, 50);
        hft.xhf[0] = ux.rec;     hft.xhf[1] = ux.text;     hft.xhf[2] = ux_mix(ux.rec, ux.bg, 50);
        hft.gen = ux.gen ? ux.gen : 1u;
    }
    return &hft;
}

static int32_t fx_hit(int32_t x, int32_t y, int32_t w, int32_t h)
{
    return x < fx_tx + fx_tw && x + w > fx_tx && y < fx_ty + fx_th && y + h > fx_ty;
}
static void fx_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { cv_rect(x - fx_tx, y - fx_ty, w, h, c); }
static void fx_pset(int32_t x, int32_t y, uint16_t c) { cv_pset(x - fx_tx, y - fx_ty, c); }
static void fx_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    cv_line(x0 - fx_tx, y0 - fx_ty, x1 - fx_tx, y1 - fx_ty, c);
}
static void fx_panel(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t fl)
{
    if (fx_hit(x, y, w, h)) hud_panel(x - fx_tx, y - fx_ty, w, h, fl);
}
static void fx_text(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    cv_text_on(x - fx_tx, y - fx_ty, f, s, fg, bg);
}

/* a 2 bpp sprite at (x, y), each pixel sc x sc; tn: its three tones; fade: 0..100 % toward the background */
static void fx_sprite(const hfx_spr_t *s, int32_t x, int32_t y, const uint16_t *tn, int32_t fade, int32_t sc)
{
    uint16_t t[3];
    int32_t i, px, py;
    for (i = 0; i < 3; i++)
        t[i] = fade > 0 ? ux_mix(tn[i], ux.bg, fade) : tn[i];
    for (py = 0; py < s->h; py++)
        for (px = 0; px < s->w; px++) {
            uint32_t k = (uint32_t)(py * s->w + px), v = (uint32_t)(s->d[k >> 2] >> (6u - 2u * (k & 3u))) & 3u;
            if (v)
                fx_rect(x + px * sc, y + py * sc, sc, sc, t[v - 1u]);
        }
}

static void fx_circle(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        fx_pset(cx + x, cy + y, c); fx_pset(cx - x, cy + y, c); fx_pset(cx + x, cy - y, c); fx_pset(cx - x, cy - y, c);
        fx_pset(cx + y, cy + x, c); fx_pset(cx - y, cy + x, c); fx_pset(cx + y, cy - x, c); fx_pset(cx - y, cy - x, c);
        y++;
        if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
    }
}

static const int8_t hfx_blip[12][2] = { {0,-14},{7,-12},{12,-7},{14,0},{12,7},{7,12},{0,14},{-7,12},{-12,7},{-14,0},{-12,-7},{-7,-12} };
static const int8_t hfx_dir[8][2] = { {3,-2},{-3,-2},{2,-3},{-2,-3},{4,0},{-4,0},{1,-4},{-1,-4} };

static void hfx_draw_fx(const hfx_t *e)
{
    const hfx_tones_t *t = hfx_tones();
    uint32_t grid = hfx_view == HFX_VIEW_GRID;
    int32_t x = e->x >> 4, y = e->y >> 4, i;
    switch (e->kind) {
    case HFX_KICK: {
        uint32_t f = e->arg + (uint32_t)(e->age >> 1);
        const hfx_spr_t *s = &HFX_FLASH[f > 2u ? 2u : f];
        int32_t cx = grid ? GR_X + GR_W / 2 : RX_MUZ_X, cy = grid ? GR_Y + GR_H / 2 : RX_MUZ_Y - 4;
        fx_sprite(s, cx - s->w / 2, cy - s->h / 2, t->flash, e->age >= 4 ? 45 : 0, 1);
        break; }
    case HFX_SNARE: {
        int32_t left = e->life - e->age;
        int32_t sc = grid ? 1 : 2;           /* the shell is drawn 2x on the RANGE view: it must read at arm's length */
        fx_sprite(&HFX_CASING[(e->age >> 1) & 7u], x - 3 * sc - (sc >> 1), y - 3 * sc - (sc >> 1), t->casing, left < 7 ? (7 - left) * 14 : 0, sc);
        break; }
    case HFX_HAT: {
        int32_t dx = e->a - e->x, dy = e->b - e->y, L = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy), hd, tl, len = 12 + (e->vel >> 3);
        int32_t hx, hy, tx, ty, mx, my;
        if (L < 1) L = 1;
        hd = (int32_t)(e->age + 1u) * L / 3; if (hd > L) hd = L;
        tl = hd - len; if (tl < 0) tl = 0;
        if (e->age >= 3u) tl = L - len + (int32_t)(e->age - 2u) * 8;
        if (tl > L) tl = L;
        hx = e->x + dx * hd / L; hy = e->y + dy * hd / L; tx = e->x + dx * tl / L; ty = e->y + dy * tl / L;
        mx = (hx + tx) / 2; my = (hy + ty) / 2;
        fx_line(tx, ty, mx, my, ux_mix(ux.theme, ux.bg, 55)); fx_line(tx + 1, ty, mx + 1, my, ux_mix(ux.theme, ux.bg, 55));
        fx_line(mx, my, hx, hy, ux.theme); fx_line(mx + 1, my, hx + 1, hy, ux.theme);
        fx_rect(hx, hy, 2, 2, ux.text);
        break; }
    case HFX_CLAP: case HFX_PERC: {
        const uint16_t *tn = e->kind == HFX_PERC ? t->perc : t->spark;
        x = e->x; y = e->y;                 /* (pixels, not the shell's 1/16 px) */
        uint32_t n = 1u + (e->vel >> 6) + (e->vel >> 5 ? 1u : 0u);
        if (e->age < 6u) fx_sprite(&HFX_SPARK[e->age >> 1], x - 5, y - 5, tn, 0, 1);
        for (i = 0; i < (int32_t)n; i++) {
            const int8_t *d = hfx_dir[(e->arg + (uint32_t)i * 3u) & 7u];
            int32_t px = x + d[0] * (int32_t)(e->age + 1u) * 3 / 4, py = y + d[1] * (int32_t)(e->age + 1u) * 3 / 8 + (e->kind == HFX_PERC ? e->age * e->age / 3 : 0);
            fx_pset(px, py, ux.text);
            fx_pset(px - d[0] / 2, py - d[1] / 4, tn[1]);
        }
        break; }
    default: {                              /* the radar ping */
        int32_t age = e->age, r = 2 + (age > 28 ? 28 : age) * 18 / 28;
        const int8_t *b = hfx_blip[e->arg % 12u];
        if (age < 30) {
            fx_circle(RX_SCOPE_CX, RX_SCOPE_CY, r, ux_mix(ux.accent, ux.bg, age * 100 / 36));
            if (age > 6) fx_circle(RX_SCOPE_CX, RX_SCOPE_CY, r - 4, ux_mix(ux.accent, ux.bg, 60 + age));
        }
        if (r >= 14 && ((age >> 1) & 1u || age > 30)) {
            fx_rect(RX_SCOPE_CX + b[0] - 1, RX_SCOPE_CY + b[1] - 1, 3, 3, age > 30 ? ux.accent : ux.text);
        }
        break; }
    }
}

/* ---- the RANGE view: every static part, painted for any rectangle (fx_tx.. = the rectangle) */
static void hfx_range_paint(void)
{
    const hud_tones_t *h = hud_tones();
    const hfx_tones_t *t = hfx_tones();
    int32_t i, k = hfx_kick ? hfx_kick : 0, ry = hfx_kick ? 2 : 0;
    char lv[8];
    const char *ls = hfx_level() == HFX_OFF ? "OFF" : hfx_level() == HFX_LOW ? "LOW" : "FULL";
    for (i = 0; ls[i]; i++) lv[i] = ls[i];
    lv[i] = 0;
    fx_panel(0, 0, 240, 26, HUD_RIVETS);                                    /* the header strip */
    if (fx_hit(0, 0, 80, 26)) fx_text(10, 2, &AF_S, "RANGE", ux.mid, h->plate);
    fx_panel(84, 3, 72, 20, HUD_INSET);
    if (fx_hit(84, 3, 72, 20)) { fx_text(90, 3, &AF_M, "090", ux.theme, h->well); fx_text(116, 4, &AF_S, "BPM", ux.mid, h->well); }
    if (fx_hit(4, 30, 232, 16)) {                                           /* the title plate */
        fx_panel(4, 30, 232, 16, HUD_NOFILL);
        fx_rect(5, 31, 230, 14, h->header);
        hud_hazard(6 - fx_tx, 32 - fx_ty, 10, 12, ux.theme, h->header, 4, 0);
        fx_text(20, 29, &AF_S, "RANGE \xb7 ZOMBIE LANE", ux.text, h->header);
    }
    fx_panel(4, 50, 232, 122, HUD_INSET);                                   /* the lane: the wall, the lanes, the ground */
    if (fx_hit(5, 51, 230, 120)) {
        for (i = 0; i < 20; i++) {                              /* a skyline of bunkers behind the targets */
            static const uint8_t sk[20] = { 9, 14, 11, 17, 8, 12, 20, 10, 15, 9, 13, 18, 11, 8, 16, 12, 19, 10, 14, 9 };
            fx_rect(5 + i * 11 + (i & 1), 100 - sk[i], 10, sk[i], ux_mix(ux.bg, ux.text, 7));
        }
        for (i = 70; i < 130; i += 20) fx_rect(5, i, 230, 1, h->seg_off);
        fx_rect(5, 130, 230, 2, h->edge_dk);
        for (i = 0; i < RX_TGT_N; i++)
            fx_line(RX_TGT_CX(i), 132, RX_MUZ_X + (RX_TGT_CX(i) - RX_MUZ_X) / 6, 170, h->seg_off);
    }
    for (i = 0; i < RX_TGT_N; i++) {                                        /* the pop-up targets */
        static const uint8_t fr[9] = { 0, 1, 2, 3, 4, 3, 2, 1, 4 };   /* up, hit, reel, fall, lying, then back up */
        uint32_t st = hfx_tst[i], f = fr[st], gf = (st >= 1 && st <= 4) || st == 8 ? f : 0u;   /* gore only on the way down */
        int32_t tx = RX_TGT_CX(i) - 8;
        if (fx_hit(tx, RX_TGT_Y, TGT_BOX_W, TGT_BOX_H)) {
            if (gf == 4u) fx_sprite(&HFX_GORE[4], tx, RX_TGT_Y, t->gore, 0, 1);              /* the pool is under the body */
            fx_sprite(&((i ^ hfx_zw) & 1 ? HFX_STEEL : HFX_PAPER)[f], tx, RX_TGT_Y, i & 1 ? t->steel : t->paper, 0, 1);
            if (gf && gf < 4u) fx_sprite(&HFX_GORE[gf], tx, RX_TGT_Y, t->gore, 0, 1);       /* the spray and the chunks over it */
        }
    }
    if (fx_hit(RX_TGT_CX(hfx_xh) - 8, RX_XH_Y - 8, 16, 16))                 /* the crosshair */
        fx_sprite(&HFX_XHAIR[hfx_xh_fire ? 1 : 0], RX_TGT_CX(hfx_xh) - 8, RX_XH_Y - 8, hfx_xh_fire ? t->xhf : t->xh, 0, 1);
    if (fx_hit(4, 176, 92, 48)) {                                           /* the step gauge */
        fx_panel(4, 176, 92, 48, HUD_RIVETS);
        fx_text(12, 180, &AF_S, "STEP", ux.mid, h->plate);
        fx_text(86 - 20, 180, &AF_S, hfx_step < 9 ? "1-16" : "1-16", ux.dim, h->plate);
        hud_gauge(10 - fx_tx, 196 - fx_ty, 80, 10, 16, hfx_step + 1, HUD_HOT);
    }
    fx_panel(104, 174 + ry, 32, 22, HUD_RAISED | HUD_RIVETS);               /* the barrel block, kicked down on a hit */
    fx_rect(114, 174 + ry, 12, 5, h->well);
    fx_rect(134, 182 + ry, 3, 6, h->well);
    fx_panel(RX_SCOPE_X, RX_SCOPE_Y, 48, 48, HUD_INSET);                    /* the radar scope */
    if (fx_hit(RX_SCOPE_X, RX_SCOPE_Y, 48, 48)) {
        fx_circle(RX_SCOPE_CX, RX_SCOPE_CY, 9, h->seg_off); fx_circle(RX_SCOPE_CX, RX_SCOPE_CY, 19, h->seg_off);
        fx_rect(RX_SCOPE_CX, RX_SCOPE_Y + 2, 1, 44, h->seg_off); fx_rect(RX_SCOPE_X + 2, RX_SCOPE_CY, 44, 1, h->seg_off);
    }
    if (fx_hit(0, 224, 240, 16)) {                                          /* the footer */
        fx_rect(0, 224, 240, 16, h->edge_dk);
        fx_rect(6, 226, 18, 12, ux.key);
        fx_text(9, 226, &AF_S, "FX", ux.ink, ux.key);
        fx_text(28, 225, &AF_S, lv, ux.mid, h->edge_dk);
    }
    for (i = 0; i < 4; i++) {                                               /* the lane's corner brackets: kicked in on a hit */
        int32_t bx = i & 1 ? 236 - k : 4 + k, by = i & 2 ? 172 - k : 50 + k;
        if (fx_hit(bx - 14, by - 14, 28, 28)) {
            int32_t ax = i & 1 ? bx - 12 : bx, ay = i & 2 ? by - 2 : by;
            fx_rect(ax, ay, 12, 2, ux.text);
            fx_rect(i & 1 ? bx - 2 : bx, i & 2 ? by - 12 : by, 2, 12, ux.text);
        }
    }
}

/* the grid's header window: the header's own background (the window is empty there: ui_draw.c only runs it with no
 * message, layer, recording mark or count-in), so only the live effects show over it */
static void hfx_grid_paint(void)
{
}

/* paint one screen rectangle (<= 48 x 48) from the scene, then the live effects over it, and push it */
static uint32_t hfx_paint_tile(int32_t x, int32_t y, int32_t w, int32_t h)
{
    int32_t i, saved = cv_oy;
    cv_oy = 0;
    cv_begin((uint32_t)w, (uint32_t)h, ux.bg);
    fx_tx = x; fx_ty = y; fx_tw = w; fx_th = h;
    if (hfx_view == HFX_VIEW_RANGE) hfx_range_paint(); else hfx_grid_paint();
    for (i = 0; i < (int32_t)HFX_POOL; i++)
        if (hfx_pool[i].on && fx_hit(hfx_pool[i].bb.x, hfx_pool[i].bb.y, hfx_pool[i].bb.w, hfx_pool[i].bb.h))
            hfx_draw_fx(&hfx_pool[i]);
    cv_blit((uint32_t)x, (uint32_t)y);
    cv_oy = saved;
    return (uint32_t)(w * h);
}

/* paint the whole RANGE view once (two 240 x 124 strips); the frame updates take over from there */
static void hud_range_draw(void)
{
    int32_t y;
    uint32_t saved = hfx_view;
    hfx_view = HFX_VIEW_RANGE;
    for (y = 0; y < 240; y += 120)
        hfx_paint_tile(0, y, 240, 120);
    hfx_view = (uint8_t)saved;
    hfx_ndirty = 0;
}

static uint32_t hfx_flush(void)
{
    uint32_t used = 0, n = 0, i;
    while (n < hfx_ndirty && used < HFX_PX_BUDGET) {
        hfx_rect_t r = hfx_dirty[n++];
        int32_t x, y;
        for (y = r.y; y < r.y + r.h; y += HFX_MAX_RECT)
            for (x = r.x; x < r.x + r.w; x += HFX_MAX_RECT)
                used += hfx_paint_tile(x, y, hfx_imin(HFX_MAX_RECT, r.x + r.w - x), hfx_imin(HFX_MAX_RECT, r.y + r.h - y));
    }
    if (n < hfx_ndirty)
        hfx_st.deferred++;
    for (i = n; i < hfx_ndirty; i++)
        hfx_dirty[i - n] = hfx_dirty[i];
    hfx_ndirty -= n;
    return used;
}
#else
static uint32_t hfx_flush(void)             /* host test: count the pixels a paint would push, drop the rectangles */
{
    uint32_t used = 0, n = 0;
    while (n < hfx_ndirty && used < HFX_PX_BUDGET) {
        hfx_rect_t r = hfx_dirty[n++];
        used += (uint32_t)(r.w * r.h);
    }
    if (n < hfx_ndirty) hfx_st.deferred++;
    for (uint32_t i = n; i < hfx_ndirty; i++) hfx_dirty[i - n] = hfx_dirty[i];
    hfx_ndirty -= n;
    return used;
}
#endif

/* ---------------------------------------------------------------- the UI-loop API */
static void hud_fx_view(uint32_t view)
{
    uint32_t i;
    hfx_view = (uint8_t)view;
    for (i = 0; i < HFX_POOL; i++) hfx_pool[i].on = 0;
    for (i = 0; i < RX_TGT_N; i++) { hfx_tst[i] = 0; hfx_ttt[i] = 0; }
    hfx_xh = 0; hfx_xh_fire = 0; hfx_kick = 0; hfx_step = 0; hfx_zw = 0; hfx_ndirty = 0;
    hfx_lastring = hfx_ring.dropped;
}

static void hud_fx_set(uint32_t level) { hfx_set = (uint8_t)(level > HFX_FULL ? HFX_AUTO : level); }

/* one UI pass (every HFX_TICK_MS or so): now_ms any monotonic ms clock. Returns the pixels pushed. */
static uint32_t hud_fx_frame(uint32_t now_ms)
{
    uint32_t lv = hfx_level(), steps, i, px;
    if (!hfx_started) {
        hfx_started = 1;
        hfx_last_ms = now_ms - HFX_TICK_MS;
    }
    steps = (now_ms - hfx_last_ms) / HFX_TICK_MS;
    if (!steps)
        return 0;
    hfx_last_ms += steps * HFX_TICK_MS;
    hfx_st.frames++;
    if (steps > 3u) {                        /* behind: the world moves on, we draw once */
        hfx_st.behind_frames++;
        if (steps > 32u) { hfx_last_ms = now_ms; steps = 32u; }     /* a long stall: resynchronise, do not replay it */
    }
    hfx_drain(lv);
    for (i = 0; i < steps; i++)
        hfx_tick(lv);
    px = hfx_flush();
    hfx_st.px_last = px;
    if (px > hfx_st.px_max) hfx_st.px_max = px;
    return px;
}
