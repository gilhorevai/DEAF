/* SPDX-License-Identifier: GPL-3.0-only
 * CoralFlower: tests of deaf_theory.c (scales, spelling, numerals, chord names, labels, voicing).
 * DEAF port: from CoralFlower 8.0.2 by FicusFicusov (cf_theory_test.c), a fork of ChoralRoot FM-1 by Quixotic7, both
 * GPL-3.0-only. Code unchanged except the cf_ / CF_ / cfc_ prefixes, renamed deaf_ / DEAF_ / deafc_ so the
 * symbols cannot meet Felucca's in its single-unit build. DEAF is GPL-3.0-only.
 *   cc -std=c99 -Wall -Wextra -Ifirmware/src -o build/deaf_theory_test tests/deaf_theory_test.c firmware/src/deaf_theory.c
 */
#include <stdio.h>
#include <string.h>
#include "deaf_theory.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

static void expect_name(int root, uint32_t mask, int bass, int tonic, int scale, const char *want)
{
    deaf_spell_t sp;
    char out[16];
    deaf_key_spell(tonic, scale, &sp);
    deaf_chord_name(root, mask, bass, &sp, out);
    CHECK(!strcmp(out, want), "name: got '%s' want '%s'", out, want);
}

static uint32_t mk(int type, uint16_t add)
{
    deaf_form_t f = {0, 0, 0, 0};
    f.type = (uint8_t)type;
    f.add = add;
    return deaf_form_mask(&f);
}

