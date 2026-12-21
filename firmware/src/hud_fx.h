/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DEAF contributors */
/* DEAF "RANGE" FX (hud_fx.c): music-reactive shooting-range animations. Design and budgets: docs/DEAF-FX.md.
 *
 * THREADING: the sequencer / audio side only ever calls hud_fx_push() (wait-free, O(1), no lock, no allocation, no
 * drawing: safe from the audio ISR or core 1). Everything else (the effect pool, drawing, the LCD) runs in the UI
 * loop, one hud_fx_frame() call per UI pass. The two sides share only the single-writer / single-reader event ring
 * below, so nothing the effects do can ever block or delay the audio.
 *
 * WIRING (not done yet, see docs/DEAF-FX.md): in seq.c where a step triggers a voice (the place that calls the voice
 * trigger for the drum lanes, with its velocity) add
 *     hud_fx_push(HFX_KICK / HFX_SNARE / HFX_HAT / HFX_CLAP / HFX_PERC, velocity, step & 15);
 * once per step boundary, hud_fx_push(HFX_STEP, 0, step & 15); when the chord engine changes the chord,
 * hud_fx_push(HFX_CHORD, 0, root_pc). Included by felucca.c after hud.c (a unity build: all static). */
#pragma once
#include <stdint.h>

/* event kinds (hfx_evt_t.kind) */
enum { HFX_NONE = 0, HFX_KICK, HFX_SNARE, HFX_HAT, HFX_CLAP, HFX_PERC, HFX_CHORD, HFX_STEP, HFX_KIND_N };

/* one trigger: vel 0..127 (the intensity), arg: the step 0..15 for the hits and HFX_STEP, the root 0..11 for HFX_CHORD */
typedef struct { uint8_t kind, vel, arg, pad; } hfx_evt_t;

/* the lock-free ring: ONE writer (head, dropped), ONE reader (tail). A power of two; one slot is kept empty, so it
 * holds HFX_RING - 1 events. When full the writer drops the new event (and counts it): it never waits. */
#define HFX_RING 32u
typedef struct {
    hfx_evt_t e[HFX_RING];
    volatile uint8_t head;      /* written by the writer only */
    volatile uint8_t tail;      /* written by the reader only */
    volatile uint8_t dropped;   /* written by the writer only (wraps; the reader diffs it) */
} hfx_ring_t;

/* one core, one byte index: a volatile read plus a compiler barrier orders it (this target has no atomic builtins) */
static inline uint8_t hfx_ld(const volatile uint8_t *p) { uint8_t v = *p; __asm__ volatile("" ::: "memory"); return v; }

static inline uint32_t hfx_ring_push(hfx_ring_t *r, uint32_t kind, uint32_t vel, uint32_t arg)
{
    uint8_t h = r->head, n = (uint8_t)((h + 1u) & (HFX_RING - 1u));
    if (n == hfx_ld(&r->tail)) {
        r->dropped = (uint8_t)(r->dropped + 1u);
        return 0;
    }
    r->e[h].kind = (uint8_t)kind;
    r->e[h].vel = (uint8_t)(vel > 127u ? 127u : vel);
    r->e[h].arg = (uint8_t)arg;
    r->e[h].pad = 0;
    __asm__ volatile("" ::: "memory");
    r->head = n;        /* publish after the payload */
    return 1;
}

static inline uint32_t hfx_ring_pop(hfx_ring_t *r, hfx_evt_t *out)
{
    uint8_t t = r->tail;
    if (t == hfx_ld(&r->head))
        return 0;
    *out = r->e[t];
    __asm__ volatile("" ::: "memory");
    r->tail = (uint8_t)((t + 1u) & (HFX_RING - 1u));
    return 1;
}

static inline uint32_t hfx_ring_count(const hfx_ring_t *r)      /* reader side: events waiting */
{
    return (uint32_t)((hfx_ld(&r->head) - r->tail) & (HFX_RING - 1u));
}

/* the FX setting (a menu value; persistence comes with the wiring: settings_persist.c, one byte) */
#define HFX_AUTO 0u             /* the default: FULL on the RANGE view, LOW elsewhere */
#define HFX_OFF  1u             /* nothing moves (the RANGE view stays as drawn) */
#define HFX_LOW  2u             /* at most 2 effects: kick flash + snare shell; no tracers, sparks, radar or kick-frame */
#define HFX_FULL 3u             /* at most 4 effects, everything */

/* views */
#define HFX_VIEW_RANGE 0u       /* the full RANGE performance screen (hud_range_draw) */
#define HFX_VIEW_GRID  1u       /* the beat grid's header strip: a 36 x 20 px window at (46, 3) */

/* budgets (tests/hud_fx_test.c checks them) */
#define HFX_POOL        4u      /* transient effects alive at once (FULL; LOW: 2) */
#define HFX_TICK_MS     15u     /* the UI loop pass */
#define HFX_MAX_RECT    48      /* a dirty rectangle is at most this wide / high */
#define HFX_PX_BUDGET   6000u   /* pixels pushed to the LCD per frame (~8 ms at 12 MHz SPI); the rest waits a frame */
#define HFX_BEHIND      12u     /* a backlog above this is "behind": older non-STEP events are dropped */
#define HFX_KEEP        4u      /* ... keeping the newest HFX_KEEP of them */

/* the audio -> UI ring and THE audio-side call (here, not in hud_fx.c, so seq.c can push without the drawing code) */
static hfx_ring_t hfx_ring;
static inline void hud_fx_push(uint32_t kind, uint32_t vel, uint32_t arg)
{
    hfx_ring_push(&hfx_ring, kind, vel, arg);
}
