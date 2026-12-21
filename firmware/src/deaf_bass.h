/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: the CHORD track's auto-bass note (pure logic, no firmware state).
 *
 * Ported from CoralFlower's cf_play.c cfp_bass_calc (by FicusFicusov, GPL-3.0-only): the chord's bass pitch class
 * (deaf_chord_out_t.bass_pc: the root, or the bass degree the button asks) placed an octave under the root as played,
 * plus OCT octaves, on the nearest note of that pitch class (-6..+5 semitones), then folded into the bass zone; the
 * octaver adds the same note an octave up. CoralFlower's zone is MIDI 12..96 (DEAF_BASS_CF_LO / HI); DEAF's default
 * zone is 28..55 (E1..G3), and lo / hi stay settable. Integer only, safe in the audio ISR.
 */
#ifndef DEAF_BASS_H
#define DEAF_BASS_H

#include <stdint.h>
#include "deaf_chord.h"

#define DEAF_BASS_LO 28          /* the default zone: E1..G3, a hip-hop bass (no sub-30 Hz notes, nothing above G3) */
#define DEAF_BASS_HI 55
#define DEAF_BASS_CF_LO 12       /* CoralFlower's own zone, for compatibility (deaf_bass_defaults_cf) */
#define DEAF_BASS_CF_HI 96
#define DEAF_BASS_OCT_MIN (-3)
#define DEAF_BASS_OCT_MAX 3

typedef struct {
    int8_t oct;          /* -3..3 octaves from "an octave under the root" (CoralFlower's bass_oct) */
    uint8_t octaver;     /* 1: the note an octave up too (when <= 120) */
    uint8_t lo, hi;      /* the zone the bass note folds into, MIDI; hi - lo < 11 is widened to an octave */
} deaf_bass_cfg_t;

void deaf_bass_defaults(deaf_bass_cfg_t *b);      /* oct 0, no octaver, zone 28..55 (E1..G3) */
void deaf_bass_defaults_cf(deaf_bass_cfg_t *b);   /* the same with CoralFlower's zone 12..96 */
/* the bass of a chord whose root sounds at root_note with bass pitch class bass_pc (0..11; < 0: none): 0..2 notes,
 * the bass first */
int deaf_bass_calc(int root_note, int bass_pc, const deaf_bass_cfg_t *b, uint8_t out[2]);
/* .. of the chord model's output: none while nothing sounds, for single notes, or with no bass degree */
int deaf_bass_of(const deaf_chord_out_t *o, const deaf_bass_cfg_t *b, uint8_t out[2]);

#endif
