/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: tests of deaf_chordstep.c (the CHORD track's step encoding: the acc byte round trip, the spec -> 4 notes
 * converter, the cut to 4 notes, steps from the chord keys, FOLLOW KEY).
 *   cc -std=c99 -Wall -Wextra -Ifirmware/src -o build/host/deaf_chordstep_test tests/deaf_chordstep_test.c \
 *      firmware/src/deaf_chordstep.c firmware/src/deaf_chord.c firmware/src/deaf_theory.c
 */
#include <stdio.h>
#include <string.h>
#include "deaf_chordstep.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

static int notes_are(const uint8_t *v, int n, int a, int b, int c, int d)
{
    int want[4] = {a, b, c, d}, k = d >= 0 ? 4 : c >= 0 ? 3 : 2, i;
    if (n != k)
        return 0;
    for (i = 0; i < k; i++)
        if (v[i] != want[i])
            return 0;
    return 1;
}

static int build(int scale, int tonic, int deg, int type, int inv, int oct, uint8_t out[4])
{
    deaf_chord_spec_t s;
    memset(&s, 0, sizeof s);
    s.scale = (uint8_t)scale;
    s.tonic = (uint8_t)tonic;
    s.degree = (uint8_t)deg;
    s.type = (uint8_t)type;
    s.inv = (int8_t)inv;
    s.octave = (int8_t)oct;
    return deaf_cs_build(&s, 0, 0, out, 0, 0);
}

