/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: the CHORD track's auto-bass note (deaf_bass.h). Ported from CoralFlower's cf_play.c cfp_bass_calc
 * (by FicusFicusov, GPL-3.0-only); the octave and the zone are parameters here. */
#include "deaf_bass.h"

void deaf_bass_defaults(deaf_bass_cfg_t *b)
{
    b->oct = 0;
    b->octaver = 0;
    b->lo = DEAF_BASS_LO;
    b->hi = DEAF_BASS_HI;
}

void deaf_bass_defaults_cf(deaf_bass_cfg_t *b)
{
    deaf_bass_defaults(b);
    b->lo = DEAF_BASS_CF_LO;
    b->hi = DEAF_BASS_CF_HI;
}

int deaf_bass_calc(int root_note, int bass_pc, const deaf_bass_cfg_t *b, uint8_t out[2])
{
    int n = 0, v, lo, hi, oct;
    if (bass_pc < 0 || bass_pc > 11 || root_note < 0 || root_note > 127)
        return 0;
    oct = b->oct < DEAF_BASS_OCT_MIN ? DEAF_BASS_OCT_MIN : b->oct > DEAF_BASS_OCT_MAX ? DEAF_BASS_OCT_MAX : b->oct;
    lo = b->lo > 116 ? 116 : b->lo;
    hi = b->hi > 127 ? 127 : b->hi;
    if (hi - lo < 11)                                /* (a zone under an octave cannot hold every pitch class) */
        hi = lo + 11;
    /* an octave under the root as played, so the bass goes the way the keys go; a bass degree other than the root:
     * its nearest note (cfp_bass_calc) */
    v = root_note - 12 + 12 * oct;
    v += ((bass_pc - (v % 12 + 12) % 12 + 18) % 12) - 6;
    while (v < lo)                                   /* (only the zone folds it: a fold is a jump) */
        v += 12;
    while (v > hi)
        v -= 12;
    out[n++] = (uint8_t)v;
    if (b->octaver && v + 12 <= 120)                 /* the octaver: the same note an octave up */
        out[n++] = (uint8_t)(v + 12);
    return n;
}

int deaf_bass_of(const deaf_chord_out_t *o, const deaf_bass_cfg_t *b, uint8_t out[2])
{
    if (!o->sounding || o->single || o->bass_pc < 0)
        return 0;
    return deaf_bass_calc(o->root_note, o->bass_pc, b, out);
}
