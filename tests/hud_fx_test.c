/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DEAF contributors */
/* Host test of the RANGE FX simulation (no drawing): the event ring (overflow, order, wrap), the effect pool
 * (priorities, the LOW cap, drops), "behind" handling, timing, the targets, the dirty-rectangle and flash / RAM budgets.
 * Build and run (docs/DEAF-FX.md):
 *   python tools/gen_deaf_fx.py $T/deaf_fx.h
 *   python -m ziglang cc -Wall -DHFX_NO_GFX -I$T tests/hud_fx_test.c -o $T/hud_fx_test && $T/hud_fx_test */
#include <stdio.h>
#include <string.h>
#define HFX_NO_GFX 1
#include "../firmware/src/hud_fx.c"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static uint32_t now;
static uint32_t frame(void) { now += HFX_TICK_MS; return hud_fx_frame(now); }
static uint32_t alive(void) { uint32_t i, n = 0; for (i = 0; i < HFX_POOL; i++) n += hfx_pool[i].on; return n; }
static uint32_t has(uint32_t kind) { uint32_t i, n = 0; for (i = 0; i < HFX_POOL; i++) n += hfx_pool[i].on && hfx_pool[i].kind == kind; return n; }
static void reset(uint32_t view, uint32_t set)
{
    memset(&hfx_ring, 0, sizeof hfx_ring); memset(&hfx_st, 0, sizeof hfx_st);
    hfx_started = 0; hfx_lastring = 0;
    hud_fx_view(view); hud_fx_set(set);
    now = 1000; frame();
}

static void test_ring(void)
{
    hfx_ring_t r; hfx_evt_t e; uint32_t i, round, next = 0, got = 0;
    memset(&r, 0, sizeof r);
    CHECK(!hfx_ring_pop(&r, &e));
    for (i = 0; i < HFX_RING - 1; i++) CHECK(hfx_ring_push(&r, HFX_HAT, 200, i));        /* 31 fit; vel clamps to 127 */
    CHECK(!hfx_ring_push(&r, HFX_KICK, 1, 99));                                           /* the 32nd is dropped, not waited for */
    CHECK(!hfx_ring_push(&r, HFX_KICK, 1, 99));
    CHECK(r.dropped == 2);
    CHECK(hfx_ring_count(&r) == HFX_RING - 1);
    for (i = 0; i < HFX_RING - 1; i++) { CHECK(hfx_ring_pop(&r, &e)); CHECK(e.arg == i && e.kind == HFX_HAT && e.vel == 127); }   /* FIFO */
    CHECK(!hfx_ring_pop(&r, &e));
    for (round = 0; round < 5000; round++) {                                              /* wrap-around, uneven bursts */
        uint32_t n = 1 + round % 7;
        for (i = 0; i < n; i++) CHECK(hfx_ring_push(&r, HFX_STEP, 0, (next++) & 0xFF));
        for (i = 0; i < n; i++) { CHECK(hfx_ring_pop(&r, &e)); CHECK(e.arg == (got++ & 0xFF)); }
    }
    CHECK(got == next);
    CHECK(sizeof(hfx_evt_t) == 4);
}

