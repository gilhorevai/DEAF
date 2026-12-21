/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: tests of deaf_strum.c (STRUM UP / DOWN order and timing, swing as Felucca's core.h swing_step_len).
 *   cc -std=c99 -Wall -Wextra -Ifirmware/src -o build/host/deaf_strum_test tests/deaf_strum_test.c firmware/src/deaf_strum.c
 */
#include <stdio.h>
#include <string.h>
#include "deaf_strum.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

/* Felucca's own formula (core.h swing_step_len, track_swing clamped to 0..100) */
static unsigned felucca_len(unsigned base, unsigned idx, int swing)
{
    int sw = (swing < 0 ? 0 : swing > 100 ? 100 : swing) * (int)base / 250;
    return base + (unsigned)((idx & 1u) ? -sw : sw);
}

#define TPS (44100u * 256u)    /* Felucca's sequencer time: q8 samples at 44.1 kHz */

int main(void)
{
    static const uint8_t cmaj[3] = {67, 60, 64};   /* (any order in) */
    uint8_t o[DEAF_STRUM_MAX];
    deaf_strum_t p;
    int n, i, sw;
    unsigned b, idx;

    /* order: low to high for UP, high to low for DOWN, over OCTAVE octaves (cfa_strum_start) */
    n = deaf_strum_order(cmaj, 3, DEAF_STRUM_UP, 1, o);
    CHECK(n == 3 && o[0] == 60 && o[1] == 64 && o[2] == 67, "up 1 oct: %d %d %d %d", n, o[0], o[1], o[2]);
    n = deaf_strum_order(cmaj, 3, DEAF_STRUM_DOWN, 1, o);
    CHECK(n == 3 && o[0] == 67 && o[1] == 64 && o[2] == 60, "down 1 oct");
    n = deaf_strum_order(cmaj, 3, DEAF_STRUM_UP, 2, o);
    CHECK(n == 6 && o[3] == 72 && o[4] == 76 && o[5] == 79, "up 2 oct: %d", n);
    n = deaf_strum_order(cmaj, 3, DEAF_STRUM_DOWN, 2, o);
    CHECK(n == 6 && o[0] == 79 && o[5] == 60, "down 2 oct");
    n = deaf_strum_order(cmaj, 3, DEAF_STRUM_UP, 9, o);         /* OCTAVE clamps to 4 */
    CHECK(n == 12 && o[11] == 67 + 36, "oct clamp: %d", n);
    n = deaf_strum_order(cmaj, 3, DEAF_STRUM_OFF, 3, o);        /* OFF: one octave */
    CHECK(n == 3, "off one octave");
    {
        static const uint8_t hi[2] = {120, 125};                /* past 127 left out */
        n = deaf_strum_order(hi, 2, DEAF_STRUM_UP, 2, o);
        CHECK(n == 2 && o[0] == 120 && o[1] == 125, "high notes dropped above 127: %d", n);
    }
    {
        uint8_t many[20];
        for (i = 0; i < 20; i++)
            many[i] = (uint8_t)(40 + i);
        n = deaf_strum_order(many, 20, DEAF_STRUM_UP, 2, o);    /* at most 16 */
        CHECK(n == DEAF_STRUM_MAX && o[0] == 40 && o[15] == 55, "16 max: %d", n);
    }
    CHECK(deaf_strum_order(cmaj, 0, DEAF_STRUM_UP, 1, o) == 0, "no notes");

    /* the gap: ms to ticks; 0 = unset: 40 ms; 1..4 ms clamp to 5 ms (C-04) */
    CHECK(deaf_strum_gap(10, 1000) == 10, "gap 10 ms at 1 kHz");
    CHECK(deaf_strum_gap(25, TPS) == 25u * 44100u * 256u / 1000u, "gap 25 ms in q8 samples: %u", deaf_strum_gap(25, TPS));
    CHECK(deaf_strum_gap(0, TPS) == deaf_strum_gap(40, TPS), "gap 0 -> 40 ms");
    CHECK(deaf_strum_gap(4, TPS) == deaf_strum_gap(5, TPS), "gap 4 -> 5 ms");
    CHECK(deaf_strum_gap(2, TPS) == deaf_strum_gap(5, TPS) && deaf_strum_gap(1, TPS) == 5u * 44100u * 256u / 1000u,
          "gap 1..2 ms -> 5 ms, not 40");
    CHECK(deaf_strum_gap(5, TPS) == 5u * 44100u * 256u / 1000u, "gap 5 kept");
    CHECK(deaf_strum_gap(1000, TPS) == TPS, "gap 1 s: no overflow");

    /* the plan: note i at start + i * gap */
    n = deaf_strum_plan(&p, cmaj, 3, DEAF_STRUM_UP, 1, 5000, 300, 0);
    CHECK(n == 3 && p.n == 3 && p.at[0] == 5000 && p.at[1] == 5300 && p.at[2] == 5600 && p.note[2] == 67, "plan up");
    n = deaf_strum_plan(&p, cmaj, 3, DEAF_STRUM_DOWN, 1, 0, 300, 0);
    CHECK(n == 3 && p.note[0] == 67 && p.at[0] == 0 && p.note[2] == 60 && p.at[2] == 600, "plan down");
    n = deaf_strum_plan(&p, cmaj, 3, DEAF_STRUM_OFF, 1, 777, 300, 0);
    CHECK(n == 3 && p.at[0] == 777 && p.at[1] == 777 && p.at[2] == 777, "plan off: together");
    /* limit: the strum fits the step (the last note starts before start + limit) */
    n = deaf_strum_plan(&p, cmaj, 3, DEAF_STRUM_UP, 2, 1000, 500, 1000);
    CHECK(n == 6 && p.at[5] < 2000 && p.at[1] - p.at[0] == 999 / 5, "limit compresses: last %u", p.at[5]);
    n = deaf_strum_plan(&p, cmaj, 3, DEAF_STRUM_UP, 1, 0, 100, 1000);
    CHECK(p.at[2] == 200, "limit not reached: gap kept");
    n = deaf_strum_plan(&p, cmaj, 1, DEAF_STRUM_UP, 1, 42, 100, 1);
    CHECK(n == 1 && p.at[0] == 42, "one note: at start");

    /* C-03: limit = the swung step length, odd and even steps, swing 100 (70 / 30) */
    {
        unsigned base = 1000, k;
        static const uint8_t six[6] = {40, 43, 47, 50, 54, 57};
        for (k = 0; k < 4; k++) {
            unsigned len = deaf_swing_step_len(base, k, 100), start = deaf_swing_step_start(base, k, 100);
            n = deaf_strum_plan_step(&p, six, 6, DEAF_STRUM_UP, 1, base, k, 100, 0, 1000, 1000);   /* 1 s gaps: shrink */
            CHECK(n == 6 && p.at[0] == start && p.at[5] < start + len, "swing 100 step %u: last %u inside [%u,%u)", k,
                  p.at[5], start, start + len);
            n = deaf_strum_plan(&p, six, 6, DEAF_STRUM_UP, 1, start, 400, len);
            CHECK(p.at[5] < start + len, "swing 100 step %u: swung limit holds", k);
            n = deaf_strum_plan(&p, six, 6, DEAF_STRUM_UP, 1, start, 190, base);   /* the old misuse: base as limit */
            if (k & 1u)
                CHECK(p.at[5] >= start + len, "odd swung step: the BASE limit overruns the step (why C-03)");
        }
        CHECK(deaf_swing_step_len(base, 1, 100) == 600 && deaf_swing_step_len(base, 0, 100) == 1400, "70/30");
    }

    /* swing: as Felucca's swing_step_len, every base and swing, a pair always 2 * base */
    for (b = 1; b < 3000; b += 37)
        for (sw = -10; sw <= 110; sw += 3)
            for (idx = 0; idx < 4; idx++) {
                CHECK(deaf_swing_step_len(b, idx, sw) == felucca_len(b, idx, sw), "len b %u sw %d idx %u", b, sw, idx);
                if (idx & 1u)
                    CHECK(deaf_swing_step_len(b, idx - 1, sw) + deaf_swing_step_len(b, idx, sw) == 2u * b, "pair");
            }
    CHECK(deaf_swing_step_len(1000, 0, 100) == 1400 && deaf_swing_step_len(1000, 1, 100) == 600, "100: 70/30");
    CHECK(deaf_swing_step_len(1000, 0, (54 - 50) * 5) == 1080, "MPC 54 %% = swing 20");
    CHECK(deaf_swing_step_start(1000, 0, 100) == 0 && deaf_swing_step_start(1000, 1, 100) == 1400 &&
          deaf_swing_step_start(1000, 2, 100) == 2000 && deaf_swing_step_start(1000, 3, 100) == 3400, "starts");
    for (idx = 1; idx < 64; idx++)
        CHECK(deaf_swing_step_start(999, idx, 37) ==
              deaf_swing_step_start(999, idx - 1, 37) + deaf_swing_step_len(999, idx - 1, 37), "start chain %u", idx);
    CHECK(deaf_swing_step_len(30000000u, 0, 100) == 42000000u, "long steps (30 BPM q8): no overflow");

    /* a strum on the swung, nudged step: the odd step of a swung pair starts late, its notes after */
    {
        unsigned base = 5512u * 256u, start = deaf_swing_step_start(base, 1, 50) + 1000u;
        unsigned gap = deaf_strum_gap(20, TPS);
        n = deaf_strum_plan(&p, cmaj, 3, DEAF_STRUM_UP, 1, start, gap, deaf_swing_step_len(base, 1, 50));
        CHECK(n == 3 && p.at[0] == base + base * 50u / 250u + 1000u && p.at[2] == p.at[0] + 2u * gap,
              "swung strum: %u", p.at[0]);
    }

    printf("deaf_strum: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
