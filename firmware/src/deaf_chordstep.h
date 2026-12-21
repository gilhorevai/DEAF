/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: how a step of the CHORD track (track 4, trk[3]) stores a chord, and the chord a step is built from.
 * Defined here, not wired yet (research/06-chord-integration.md §3): the sequencer keeps Felucca's step_t, no format
 * change:
 *   step_t.note[0..3], .n   the voicing, at most DEAF_CS_NOTES notes, low to high. A chord of more tones loses its
 *                           fifth first, then doubled pitch classes, then the 9th, then the 11th, then its highest
 *                           tones (never the root): deaf_cs_reduce.
 *   step_t.acc              chord metadata (the chord track never sets step_t.hit, so acc is free there; seq_step must
 *                           ignore hit / acc on track 4):
 *       bits 0..3  bass pitch class + 1 (0: no auto-bass)            DEAF_CS_BASS
 *       bits 4..5  strum: DEAF_STRUM_OFF / UP / DOWN (3 reserved)    DEAF_CS_STRUM
 *       bit 6      follow key: re-voice when KEY / SCALE change      DEAF_CS_FOLLOW
 *       bit 7      shell voicing: the step was built as a shell (DEAF_CS_SHELL). Informative only: the notes
 *                  carry the voicing, so a 0 here (every older step) decodes exactly as before
 * deaf_chord_step_t mirrors those three fields so this stays testable without core.h; the wiring copies them.
 * Integer only, no libc: safe in the audio ISR.
 */
#ifndef DEAF_CHORDSTEP_H
#define DEAF_CHORDSTEP_H

#include <stdint.h>
#include "deaf_theory.h"
#include "deaf_chord.h"
#include "deaf_strum.h"

#define DEAF_CS_NOTES 4
#define DEAF_CS_BASS 0x0Fu
#define DEAF_CS_STRUM_SH 4
#define DEAF_CS_STRUM (3u << DEAF_CS_STRUM_SH)
#define DEAF_CS_FOLLOW 0x40u
#define DEAF_CS_SHELL 0x80u

typedef struct {
    uint8_t note[DEAF_CS_NOTES];   /* = step_t.note */
    uint8_t n;                     /* = step_t.n (0: empty) */
    uint8_t acc;                   /* = step_t.acc on track 4 */
} deaf_chord_step_t;

/* the acc byte of bass_pc (0..11, < 0 or > 11: none), strum (DEAF_STRUM_*; others: OFF) and follow (0 / 1) */
static inline uint8_t deaf_cs_acc(int bass_pc, int strum, int follow)
{
    uint32_t a = (bass_pc >= 0 && bass_pc < 12) ? (uint32_t)bass_pc + 1u : 0u;
    if (strum == DEAF_STRUM_UP || strum == DEAF_STRUM_DOWN)
        a |= (uint32_t)strum << DEAF_CS_STRUM_SH;
    if (follow)
        a |= DEAF_CS_FOLLOW;
    return (uint8_t)a;
}
/* the bass pitch class an acc byte holds, -1 for none (or a damaged 13..15) */
static inline int deaf_cs_bass_pc(uint8_t acc)
{
    uint32_t b = acc & DEAF_CS_BASS;
    return b >= 1u && b <= 12u ? (int)b - 1 : -1;
}
static inline int deaf_cs_strum(uint8_t acc)
{
    uint32_t s = (acc & DEAF_CS_STRUM) >> DEAF_CS_STRUM_SH;
    return s == DEAF_STRUM_UP || s == DEAF_STRUM_DOWN ? (int)s : DEAF_STRUM_OFF;
}
static inline int deaf_cs_follow(uint8_t acc) { return (acc & DEAF_CS_FOLLOW) != 0u; }

/* the chord types a step is built with (the CHORD page's black keys pick them; black key 0 is HOLD) */
enum {
    DEAF_CT_DIA = 0,   /* the scale's own triad on the degree */
    DEAF_CT_DIA7,      /* .. its seventh chord */
    DEAF_CT_MAJ, DEAF_CT_MIN, DEAF_CT_DOM7, DEAF_CT_SUS2, DEAF_CT_SUS4, DEAF_CT_MAJ6, DEAF_CT_ADD9,
    DEAF_CT_MAJ7, DEAF_CT_MIN7, DEAF_CT_MIN6, DEAF_CT_MAJ9, DEAF_CT_MIN9, DEAF_CT_DIM, DEAF_CT_AUG, DEAF_CT_POWER,
    DEAF_NCT
};
#define DEAF_CS_INV_AUTO DEAF_INV_AUTO   /* the inversion closest to the previous chord */