static void test_pool(void)
{
    uint32_t i;
    reset(HFX_VIEW_RANGE, HFX_AUTO);                                  /* AUTO on RANGE = FULL */
    CHECK(hfx_level() == HFX_FULL);
    hud_fx_push(HFX_KICK, 120, 0); hud_fx_push(HFX_SNARE, 120, 4); hud_fx_push(HFX_HAT, 80, 6); hud_fx_push(HFX_CLAP, 90, 8);
    frame();
    CHECK(alive() == 4);
    hud_fx_push(HFX_PERC, 80, 10);                                    /* full: the HAT (lowest priority) gives way */
    frame();
    CHECK(alive() == 4 && has(HFX_HAT) == 0 && has(HFX_PERC) == 1 && hfx_st.dropped_pool == 1);
    hud_fx_push(HFX_CHORD, 0, 3);                                     /* nothing lower than CHORD: it is dropped */
    frame();
    CHECK(has(HFX_CHORD) == 0 && hfx_st.dropped_pool == 2);
    hud_fx_push(HFX_KICK, 120, 0);                                    /* a new KICK steals the oldest of the lowest (PERC/CLAP) */
    frame();
    CHECK(alive() == 4 && has(HFX_KICK) == 2);
    for (i = 0; i < 40; i++) frame();                                 /* everything ends (the shell lives 30 ticks) */
    CHECK(alive() == 0);

    reset(HFX_VIEW_RANGE, HFX_LOW);                                   /* LOW: 2 effects, only KICK / SNARE */
    hud_fx_push(HFX_KICK, 120, 0); hud_fx_push(HFX_SNARE, 120, 4); hud_fx_push(HFX_HAT, 80, 6); hud_fx_push(HFX_CLAP, 90, 8);
    hud_fx_push(HFX_CHORD, 0, 1); hud_fx_push(HFX_KICK, 110, 0);
    frame();
    CHECK(alive() <= 2 && has(HFX_HAT) == 0 && has(HFX_CLAP) == 0 && has(HFX_CHORD) == 0 && hfx_kick == 0);

    reset(HFX_VIEW_GRID, HFX_AUTO);                                   /* AUTO elsewhere = LOW; the grid has no targets */
    CHECK(hfx_level() == HFX_LOW);
    hud_fx_push(HFX_KICK, 120, 0); hud_fx_push(HFX_HAT, 80, 2);
    frame();
    CHECK(has(HFX_KICK) == 1 && has(HFX_HAT) == 0 && hfx_tst[0] == 0);

    reset(HFX_VIEW_RANGE, HFX_OFF);                                   /* OFF: the ring is drained, nothing starts */
    hud_fx_push(HFX_KICK, 120, 0); hud_fx_push(HFX_STEP, 0, 5);
    frame();
    CHECK(alive() == 0 && hfx_ring_count(&hfx_ring) == 0 && hfx_xh == 0 && hfx_ndirty == 0);
}

static void test_timing(void)
{
    uint32_t i;
    reset(HFX_VIEW_RANGE, HFX_FULL);
    hud_fx_push(HFX_KICK, 120, 0);
    frame();
    for (i = 0; i < 4; i++) frame();
    CHECK(alive() == 1);                                              /* age 5 of 6 */
    frame();
    CHECK(alive() == 0);                                              /* a flash lives 6 ticks = 90 ms */
    CHECK(hud_fx_frame(now + 5) == 0);                                /* less than a tick: nothing to do */
    hud_fx_push(HFX_SNARE, 120, 4);                                   /* a 300 ms stall = 20 ticks: the world moves on at once */
    now += 300;
    hud_fx_frame(now);
    CHECK(hfx_st.behind_frames == 1 && alive() == 1 && hfx_pool[0].age == 20);
    now += 5000; hud_fx_frame(now);                                   /* a very long stall: 32 ticks at most, resynchronised */
    CHECK(alive() == 0);
    hud_fx_push(HFX_KICK, 100, 0); frame();
    CHECK(alive() == 1 && hfx_pool[0].age <= 2);                      /* ... and the next event plays on time */
}

static void test_behind(void)
{
    uint32_t i, steps_seen = 0;
    reset(HFX_VIEW_RANGE, HFX_FULL);
    for (i = 0; i < 15; i++) { hud_fx_push(HFX_KICK, 100, i & 15); hud_fx_push(HFX_STEP, 0, i & 15); }   /* 30 events: far behind */
    CHECK(hfx_ring_count(&hfx_ring) == 30);
    frame();
    CHECK(hfx_ring_count(&hfx_ring) == 0);
    CHECK(hfx_st.dropped_behind > 0 && hfx_st.dropped_behind <= 30 - HFX_KEEP);
    CHECK(hfx_step == 14);                                            /* the playhead state is never lost */
    CHECK(alive() <= HFX_POOL);
    steps_seen = (uint32_t)hfx_st.events;
    CHECK(steps_seen == 15 + HFX_KEEP - 2 && hfx_st.dropped_behind == 30 - HFX_KEEP - 13);   /* 13 STEPs kept from the skipped 26 */
}

