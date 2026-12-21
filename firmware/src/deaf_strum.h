/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: STRUM UP / STRUM DOWN timing for the CHORD track (pure logic, no firmware state).
 *
 * The strum algorithm is CoralFlower's (cf_arp.c cfa_strum_start / cfa_tick, by FicusFicusov, GPL-3.0-only): the chord's
 * notes low to high over OCTAVE octaves (high to low for DOWN), the first at once, each next one a strum gap later
 * (DEAF: 40 ms for 0 = unset, 1..4 ms clamped to 5 ms). CoralFlower clocks it in milliseconds from the audio ISR; here it is a plan
 * in the sequencer's own time unit ("ticks": Felucca's q8 samples, or anything else) so the caller schedules the notes:
 *
 *   start = deaf_swing_step_start(step_len, idx, swing) + the step's nudge      (the swung, nudged step time)
 *   gap   = deaf_strum_gap(strum_ms, ticks_per_s)
 *   deaf_strum_plan(&p, notes, n, DEAF_STRUM_UP, octaves, start, gap, deaf_swing_step_len(base, idx, swing))
 *   (or in one call: deaf_strum_plan_step(...))  -> p.note[i] at p.at[i]
 *
 * Swing is Felucca's (core.h swing_step_len): 0..100, the even step of a pair base + swing * base / 250 long, the
 * odd one as much shorter (100: 70 / 30). CoralFlower's 50..75 % maps to swing (pct - 50) * 5.
 * Integer only (no float, no double, no libc): safe in the audio ISR.
 */
#ifndef DEAF_STRUM_H
#define DEAF_STRUM_H

#include <stdint.h>

enum { DEAF_STRUM_OFF = 0, DEAF_STRUM_UP, DEAF_STRUM_DOWN, DEAF_STRUM_NMODES };
#define DEAF_STRUM_MAX 16          /* notes in one strum (CoralFlower's CF_ARP_MAX) */
#define DEAF_STRUM_MAX_OCT 4       /* OCTAVE 1..4 */
#define DEAF_STRUM_DEF_MS 40u      /* the gap when none is asked (0 = unset) */
#define DEAF_STRUM_MIN_MS 5u       /* the tightest gap: 1..4 ms are raised to this (a flam stays tight) */
#define DEAF_SWING_MAX 100

typedef struct {
    uint8_t n;                     /* notes planned */
    uint8_t note[DEAF_STRUM_MAX];  /* in the order they start */
    uint32_t at[DEAF_STRUM_MAX];   /* their start, ticks (start + i * gap, compressed to fit the limit) */
} deaf_strum_t;

/* the length of step idx of a straight length base, swung (core.h swing_step_len, swing clamped to 0..100) */
uint32_t deaf_swing_step_len(uint32_t base, uint32_t idx, int32_t swing);
/* the start of step idx counted from step 0, swung: a pair always takes 2 * base */
uint32_t deaf_swing_step_start(uint32_t base, uint32_t idx, int32_t swing);
/* the strum gap in ticks for strum_ms (0: DEAF_STRUM_DEF_MS; 1..4: DEAF_STRUM_MIN_MS), ticks_per_s ticks a second */
uint32_t deaf_strum_gap(uint32_t strum_ms, uint32_t ticks_per_s);
/* the order a strum plays: notes (any order) sorted low to high over oct octaves (1..4; a note past 127 left out),
 * reversed for DOWN; returns how many (at most DEAF_STRUM_MAX). OFF: low to high, one octave. */
int deaf_strum_order(const uint8_t *notes, int n, int mode, int oct, uint8_t out[DEAF_STRUM_MAX]);
/* the whole plan: the order above, note i at start + i * gap. limit > 0: the last note starts before start + limit
 * (the gap shrinks to fit, so a strum never spills into the next step); OFF: every note at start. Returns p->n. */
int deaf_strum_plan(deaf_strum_t *p, const uint8_t *notes, int n, int mode, int oct, uint32_t start, uint32_t gap,
                    uint32_t limit);
/* the plan for step idx of a straight step length base with swing: start = deaf_swing_step_start + nudge and
 * limit = deaf_swing_step_len(base, idx, swing), so the limit is always the SWUNG length (an odd step is shorter than
 * base; passing base itself lets the last note start after the step ends). Prefer this to deaf_strum_plan. */
int deaf_strum_plan_step(deaf_strum_t *p, const uint8_t *notes, int n, int mode, int oct, uint32_t base, uint32_t idx,
                         int32_t swing, uint32_t nudge, uint32_t strum_ms, uint32_t ticks_per_s);

#endif