typedef struct {
    uint8_t scale;     /* DEAF_SC_* (27 scales) */
    uint8_t tonic;     /* KEY, pitch class 0..11 */
    uint8_t degree;    /* scale degree of the root, 0-based; past the scale's size it climbs octaves (white keys) */
    uint8_t type;      /* DEAF_CT_* */
    int8_t inv;        /* 0..3, DEAF_CS_INV_AUTO */
    int8_t octave;     /* MIDI octave of the tonic: 4 puts the tonic in C4..B4 (C4 = 60) */
    uint8_t reg_hi;    /* the highest note of the voicing: the whole chord drops an octave while it is above this.
                        * 0: DEAF_CS_REG_HI (C5 = 84, a keys register C3..C5); 127: no fold */
    uint8_t shell;     /* 0: the normal voicing (inv); else DEAF_SH_A / B / AUTO, | DEAF_SH_ROOTLESS. Any other value = 0 */
} deaf_chord_spec_t;
/* shell voicings: 3 notes (inv is ignored), a guide-tone voicing.
 *   A: root, 3rd, 7th         B: root, 7th, 3rd (an octave up)
 * No 7th in the chord: the colour tone takes its place, the first the chord has of 6th, 9th, then the 5th (b5 / #5
 * for dim / aug). A sus chord's sus tone stands for the 3rd; power chords give root + 5th (2 notes).
 * ROOTLESS (for the auto-bass playing the root): 3rd, 7th, plus the 9th (on a chord with a 3rd; for a triad the 5th
 * takes the 7th's place and the 9th follows), or the 5th when the chord has no 3rd (sus). Always within the keys
 * register: the lowest note >= DEAF_CS_SHELL_LO (C3 = 48), the top <= reg_hi where that leaves the bottom in range.
 * AUTO: A or B, whichever moves fewer semitones from prev (the previous chord's notes, the caller's); no prev: A. */
#define DEAF_SH_A 1
#define DEAF_SH_B 2
#define DEAF_SH_AUTO 3
#define DEAF_SH_ROOTLESS 4
#define DEAF_CS_SHELL_LO 48
#define DEAF_CS_REG_HI 84

/* the form (type and added degrees) of a chord type; DIA / DIA7 have none of their own (*dia = 3 / 4 tones) */
deaf_form_t deaf_cs_type_form(int type, int *dia);
/* the 3-letter label of a chord type ("DIA", "maj", "m7" ...) */
const char *deaf_cs_type_name(int type);
/* notes (low to high, any count) cut to at most DEAF_CS_NOTES as above; root_pc is the chord's root. Returns how
 * many, kept low to high in out (out may be notes). */
int deaf_cs_reduce(const uint8_t *notes, int n, int root_pc, uint8_t out[DEAF_CS_NOTES]);
/* the notes of a spec: at most 4, low to high, the inversion applied after the cut (so it walks the 4 notes kept);
 * AUTO picks the one closest to prev (n_prev notes; none: root position). *root_pc / *root_note: the root, may be
 * NULL. Returns how many (0 for a bad spec). */
int deaf_cs_build(const deaf_chord_spec_t *s, const uint8_t *prev, int n_prev, uint8_t out[DEAF_CS_NOTES],
                  int *root_pc, int *root_note);
/* a step from a spec, with its bass degree (0 the root, 1 the next chord tone ...; < 0: no bass), strum and follow */
int deaf_cs_from_spec(const deaf_chord_spec_t *s, const uint8_t *prev, int n_prev, int bass_deg, int strum, int follow,
                      deaf_chord_step_t *st);
/* a step from what the chord keys play (deaf_chord_t.out, as live recording would take it); bass: 1 = keep its bass */
int deaf_cs_from_out(const deaf_chord_out_t *o, int bass, int strum, int follow, deaf_chord_step_t *st);
/* FOLLOW KEY: a step written in old_tonic / old_scale re-voiced for new_tonic / new_scale: moved by the nearest
 * interval between the tonics (-6..+5); a note on a degree of the old scale goes to the same degree of the new one
 * when the two scales have as many tones (C major's E -> C minor's Eb), any other note to the nearest note of the new
 * scale (ties down); repeats dropped; the bass too. Steps without the follow bit are left alone. Returns 1 when it
 * changed. */
int deaf_cs_follow_key(deaf_chord_step_t *st, int old_tonic, int old_scale, int new_tonic, int new_scale);

#endif