static void test_targets(void)
{
    uint32_t i, up = 0;
    reset(HFX_VIEW_RANGE, HFX_FULL);
    hud_fx_push(HFX_SNARE, 100, 4);                                   /* step 4 -> target 2 */
    frame();
    CHECK(hfx_xh == 2 && hfx_xh_fire == 3 && hfx_tst[2] == 1);        /* the event and the first tick are in one frame: hit */
    frame(); frame(); frame(); CHECK(hfx_tst[2] == 2);                /* each of hit / reel / fall holds 4 ticks (60 ms) */
    frame(); frame(); frame(); frame(); CHECK(hfx_tst[2] == 3);
    frame(); frame(); frame(); frame(); CHECK(hfx_tst[2] == 4);
    frame(); frame(); CHECK(hfx_tst[2] == 4 && hfx_xh_fire == 0);     /* stays down for the bar */
    hud_fx_push(HFX_HAT, 60, 5);                                      /* a second hit on a fallen target: no change */
    frame();
    CHECK(hfx_tst[2] == 4);
    hud_fx_push(HFX_KICK, 100, 0);
    frame();
    CHECK(hfx_tst[0] == 1);
    hud_fx_push(HFX_STEP, 0, 0);                                      /* the bar wraps: they all pop back up, in turn */
    frame();
    CHECK(hfx_tst[2] == 8 && hfx_ttt[2] == 1);       /* waits 2 ticks, the first is this frame's */
    for (i = 0; i < 20; i++) frame();
    for (i = 0; i < RX_TGT_N; i++) up += hfx_tst[i] == 0;
    CHECK(up == RX_TGT_N);
}

static uint32_t lcg = 12345;
static uint32_t rnd(void) { lcg = lcg * 1664525u + 1013904223u; return lcg >> 8; }

static void test_budget(void)
{
    uint32_t t, i, worst = 0, r_ok = 1;
    reset(HFX_VIEW_RANGE, HFX_FULL);
    for (t = 0; t < 4000; t++) {                                       /* a storm: ~1.5 events per tick of every kind */
        uint32_t n = rnd() % 4;
        for (i = 0; i < n; i++) hud_fx_push(1 + rnd() % 7, rnd() % 128, rnd() & 15);
        { uint32_t k; uint32_t px; hfx_rect_t keep[HFX_DIRTY]; uint32_t nk;
          now += HFX_TICK_MS * (1 + (rnd() % 20 == 0 ? rnd() % 5 : 0));
          /* the rectangles that will be painted: those within the budget (what hfx_flush counts) */
          px = hud_fx_frame(now);
          (void)keep; (void)nk; (void)k;
          if (px > worst) worst = px; }
        for (i = 0; i < hfx_ndirty; i++)
            if (hfx_dirty[i].w > HFX_MAX_RECT * 2 || hfx_dirty[i].h > HFX_MAX_RECT * 2 || hfx_dirty[i].w < 1 || hfx_dirty[i].h < 1) r_ok = 0;
        CHECK(alive() <= HFX_POOL && hfx_ndirty <= HFX_DIRTY);
    }
    CHECK(r_ok);
    CHECK(worst <= HFX_PX_BUDGET + HFX_MAX_RECT * HFX_MAX_RECT * 2);  /* the budget plus at most the last rectangle (a forced merge: 2 tiles) */
    printf("storm: worst %u px in a frame, %u deferred frames, %u pool drops, %u events\n", (unsigned)worst, (unsigned)hfx_st.deferred,
           (unsigned)hfx_st.dropped_pool, (unsigned)hfx_st.events);
    /* a single effect's rectangle is <= 48 x 48 */
    reset(HFX_VIEW_RANGE, HFX_FULL);
    for (t = 1; t < HFX_KIND_N; t++) {
        hfx_t *e;
        hud_fx_push(t, 127, 15); frame();
        for (i = 0; i < HFX_POOL; i++) {
            e = &hfx_pool[i];
            if (e->on) CHECK(e->bb.w <= HFX_MAX_RECT && e->bb.h <= HFX_MAX_RECT);
        }
        for (i = 0; i < 40; i++) frame();
    }
}

static void test_cost(void)
{
    printf("sprites %u B flash (budget 6144), ring %u B + pool %u B + dirty %u B + targets/state ~32 B RAM (budget 4096)\n",
           (unsigned)HFX_SPRITE_BYTES, (unsigned)sizeof hfx_ring, (unsigned)sizeof hfx_pool, (unsigned)sizeof hfx_dirty);
    CHECK(HFX_SPRITE_BYTES <= 6144u);
    CHECK(sizeof hfx_ring + sizeof hfx_pool + sizeof hfx_dirty + 64 <= 4096u);
}

int main(void)
{
    test_ring(); test_pool(); test_timing(); test_behind(); test_targets(); test_budget(); test_cost();
    printf(fails ? "hud_fx_test: %d FAILED\n" : "hud_fx_test: all passed\n", fails);
    return fails != 0;
}