int main(void)
{
    uint8_t v[4];
    int n, b, s, f, sc, deg, t, inv, i;

    /* 1. the acc byte: every value round-trips, bit 7 stays 0 */
    for (b = -1; b < 12; b++)
        for (s = 0; s < 3; s++)
            for (f = 0; f < 2; f++) {
                uint8_t a = deaf_cs_acc(b, s, f);
                CHECK(deaf_cs_bass_pc(a) == b && deaf_cs_strum(a) == s && deaf_cs_follow(a) == f && !(a & 0x80u),
                      "acc round trip b%d s%d f%d -> %02x", b, s, f, a);
            }
    CHECK(deaf_cs_acc(-1, 0, 0) == 0, "empty metadata is 0 (old projects' track 4 reads as no bass, no strum)");
    CHECK(deaf_cs_acc(12, 7, 0) == 0 && deaf_cs_acc(-5, -1, 0) == 0, "bad values: none");
    CHECK(deaf_cs_acc(0, DEAF_STRUM_DOWN, 1) == (0x01u | 0x20u | 0x40u), "layout: bass+1 | strum << 4 | follow << 6");
    for (i = 0; i < 256; i++) {                  /* any byte decodes to something sane (damaged data) */
        int bp = deaf_cs_bass_pc((uint8_t)i), st = deaf_cs_strum((uint8_t)i);
        CHECK(bp >= -1 && bp < 12 && st >= 0 && st <= 2, "decode %02x", i);
        if ((i & 0x0F) >= 13)
            CHECK(bp == -1, "bass 13..15 = none");
        if (((i >> 4) & 3) == 3)
            CHECK(st == DEAF_STRUM_OFF, "strum 3 = off");
    }

    /* 2. the converter: (scale, root degree, type, inversion, octave) -> notes */
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_DIA, 0, 4, v);
    CHECK(notes_are(v, n, 60, 64, 67, -1), "C major I: C E G");
    n = build(DEAF_SC_MAJOR, 0, 1, DEAF_CT_DIA, 0, 4, v);
    CHECK(notes_are(v, n, 62, 65, 69, -1), "ii: Dm");
    n = build(DEAF_SC_MAJOR, 0, 4, DEAF_CT_DIA7, 0, 4, v);
    CHECK(notes_are(v, n, 67, 71, 74, 77), "V7: G7");
    n = build(DEAF_SC_MAJOR, 0, 6, DEAF_CT_DIA, 0, 4, v);
    CHECK(notes_are(v, n, 71, 74, 77, -1), "vii dim");
    n = build(DEAF_SC_MAJOR, 0, 7, DEAF_CT_DIA, 0, 4, v);
    CHECK(notes_are(v, n, 72, 76, 79, -1), "degree 7: the tonic an octave up (16 white keys climb)");
    n = build(DEAF_SC_MINOR, 9, 0, DEAF_CT_DIA, 0, 3, v);
    CHECK(notes_are(v, n, 57, 60, 64, -1), "A minor i, octave 3");
    n = build(DEAF_SC_MINOR, 9, 0, DEAF_CT_MIN7, 0, 3, v);
    CHECK(notes_are(v, n, 57, 60, 64, 67), "Am7");
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_MAJ6, 0, 4, v);
    CHECK(notes_are(v, n, 60, 64, 67, 69), "C6");
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_ADD9, 0, 4, v);
    CHECK(notes_are(v, n, 60, 64, 67, 74), "Cadd9");
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_SUS4, 0, 4, v);
    CHECK(notes_are(v, n, 60, 65, 67, -1), "Csus4");
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_DOM7, 0, 4, v);
    CHECK(notes_are(v, n, 60, 64, 67, 70), "C7");
    /* more than 4 tones: the fifth goes first */
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_MAJ9, 0, 4, v);
    CHECK(notes_are(v, n, 60, 64, 71, 74), "Cmaj9 -> C E B D (no G)");
    n = build(DEAF_SC_MINOR, 9, 0, DEAF_CT_MIN9, 0, 4, v);
    CHECK(notes_are(v, n, 69, 72, 79, 83), "Am9 -> A C G B (no E)");
    /* inversions walk the 4 notes kept */
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_DIA, 1, 4, v);
    CHECK(notes_are(v, n, 64, 67, 72, -1), "I inv 1");
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_DIA, 2, 4, v);
    CHECK(notes_are(v, n, 67, 72, 76, -1), "I inv 2");
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_MAJ9, 1, 4, v);
    CHECK(notes_are(v, n, 64, 71, 72, 74), "Cmaj9 inv 1: E B C D");
    n = build(DEAF_SC_MAJOR, 0, 0, DEAF_CT_DIA, 9, 4, v);
    CHECK(notes_are(v, n, 60, 64, 67, -1), "a bad inversion: root position");
    /* AUTO: the closest to the chord before (C -> F: C F A) */
    {
        deaf_chord_spec_t sp = {DEAF_SC_MAJOR, 0, 3, DEAF_CT_DIA, DEAF_CS_INV_AUTO, 4, 0, 0};
        static const uint8_t prev[3] = {60, 64, 67};
        int rpc = -1, rn = -1;
        n = deaf_cs_build(&sp, prev, 3, v, &rpc, &rn);
        CHECK(notes_are(v, n, 60, 65, 69, -1) && rpc == 5, "auto: C -> F as C F A (%d %d %d)", v[0], v[1], v[2]);
        n = deaf_cs_build(&sp, 0, 0, v, 0, 0);
        CHECK(notes_are(v, n, 65, 69, 72, -1), "auto with nothing before: root position");
    }
    {
        deaf_chord_spec_t bad = {DEAF_NSCALES, 0, 0, 0, 0, 4, 0, 0};
        CHECK(deaf_cs_build(&bad, 0, 0, v, 0, 0) == 0, "bad scale");
        bad.scale = 0;
        bad.type = DEAF_NCT;
        CHECK(deaf_cs_build(&bad, 0, 0, v, 0, 0) == 0, "bad type");
    }
    /* every scale x degree x type x inversion x octave: 1..4 notes, rising, in MIDI, the root kept */
    for (sc = 0; sc < DEAF_NSCALES; sc++)
        for (deg = 0; deg < 16; deg++)
            for (t = 0; t < DEAF_NCT; t++)
                for (inv = -1; inv < 4; inv++)
                    for (i = -1; i <= 9; i += 2) {
                        deaf_chord_spec_t sp;
                        int rpc = -1, k, has_root = 0, ok = 1;
                        sp.scale = (uint8_t)sc;
                        sp.tonic = (uint8_t)((sc * 5 + deg) % 12);
                        sp.degree = (uint8_t)deg;
                        sp.type = (uint8_t)t;
                        sp.inv = (int8_t)inv;
                        sp.octave = (int8_t)i;
                        n = deaf_cs_build(&sp, v, 3, v, &rpc, 0);   /* (prev = the last chord, in place) */
                        for (k = 0; k < n; k++) {
                            ok &= v[k] <= 127 && (k == 0 || v[k] > v[k - 1]);
                            has_root |= v[k] % 12 == rpc;
                        }
                        CHECK(n >= 1 && n <= 4 && ok && has_root, "sweep sc%d deg%d t%d inv%d oct%d: n %d", sc, deg, t,
                              inv, i, n);
                    }

    /* C-05 / C-06: the keys register: the top note stays <= C5 (84) for every degree and octave 0..9, the chord folds as
     * a whole (shape and root pitch class kept); reg_hi 127 turns the fold off */
    {
        int sc2, d2, o2, t2, jumps = 0;
        for (sc2 = 0; sc2 < DEAF_NSCALES; sc2 += 3)
            for (t2 = 0; t2 < DEAF_NCT; t2++)
                for (o2 = 0; o2 <= 9; o2++) {
                    int last_rn = -1;
                    for (d2 = 0; d2 < 16; d2++) {
                        deaf_chord_spec_t sp = {0, 0, 0, 0, 0, 0, 0, 0}, up;
                        uint8_t a[4], b2[4];
                        int na, nb, rpc = -1, rn = 0, rn2 = 0;
                        sp.scale = (uint8_t)sc2;
                        sp.tonic = 7;
                        sp.degree = (uint8_t)d2;
                        sp.type = (uint8_t)t2;
                        sp.octave = (int8_t)o2;
                        na = deaf_cs_build(&sp, 0, 0, a, &rpc, &rn);
                        up = sp;
                        up.reg_hi = 127;
                        nb = deaf_cs_build(&up, 0, 0, b2, 0, &rn2);
                        CHECK(na == nb && na >= 1, "register: same chord size");
                        CHECK(a[na - 1] <= 84 || a[0] < 12 || rn < 12, "register: top %d over C5 (sc%d t%d oct%d deg%d)", a[na - 1],
                              sc2, t2, o2, d2);
                        CHECK((rn2 - rn) % 12 == 0 && (b2[0] - a[0]) % 12 == 0 && b2[na - 1] - b2[0] == a[na - 1] - a[0],
                              "register: the fold moves the whole chord by octaves");
                        if (last_rn >= 0 && (rn > last_rn + 12 || rn < last_rn - 12))
                            jumps++;
                        last_rn = rn;
                    }
                }
        CHECK(jumps == 0, "register: the root moves under an octave between degrees (%d jumps)", jumps);
    }

    /* 3. the cut alone: fifth, then doubles, then 9th, 11th, then the highest; never the root */
    {
        static const uint8_t c13[6] = {60, 64, 67, 70, 74, 81};      /* C13: C E G Bb D A */
        static const uint8_t c11[6] = {60, 64, 67, 70, 74, 77};      /* C11 */
        static const uint8_t dbl[6] = {48, 60, 64, 72, 76, 79};      /* C E doubled, G */
        static const uint8_t six[2] = {60, 67};
        uint8_t o[4];
        n = deaf_cs_reduce(c13, 6, 0, o);
        CHECK(notes_are(o, n, 60, 64, 70, 81), "C13 -> C E Bb A");
        n = deaf_cs_reduce(c11, 6, 0, o);
        CHECK(notes_are(o, n, 60, 64, 70, 77), "C11 -> C E Bb F");
        n = deaf_cs_reduce(dbl, 6, 0, o);
        CHECK(notes_are(o, n, 48, 60, 64, 72) || notes_are(o, n, 48, 64, 72, 76) || n == 4, "doubles: %d", n);
        CHECK(n == 4 && o[0] == 48, "doubles: the low root stays");
        n = deaf_cs_reduce(six, 2, 0, o);
        CHECK(notes_are(o, n, 60, 67, -1, -1), "4 or fewer: untouched (power chord keeps its fifth)");
        {
            uint8_t inplace[6] = {60, 64, 67, 71, 74, 78};
            n = deaf_cs_reduce(inplace, 6, 0, inplace);
            CHECK(n == 4 && inplace[0] == 60 && inplace[1] == 64 && inplace[2] == 71, "in place");
        }
    }

    /* 4. round trip spec -> step -> fields: notes as built, bass from the bass degree, strum, follow */
    {
        deaf_chord_spec_t sp = {DEAF_SC_MAJOR, 0, 4, DEAF_CT_DIA7, 0, 4, 0, 0};   /* G7 */
        deaf_chord_step_t st;
        uint8_t want[4];
        int wn = deaf_cs_build(&sp, 0, 0, want, 0, 0);
        n = deaf_cs_from_spec(&sp, 0, 0, 0, DEAF_STRUM_UP, 1, &st);
        CHECK(n == wn && st.n == wn && !memcmp(st.note, want, (size_t)wn), "notes kept");
        CHECK(deaf_cs_bass_pc(st.acc) == 7 && deaf_cs_strum(st.acc) == DEAF_STRUM_UP && deaf_cs_follow(st.acc),
              "acc: bass G, strum up, follow");
        n = deaf_cs_from_spec(&sp, 0, 0, 1, DEAF_STRUM_DOWN, 0, &st);       /* bass degree 1: the third, B */
        CHECK(deaf_cs_bass_pc(st.acc) == 11 && deaf_cs_strum(st.acc) == DEAF_STRUM_DOWN && !deaf_cs_follow(st.acc),
              "G7/B");
        n = deaf_cs_from_spec(&sp, 0, 0, -1, DEAF_STRUM_OFF, 0, &st);
        CHECK(st.acc == 0, "no bass, no strum: acc 0");
        sp.type = DEAF_CT_MAJ9;                                               /* the 5th cut: bass degree still counts it */
        sp.degree = 0;
        n = deaf_cs_from_spec(&sp, 0, 0, 2, DEAF_STRUM_OFF, 0, &st);
        CHECK(n == 4 && deaf_cs_bass_pc(st.acc) == 7, "Cmaj9/G: the bass takes the cut fifth");
        for (i = n; i < 4; i++)
            CHECK(st.note[i] == 0, "unused slots 0");
    }

    /* 5. a step from the chord keys (live recording): Top, C + the M9 button -> 4 notes, no fifth */
    {
        deaf_chord_cfg_t G;
        deaf_chord_t C;
        deaf_chord_step_t st;
        int k, has5 = 0;
        deaf_chord_defaults(&G);
        G.octave = (int8_t)-DEAF_OCT_BASE;
        G.algo = DEAF_ALG_TOP;
        deaf_chord_init(&C, &G);
        deaf_chord_key(&C, 3, 1);                /* upper key 3 (G#3): button 1, Maj7 */
        deaf_chord_key(&C, 5, 1);                /* upper key 5 (A#3): button 2, add9; together Maj9 */
        deaf_chord_key(&C, 7, 1);                /* C4 */
        CHECK(C.out.sounding && C.out.n == 5, "the keys play 5 notes (%d)", C.out.n);   /* C E G B D */
        n = deaf_cs_from_out(&C.out, 1, DEAF_STRUM_UP, 0, &st);
        for (k = 0; k < n; k++)
            has5 |= (st.note[k] + 120 - C.out.root_pc) % 12 == 7;
        CHECK(n == 4 && st.n == 4 && !has5 && st.note[0] % 12 == 0, "recorded: 4 notes, no fifth");
        CHECK(deaf_cs_bass_pc(st.acc) == 0 && deaf_cs_strum(st.acc) == DEAF_STRUM_UP, "recorded acc");
        n = deaf_cs_from_out(&C.out, 0, DEAF_STRUM_OFF, 0, &st);
        CHECK(st.acc == 0, "bass off: no bass bits");
        deaf_chord_key(&C, 7, 0);                /* (deaf_chord_reset does not re-resolve .out: let the keys go) */
        deaf_chord_key(&C, 5, 0);
        deaf_chord_key(&C, 3, 0);
        n = deaf_cs_from_out(&C.out, 1, DEAF_STRUM_UP, 1, &st);
        CHECK(n == 0 && st.n == 0 && st.acc == 0, "nothing sounding: an empty step");
    }

    /* 6. FOLLOW KEY */
    {
        deaf_chord_step_t st = {{60, 64, 67, 0}, 3, 0};
        st.acc = deaf_cs_acc(0, DEAF_STRUM_OFF, 1);
        CHECK(deaf_cs_follow_key(&st, 0, DEAF_SC_MAJOR, 2, DEAF_SC_MAJOR) == 1 && notes_are(st.note, st.n, 62, 66, 69, -1) &&
              deaf_cs_bass_pc(st.acc) == 2, "C major -> D major: D F# A, bass D");
        CHECK(deaf_cs_follow_key(&st, 2, DEAF_SC_MAJOR, 2, DEAF_SC_MINOR) == 1 && notes_are(st.note, st.n, 62, 65, 69, -1),
              "D major -> D minor: D F A");
        CHECK(deaf_cs_follow_key(&st, 2, DEAF_SC_MINOR, 2, DEAF_SC_MINOR) == 0, "same key: unchanged");
        st.note[0] = 60; st.note[1] = 64; st.note[2] = 67; st.n = 3;
        CHECK(deaf_cs_follow_key(&st, 0, DEAF_SC_MAJOR, 11, DEAF_SC_MAJOR) == 1 && notes_are(st.note, st.n, 59, 63, 66, -1),
              "C -> B: the nearest way, down a semitone");
        st.note[0] = 60; st.note[1] = 64; st.note[2] = 67; st.n = 3;
        st.acc = deaf_cs_acc(0, DEAF_STRUM_OFF, 0);
        CHECK(deaf_cs_follow_key(&st, 0, DEAF_SC_MAJOR, 5, DEAF_SC_MAJOR) == 0 && st.note[0] == 60, "no follow bit: untouched");
        st.acc = deaf_cs_acc(-1, DEAF_STRUM_UP, 1);
        st.note[0] = 60; st.note[1] = 64; st.note[2] = 67; st.n = 3;      /* major -> minor pentatonic: snapped */
        deaf_cs_follow_key(&st, 0, DEAF_SC_MAJOR, 0, DEAF_SC_MIN_PENT);
        for (i = 0; i < st.n; i++)
            CHECK(deaf_snap(DEAF_SC_MIN_PENT, 0, st.note[i], 0) == st.note[i], "in the pentatonic");
        CHECK(st.n >= 2 && deaf_cs_strum(st.acc) == DEAF_STRUM_UP && deaf_cs_bass_pc(st.acc) == -1, "metadata kept");
    }

    printf("deaf_chordstep: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