int main(void)
{
    deaf_spell_t sp;
    char b[16];
    uint8_t v[12];
    int i;

    /* scales */
    CHECK(deaf_scale_size(DEAF_SC_MAJOR) == 7, "major size");
    CHECK(deaf_scale_size(DEAF_SC_MIN_PENT) == 5, "pent size");
    CHECK(deaf_scale_size(DEAF_SC_CHROMATIC) == 12, "chromatic size");
    CHECK(deaf_scale_step(DEAF_SC_MAJOR, 7) == 12, "octave");
    CHECK(deaf_scale_step(DEAF_SC_MAJOR, -1) == -1, "below the tonic: the 7th an octave down (got %d)",
          deaf_scale_step(DEAF_SC_MAJOR, -1));
    CHECK(deaf_scale_step(DEAF_SC_MAJOR, -4) == -7, "F below C (got %d)", deaf_scale_step(DEAF_SC_MAJOR, -4));
    CHECK(deaf_scale_index(DEAF_SC_MAJOR, 4) == 2, "E is the third degree");
    CHECK(deaf_scale_index(DEAF_SC_MAJOR, 1) == -1, "C# not in C major");
    CHECK(deaf_snap(DEAF_SC_MAJOR, 0, 61, 1) == 62, "C# snaps up to D on a tie");
    CHECK(deaf_snap(DEAF_SC_MAJOR, 0, 61, 0) == 60, "C# snaps down to C on a tie");
    CHECK(deaf_snap(DEAF_SC_MAJOR, 4, 60, 1) == 61, "C in E major goes up to C#");
    CHECK(deaf_snap(DEAF_SC_MAJOR, 4, 70, 0) == 69, "A# in E major goes down to A");
    CHECK(deaf_snap(DEAF_SC_MIN_PENT, 9, 62, 1) == 62, "D is in A minor pentatonic");
    for (i = 0; i < DEAF_NSCALES; i++)
        CHECK(DEAF_SCALES[i].mask & 1u, "scale %d holds its tonic", i);

    /* spelling */
    deaf_key_spell(4, DEAF_SC_MAJOR, &sp);
    deaf_pc_name(3, &sp, b);
    CHECK(!strcmp(b, "D#"), "E major spells D# (got %s)", b);
    deaf_key_spell(10, DEAF_SC_MAJOR, &sp);
    deaf_pc_name(3, &sp, b);
    CHECK(!strcmp(b, "Eb"), "Bb major spells Eb (got %s)", b);
    deaf_pc_name(10, &sp, b);
    CHECK(!strcmp(b, "Bb"), "Bb major's tonic (got %s)", b);
    deaf_key_spell(6, DEAF_SC_MAJOR, &sp);
    deaf_pc_name(5, &sp, b);
    CHECK(!strcmp(b, "E#"), "F# major spells E# (got %s)", b);
    deaf_key_spell(2, DEAF_SC_MINOR, &sp);
    deaf_pc_name(10, &sp, b);
    CHECK(!strcmp(b, "Bb"), "D minor spells Bb (got %s)", b);
    deaf_key_spell(0, DEAF_SC_MAJOR, &sp);
    deaf_pc_name(1, &sp, b);
    CHECK(!strcmp(b, "C#"), "C major's chromatic C# (got %s)", b);
    deaf_key_spell(5, DEAF_SC_MAJOR, &sp);
    deaf_pc_name(10, &sp, b);
    CHECK(!strcmp(b, "Bb"), "F major spells Bb (got %s)", b);
    deaf_key_spell(1, DEAF_SC_MAJOR, &sp);
    deaf_pc_name(1, &sp, b);
    CHECK(!strcmp(b, "Db"), "pc 1 major is Db major (got %s)", b);
    deaf_key_spell(8, DEAF_SC_MINOR, &sp);
    deaf_pc_name(8, &sp, b);
    CHECK(!strcmp(b, "G#"), "pc 8 minor is G# minor (got %s)", b);
    deaf_key_spell(0, DEAF_SC_DORIAN, &sp);
    deaf_pc_name(3, &sp, b);
    CHECK(!strcmp(b, "Eb"), "C Dorian spells Eb (got %s)", b);

    /* numerals */
    deaf_numeral(DEAF_SC_MAJOR, 0, 2, b);
    CHECK(!strcmp(b, "ii"), "D in C major is ii (got %s)", b);
    deaf_numeral(DEAF_SC_MAJOR, 0, 11, b);
    CHECK(!strcmp(b, "vii\xB0"), "B in C major is vii-dim (got %s)", b);
    deaf_numeral(DEAF_SC_MAJOR, 0, 10, b);
    CHECK(!strcmp(b, "bVII"), "Bb in C major is bVII (got %s)", b);
    deaf_numeral(DEAF_SC_MINOR, 9, 0, b);
    CHECK(!strcmp(b, "III"), "C in A minor is III (got %s)", b);
    deaf_numeral(DEAF_SC_MINOR, 9, 4, b);
    CHECK(!strcmp(b, "v"), "E in A minor is v (got %s)", b);
    deaf_numeral(DEAF_SC_HARM_MINOR, 9, 4, b);
    CHECK(!strcmp(b, "V"), "E in A harmonic minor is V (got %s)", b);

    /* chord names */
    expect_name(0, mk(DEAF_T_MAJ, 0), -1, 0, 0, "C");
    expect_name(0, mk(DEAF_T_MIN, DEAF_A_b7), -1, 0, 0, "Cm7");
    expect_name(0, mk(DEAF_T_MAJ, DEAF_A_7 | DEAF_A_9), -1, 0, 0, "Cmaj9");
    expect_name(9, mk(DEAF_T_MIN, DEAF_A_b7 | DEAF_A_9), -1, 0, 0, "Am9");
    expect_name(0, mk(DEAF_T_MAJ, DEAF_A_6 | DEAF_A_9), -1, 0, 0, "C6/9");
    expect_name(0, mk(DEAF_T_MAJ, DEAF_A_9), -1, 0, 0, "Cadd9");
    expect_name(0, mk(DEAF_T_MIN, DEAF_A_9), -1, 0, 0, "Cmadd9");
    expect_name(0, mk(DEAF_T_SUS4, 0), -1, 0, 0, "Csus4");
    expect_name(0, mk(DEAF_T_SUS4, DEAF_A_b7), -1, 0, 0, "C7sus4");
    expect_name(11, mk(DEAF_T_DIM, DEAF_A_b7), -1, 0, 0, "Bm7b5");
    expect_name(11, mk(DEAF_T_DIM, 0), -1, 0, 0, "Bdim");
    expect_name(0, mk(DEAF_T_DIM, DEAF_A_bb7), -1, 0, 0, "Cdim7");
    expect_name(0, mk(DEAF_T_MAJ, 0), 4, 0, 0, "C/E");
    expect_name(0, mk(DEAF_T_MIN, DEAF_A_7), -1, 0, 0, "Cm(maj7)");
    expect_name(0, mk(DEAF_T_POWER, 0), -1, 0, 0, "C5");
    expect_name(0, mk(DEAF_T_AUG, 0), -1, 0, 0, "Caug");
    expect_name(0, mk(DEAF_T_MAJ, DEAF_A_b7 | DEAF_A_b9), -1, 0, 0, "C7b9");
    expect_name(0, mk(DEAF_T_MAJ, DEAF_A_b7 | DEAF_A_9 | DEAF_A_13), -1, 0, 0, "C13");
    expect_name(5, mk(DEAF_T_MAJ, DEAF_A_7 | DEAF_A_s11), -1, 0, 0, "Fmaj7#11");
    expect_name(10, mk(DEAF_T_MAJ, DEAF_A_7), -1, 10, 0, "Bbmaj7");
    expect_name(3, mk(DEAF_T_MIN, 0), -1, 4, 0, "D#m");
    expect_name(0, mk(DEAF_T_MAJ, DEAF_A_4), -1, 0, 0, "Cadd4");
    expect_name(0, 1u, -1, 0, 0, "C");

    /* key-cap labels */
    {
        deaf_form_t f = {DEAF_T_MAJ, 0, 0, 0};
        char l[8];
        deaf_form_label(&f, l);
        CHECK(!strcmp(l, "M"), "label M (got %s)", l);
        f.add = DEAF_A_6;
        deaf_form_label(&f, l);
        CHECK(!strcmp(l, "M\x16"), "label M6 small (got %s)", l);
        f.add = DEAF_A_b7;
        deaf_form_label(&f, l);
        CHECK(!strcmp(l, "7"), "label 7 (got %s)", l);
        f.add = DEAF_A_7 | DEAF_A_9;
        deaf_form_label(&f, l);
        CHECK(!strcmp(l, "M7\x19"), "label maj9 (got %s)", l);
        f.type = DEAF_T_SUS4;
        f.add = DEAF_A_b7;
        deaf_form_label(&f, l);
        CHECK(!strcmp(l, "7s4"), "label 7sus4 (got %s)", l);
        f.type = DEAF_T_NONE;
        f.add = DEAF_A_9;
        deaf_form_label(&f, l);
        CHECK(!strcmp(l, "9"), "label 9 alone (got %s)", l);
    }

    /* C-01: all-caps labels: minor and major differ once lowercase folds to capitals; every name is unique */
    {
        static char names[8 * DEAF_NADDS][32], labs[8 * DEAF_NADDS][20], onames[8 * DEAF_NADDS][16], olabs[8 * DEAF_NADDS][8];
        uint32_t masks[8 * DEAF_NADDS];
        int t, a, n = 0, x, y, root;
        deaf_spell_t sk;
        deaf_form_t f = {0, 0, 0, 0};
        char s[32];
        deaf_key_spell(0, 0, &sk);
        deaf_chord_name_caps(0, mk(DEAF_T_MIN, DEAF_A_b7), -1, &sk, s);
        CHECK(!strcmp(s, "C MIN7"), "caps min7 (got %s)", s);
        deaf_chord_name_caps(0, mk(DEAF_T_MAJ, DEAF_A_7), -1, &sk, s);
        CHECK(!strcmp(s, "C MAJ7"), "caps maj7 (got %s)", s);
        deaf_chord_name_caps(0, mk(DEAF_T_MAJ, DEAF_A_b7), -1, &sk, s);
        CHECK(!strcmp(s, "C7"), "caps dom7 (got %s)", s);
        deaf_chord_name_caps(0, mk(DEAF_T_MIN, 0), -1, &sk, s);
        CHECK(!strcmp(s, "C MIN"), "caps minor (got %s)", s);
        deaf_chord_name_caps(0, mk(DEAF_T_MAJ, 0), 7, &sk, s);
        CHECK(!strcmp(s, "C MAJ/G") || !strcmp(s, "C/G"), "caps slash bass (got %s)", s);
        deaf_chord_name_caps(0, mk(DEAF_T_MIN, DEAF_A_7), -1, &sk, s);
        CHECK(!strcmp(s, "C MIN(MAJ7)"), "caps min(maj7) (got %s)", s);
        deaf_chord_name_caps(0, mk(DEAF_T_DIM, DEAF_A_b7), -1, &sk, s);
        CHECK(!strcmp(s, "C MIN7FLAT5"), "caps m7b5 (got %s)", s);
        for (root = 0; root < 12; root++) {
            deaf_key_spell(root, 0, &sk);
            n = 0;
            for (t = DEAF_T_NONE; t < DEAF_NTYPES; t++)
                for (a = 0; a < DEAF_NADDS; a++) {
                    uint32_t m = mk(t, DEAF_ADDS[a]);
                    int dup = 0;
                    for (x = 0; x < n; x++)
                        dup |= masks[x] == m;
                    if (dup)
                        continue;
                    masks[n] = m;
                    deaf_chord_name_caps(root, m, -1, &sk, names[n]);
                    deaf_chord_name(root, m, -1, &sk, onames[n]);
                    for (x = 0; names[n][x]; x++)
                        CHECK(!(names[n][x] >= 'a' && names[n][x] <= 'z'), "caps name has lowercase: %s", names[n]);
                    n++;
                }
            for (x = 0; x < n; x++)
                for (y = x + 1; y < n; y++)
                    CHECK(!strcmp(onames[x], onames[y]) || strcmp(names[x], names[y]) != 0,
                          "root %d: '%s' and '%s' both fold to '%s'", root, onames[x], onames[y], names[x]);
        }
        n = 0;                                    /* the key-cap labels, folded: unique per distinct mask */
        for (t = DEAF_T_NONE; t < DEAF_NTYPES; t++)
            for (a = 0; a < DEAF_NADDS; a++) {
                uint32_t m;
                int dup = 0;
                f.type = (uint8_t)t;
                f.add = DEAF_ADDS[a];
                m = deaf_form_mask(&f);
                for (x = 0; x < n; x++)
                    dup |= masks[x] == m;
                if (dup)
                    continue;
                masks[n] = m;
                deaf_form_label_caps(&f, labs[n]);
                deaf_form_label(&f, olabs[n]);
                for (x = 0; labs[n][x]; x++)
                    CHECK(!(labs[n][x] >= 'a' && labs[n][x] <= 'z') && (unsigned char)labs[n][x] >= 0x20, "caps label: %s", labs[n]);
                n++;
            }
        for (x = 0; x < n; x++)
            for (y = x + 1; y < n; y++)
                CHECK(!strcmp(olabs[x], olabs[y]) || strcmp(labs[x], labs[y]) != 0, "form labels %02x%02x%02x%02x and %02x%02x%02x%02x both fold to '%s'", olabs[x][0], olabs[x][1], olabs[x][2], olabs[x][3], olabs[y][0], olabs[y][1], olabs[y][2], olabs[y][3],
                      labs[x]);
        f.type = DEAF_T_MIN;
        f.add = DEAF_A_b7;
        deaf_form_label_caps(&f, s);
        CHECK(!strcmp(s, "MIN7"), "label caps min7 (%s)", s);
        f.type = DEAF_T_MAJ;
        f.add = DEAF_A_7;
        deaf_form_label_caps(&f, s);
        CHECK(!strcmp(s, "MAJ7"), "label caps maj7 (%s)", s);
    }

    /* voicing, auto inversion, bass degree */
    CHECK(deaf_voice(60, mk(DEAF_T_MAJ, 0), 1, v) == 3 && v[0] == 64 && v[1] == 67 && v[2] == 72, "C/E voicing");
    {
        uint8_t prev[3] = {60, 64, 67};
        int a = deaf_auto_inversion(65, mk(DEAF_T_MAJ, 0), prev, 3);
        CHECK(a == 5, "C -> F voice-leads to C F A (got %d)", a);
    }
    CHECK(deaf_bass_pc(0, mk(DEAF_T_MAJ, 0), 1) == 4, "bass degree 2 of C is E");
    CHECK(deaf_bass_pc(0, mk(DEAF_T_MAJ, DEAF_A_b7), 3) == 10, "bass degree 4 of C7 is Bb");

    /* diatonic and snapped chords */
    CHECK(deaf_diatonic_mask(DEAF_SC_MAJOR, 0, 2, 3) == mk(DEAF_T_MIN, 0), "ii in C major is minor");
    CHECK(deaf_diatonic_mask(DEAF_SC_MAJOR, 0, 7, 4) == mk(DEAF_T_MAJ, DEAF_A_b7), "V7 in C major");
    CHECK(deaf_diatonic_mask(DEAF_SC_MAJOR, 0, 11, 3) == mk(DEAF_T_DIM, 0), "vii in C major is diminished");
    CHECK(deaf_mask_snap(mk(DEAF_T_MAJ, 0), 2, DEAF_SC_MAJOR, 0) == mk(DEAF_T_MIN, 0), "D major snapped to C major: Dm");
    CHECK(deaf_mask_snap(mk(DEAF_T_MAJ, DEAF_A_7), 7, DEAF_SC_MAJOR, 0) == mk(DEAF_T_MAJ, DEAF_A_b7),
          "Gmaj7 snapped to C major: G7");
    CHECK(deaf_mask_type(mk(DEAF_T_SUS2, 0)) == DEAF_T_SUS2, "sus2 reads as sus2");
    CHECK(deaf_mask_type(mk(DEAF_T_DIM, DEAF_A_b7)) == DEAF_T_DIM, "m7b5 reads as dim");

    /* glide matching: C E G -> A C E pairs low with low; a chord that grows feeds one note twice */
    {
        uint8_t p[3] = {60, 64, 67}, q[3] = {57, 60, 64}, q4[4] = {60, 64, 67, 71}, pi[24], qj[24];
        int k = deaf_match(p, 3, q, 3, pi, qj);
        {
            int i, cc = 0, ce = 0;
            for (i = 0; i < k; i++) {
                cc |= p[pi[i]] == 60 && q[qj[i]] == 60;
                ce |= p[pi[i]] == 64 && q[qj[i]] == 64;
            }
            CHECK(cc && ce, "C -> Am: the common tones C and E stay put (k %d)", k);
        }
        k = deaf_match(p, 3, q4, 4, pi, qj);
        CHECK(k == 4 && pi[3] == 2 && qj[3] == 3 && pi[2] == 2 && qj[2] == 2, "C -> Cmaj7: G feeds G and B (k %d)", k);
        k = deaf_match(q4, 4, p, 3, pi, qj);
        CHECK(k == 4 && pi[3] == 3 && qj[3] == 2, "Cmaj7 -> C: B merges into G (k %d)", k);
    }

    printf("deaf_theory: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
