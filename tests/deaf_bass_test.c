/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: tests of deaf_bass.c (the auto-bass note, CoralFlower's cfp_bass_calc with an octave and a zone).
 *   cc -std=c99 -Wall -Wextra -Ifirmware/src -o build/host/deaf_bass_test tests/deaf_bass_test.c firmware/src/deaf_bass.c \
 *      firmware/src/deaf_chord.c firmware/src/deaf_theory.c
 */
#include <stdio.h>
#include <string.h>
#include "deaf_bass.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

/* CoralFlower's cfp_bass_calc, verbatim but for its two fields as arguments (the reference) */
static int cf_ref(int root_note, int bass_pc, int bass_oct, int octaver, uint8_t out[2])
{
    int n = 0, b;
    b = root_note - 12 + 12 * bass_oct;
    b += ((bass_pc - (b % 12 + 12) % 12 + 18) % 12) - 6;
    while (b < 12)
        b += 12;
    while (b > 96)
        b -= 12;
    out[n++] = (uint8_t)b;
    if (octaver && b + 12 <= 120)
        out[n++] = (uint8_t)(b + 12);
    return n;
}

int main(void)
{
    deaf_bass_cfg_t B;
    uint8_t o[2], r[2];
    int n, m, root, pc, oc, ov;

    deaf_bass_defaults(&B);
    CHECK(B.oct == 0 && !B.octaver && B.lo == 28 && B.hi == 55, "defaults: zone 28..55 (E1..G3)");
    deaf_bass_defaults_cf(&B);
    CHECK(B.lo == 12 && B.hi == 96, "CoralFlower compat zone 12..96");
    deaf_bass_defaults(&B);
    n = deaf_bass_calc(60, 0, &B, o);
    CHECK(n == 1 && o[0] == 48, "C4 root: C3 bass (%d)", o[0]);
    n = deaf_bass_calc(60, 4, &B, o);
    CHECK(n == 1 && o[0] == 52, "C/E: E3 (%d)", o[0]);
    n = deaf_bass_calc(60, 7, &B, o);
    CHECK(n == 1 && o[0] == 43, "C/G: the G below, G2 (%d)", o[0]);
    n = deaf_bass_calc(60, 6, &B, o);
    CHECK(n == 1 && o[0] == 42, "tritone: down (%d)", o[0]);
    B.oct = -1;
    n = deaf_bass_calc(60, 0, &B, o);
    CHECK(n == 1 && o[0] == 36, "OCT -1: C2 (808 sub)");
    B.oct = 9;                                   /* clamps to +3 */
    n = deaf_bass_calc(48, 0, &B, o);
    CHECK(n == 1 && o[0] == 48, "OCT clamp +3, folded into the zone (%d)", o[0]);
    deaf_bass_defaults_cf(&B);
    B.oct = 9;
    n = deaf_bass_calc(48, 0, &B, o);
    CHECK(n == 1 && o[0] == 72, "OCT clamp +3 in the CoralFlower zone (%d)", o[0]);
    deaf_bass_defaults(&B);
    B.oct = 0;
    B.octaver = 1;
    n = deaf_bass_calc(60, 0, &B, o);
    CHECK(n == 2 && o[0] == 48 && o[1] == 60, "octaver");
    B.octaver = 0;
    CHECK(deaf_bass_calc(60, -1, &B, o) == 0 && deaf_bass_calc(60, 12, &B, o) == 0, "no bass pc");
    CHECK(deaf_bass_calc(-1, 0, &B, o) == 0 && deaf_bass_calc(128, 0, &B, o) == 0, "bad root");

    /* C-02: the default zone, every root and pitch class: bass in 28..55 (octaver up to 67) */
    deaf_bass_defaults(&B);
    for (root = 0; root < 128; root++)
        for (pc = 0; pc < 12; pc++) {
            n = deaf_bass_calc(root, pc, &B, o);
            CHECK(n == 1 && o[0] >= 28 && o[0] <= 55 && o[0] % 12 == pc, "default zone r%d pc%d -> %d", root, pc, o[0]);
        }
    /* ... and from the live keys: all 27 keys, every tonic, a few scales */
    {
        int tonic, key, sc;
        for (sc = 0; sc < 3; sc++)
            for (tonic = 0; tonic < 12; tonic++)
                for (key = 0; key < 27; key++) {
                    deaf_chord_cfg_t G;
                    deaf_chord_t C;
                    deaf_chord_defaults(&G);
                    G.tonic = (uint8_t)tonic;
                    G.scale = (uint8_t)sc;
                    deaf_chord_init(&C, &G);
                    deaf_chord_key(&C, 20, 1);
                    deaf_chord_key(&C, key, 1);
                    if (deaf_bass_of(&C.out, &B, o) == 1)
                        CHECK(o[0] >= 28 && o[0] <= 55, "live bass tonic %d key %d -> %d", tonic, key, o[0]);
                }
    }

    /* every root, pitch class, octave and octaver: the same as CoralFlower's on its own zone */
    deaf_bass_defaults_cf(&B);
    for (root = 0; root < 128; root++)
        for (pc = 0; pc < 12; pc++)
            for (oc = -3; oc <= 3; oc++)
                for (ov = 0; ov < 2; ov++) {
                    B.oct = (int8_t)oc;
                    B.octaver = (uint8_t)ov;
                    n = deaf_bass_calc(root, pc, &B, o);
                    m = cf_ref(root, pc, oc, ov, r);
                    CHECK(n == m && o[0] == r[0] && (n < 2 || o[1] == r[1]), "vs cfp_bass_calc r%d pc%d o%d v%d", root, pc,
                          oc, ov);
                    CHECK(o[0] % 12 == pc, "pitch class kept");
                }

    /* the zone: a low key zone for the 808 (36..47), the note folds into it */
    deaf_bass_defaults(&B);
    B.lo = 36;
    B.hi = 47;
    for (root = 24; root < 110; root++)
        for (pc = 0; pc < 12; pc++) {
            n = deaf_bass_calc(root, pc, &B, o);
            CHECK(n == 1 && o[0] >= 36 && o[0] <= 47 && o[0] % 12 == pc, "zone 36..47: r%d pc%d -> %d", root, pc, o[0]);
        }
    B.hi = 40;                                    /* under an octave: widened to 36..47 */
    n = deaf_bass_calc(70, 11, &B, o);
    CHECK(n == 1 && o[0] == 47, "narrow zone widened (%d)", o[0]);
    B.lo = 200;                                   /* bad zone stays in MIDI */
    B.hi = 255;
    n = deaf_bass_calc(60, 3, &B, o);
    CHECK(n == 1 && o[0] <= 127 && o[0] % 12 == 3, "bad zone kept in MIDI (%d)", o[0]);

    /* from the chord model: C4 + Major button (Top layout, printed pitch) -> bass a C an octave under the root */
    deaf_bass_defaults(&B);
    {
        deaf_chord_cfg_t G;
        deaf_chord_t C;
        deaf_chord_defaults(&G);
        G.octave = (int8_t)-DEAF_OCT_BASE;
        G.algo = DEAF_ALG_TOP;
        deaf_chord_init(&C, &G);
        deaf_bass_defaults(&B);
        CHECK(deaf_bass_of(&C.out, &B, o) == 0, "nothing sounding: no bass");
        deaf_chord_key(&C, 20, 1);                /* upper key 20 (C#5): button 8, Major by default */
        deaf_chord_key(&C, 7, 1);                 /* C4: a root */
        CHECK(C.out.sounding && !C.out.single && C.out.root_pc == 0, "C major sounds");
        n = deaf_bass_of(&C.out, &B, o);
        CHECK(n == 1 && o[0] == C.out.root_note - 12 && o[0] % 12 == 0, "bass under the root (%d, root %d)", o[0],
              C.out.root_note);
        deaf_chord_key(&C, 20, 0);
        deaf_chord_reset(&C);
        deaf_chord_key(&C, 7, 1);                 /* no button: single notes, no bass */
        CHECK(C.out.single && deaf_bass_of(&C.out, &B, o) == 0, "single notes: no bass");
    }

    printf("deaf_bass: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
