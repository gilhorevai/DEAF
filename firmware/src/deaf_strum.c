/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: STRUM UP / STRUM DOWN timing (deaf_strum.h). The strum order is ported from CoralFlower's cf_arp.c
 * (cfa_strum_start, by FicusFicusov, GPL-3.0-only); the swing is Felucca's (core.h swing_step_len). */
#include "deaf_strum.h"

static int32_t deafs_swing(int32_t swing) { return swing < 0 ? 0 : swing > DEAF_SWING_MAX ? DEAF_SWING_MAX : swing; }

uint32_t deaf_swing_step_len(uint32_t base, uint32_t idx, int32_t swing)
{
    uint32_t w = (uint32_t)deafs_swing(swing);
    uint32_t sw = base / 250u * w + base % 250u * w / 250u;   /* base * w / 250 exactly, no 32-bit overflow */
    return (idx & 1u) ? base - sw : base + sw;
}

uint32_t deaf_swing_step_start(uint32_t base, uint32_t idx, int32_t swing)
{
    uint32_t t = (idx >> 1) * 2u * base;
    return (idx & 1u) ? t + deaf_swing_step_len(base, 0u, swing) : t;
}

uint32_t deaf_strum_gap(uint32_t strum_ms, uint32_t ticks_per_s)
{
    uint32_t ms = strum_ms == 0u ? DEAF_STRUM_DEF_MS : strum_ms < DEAF_STRUM_MIN_MS ? DEAF_STRUM_MIN_MS : strum_ms;
    return ticks_per_s / 1000u * ms + ticks_per_s % 1000u * ms / 1000u;   /* (no 64-bit division: none in libc.c) */
}

int deaf_strum_order(const uint8_t *notes, int n, int mode, int oct, uint8_t out[DEAF_STRUM_MAX])
{
    uint8_t s[DEAF_STRUM_MAX];
    int i, j, o, k = 0, m = 0;
    if (!notes || n <= 0)
        return 0;
    if (mode == DEAF_STRUM_OFF || oct < 1)
        oct = 1;
    if (oct > DEAF_STRUM_MAX_OCT)
        oct = DEAF_STRUM_MAX_OCT;
    for (i = 0; i < n && m < DEAF_STRUM_MAX; i++) {     /* low to high (insertion: at most 16 notes) */
        uint8_t v = notes[i];
        for (j = m - 1; j >= 0 && s[j] > v; j--)
            s[j + 1] = s[j];
        s[j + 1] = v;
        m++;
    }
    for (o = 0; o < oct; o++)                             /* over OCTAVE octaves, as cfa_strum_start */
        for (i = 0; i < m && k < DEAF_STRUM_MAX; i++)
            if (s[i] + 12 * o <= 127)
                out[k++] = (uint8_t)(s[i] + 12 * o);
    if (mode == DEAF_STRUM_DOWN)
        for (i = 0; i < k / 2; i++) {
            uint8_t t = out[i];
            out[i] = out[k - 1 - i];
            out[k - 1 - i] = t;
        }
    return k;
}

int deaf_strum_plan(deaf_strum_t *p, const uint8_t *notes, int n, int mode, int oct, uint32_t start, uint32_t gap,
                    uint32_t limit)
{
    int i, k = deaf_strum_order(notes, n, mode, oct, p->note);
    if (mode != DEAF_STRUM_UP && mode != DEAF_STRUM_DOWN)
        gap = 0;
    if (limit && k > 1 && gap > (limit - 1u) / (uint32_t)(k - 1))
        gap = (limit - 1u) / (uint32_t)(k - 1);          /* the last note still inside the step */
    for (i = 0; i < k; i++)
        p->at[i] = start + gap * (uint32_t)i;
    p->n = (uint8_t)k;
    return k;
}

int deaf_strum_plan_step(deaf_strum_t *p, const uint8_t *notes, int n, int mode, int oct, uint32_t base, uint32_t idx,
                         int32_t swing, uint32_t nudge, uint32_t strum_ms, uint32_t ticks_per_s)
{
    return deaf_strum_plan(p, notes, n, mode, oct, deaf_swing_step_start(base, idx, swing) + nudge,
                           deaf_strum_gap(strum_ms, ticks_per_s), deaf_swing_step_len(base, idx, swing));
}
