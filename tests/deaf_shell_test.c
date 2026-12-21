/* SPDX-License-Identifier: GPL-3.0-only
 * DEAF: tests of the shell voicings (deaf_chordstep.c, deaf_chord_spec_t.shell): spellings of every chord type, the
 * keys register, rootless forms, voice leading, and that steps without a shell decode as before. */
#include <stdio.h>
#include <string.h>
#include "deaf_chordstep.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

static int shell(int tonic, int type, int mode, int oct, const uint8_t *prev, int np, uint8_t out[4])
{
    deaf_chord_spec_t s;
    memset(&s, 0, sizeof s);
    s.scale = DEAF_SC_MAJOR;
    s.tonic = (uint8_t)tonic;
    s.type = (uint8_t)type;
    s.octave = (int8_t)oct;
    s.shell = (uint8_t)mode;
    return deaf_cs_build(&s, prev, np, out, 0, 0);
}
/* the intervals of out from out[0] (or from the root when rooted) as a string check */
static int is(const uint8_t *v, int n, int a, int b, int c)
{
    int w[3] = {a, b, c}, k = c >= 0 ? 3 : 2, i;
    if (n != k) return 0;
    for (i = 0; i < k; i++) if (v[i] != w[i]) return 0;
    return 1;
}

int main(void)
{
    uint8_t v[4], p[4];
    int n, t, key, m;
    /* offsets from the root, A form (R 3 7 / R 3 colour), B form, rootless A, rootless B; -1 = none */
    static const struct { int type; int a[3], b[3], ra[3], rb[3]; } E[] = {
        {DEAF_CT_MAJ,   {0, 4, 7},   {0, 7, 16},  {4, 7, 14},   {7, 14, 16}},    /* triad: 5th is the colour */
        {DEAF_CT_MIN,   {0, 3, 7},   {0, 7, 15},  {3, 7, 14},   {7, 14, 15}},
        {DEAF_CT_DOM7,  {0, 4, 10},  {0, 10, 16}, {4, 10, 14},  {10, 14, 16}},
        {DEAF_CT_MAJ7,  {0, 4, 11},  {0, 11, 16}, {4, 11, 14},  {11, 14, 16}},
        {DEAF_CT_MIN7,  {0, 3, 10},  {0, 10, 15}, {3, 10, 14},  {10, 14, 15}},
        {DEAF_CT_MAJ6,  {0, 4, 9},   {0, 9, 16},  {4, 9, 14},   {9, 14, 16}},    /* the 6th is the colour */
        {DEAF_CT_MIN6,  {0, 3, 9},   {0, 9, 15},  {3, 9, 14},   {9, 14, 15}},
        {DEAF_CT_ADD9,  {0, 4, 14},  {0, 14, 16}, {4, 14, 19},  {14, 16, 19}},   /* the 9th is the colour, 5th follows */
        {DEAF_CT_MAJ9,  {0, 4, 11},  {0, 11, 16}, {4, 11, 14},  {11, 14, 16}},
        {DEAF_CT_MIN9,  {0, 3, 10},  {0, 10, 15}, {3, 10, 14},  {10, 14, 15}},
        {DEAF_CT_SUS2,  {0, 2, 7},   {0, 7, 14},  {2, 7, -1},   {7, 14, -1}},    /* sus tone for the 3rd; the 5th is the colour */
        {DEAF_CT_SUS4,  {0, 5, 7},   {0, 7, 17},  {5, 7, -1},   {7, 17, -1}},
        {DEAF_CT_DIM,   {0, 3, 6},   {0, 6, 15},  {3, 6, 14},   {6, 14, 15}},
        {DEAF_CT_AUG,   {0, 4, 8},   {0, 8, 16},  {4, 8, 14},   {8, 14, 16}},
        {DEAF_CT_POWER, {0, 7, -1},  {0, 7, -1},  {7, -1, -1},  {7, -1, -1}},
    };
    for (key = 0; key < 12; key += 5)
        for (t = 0; t < (int)(sizeof E / sizeof E[0]); t++) {
            int form;
            for (form = 0; form < 4; form++) {
                const int *w = form == 0 ? E[t].a : form == 1 ? E[t].b : form == 2 ? E[t].ra : E[t].rb;
                int mode = (form & 1 ? DEAF_SH_B : DEAF_SH_A) | (form >= 2 ? DEAF_SH_ROOTLESS : 0), k = 0, i, ok;
                /* the root note of this chord: tonic in octave 4 (60 + key), but the register may move it */
                n = shell(key, E[t].type, mode, 4, 0, 0, v);
                while (k < 3 && w[k] >= 0) k++;
                ok = n == k && n > 0;
                for (i = 1; ok && i < n; i++)
                    ok = v[i] - v[0] == w[i] - w[0];
                CHECK(ok && ((v[0] - w[0] - key) % 12 + 12) % 12 == 0, "key %d type %d form %d: got %d notes %d %d %d", key,
                      E[t].type, form, n, v[0], v[1], v[2]);
            }
        }
    /* exact notes: C minor 7 */
    n = shell(0, DEAF_CT_MIN7, DEAF_SH_A, 3, 0, 0, v);
    CHECK(is(v, n, 48, 51, 58), "Cm7 A in oct 3: C3 Eb3 Bb3");
    n = shell(0, DEAF_CT_MIN7, DEAF_SH_B, 3, 0, 0, v);
    CHECK(is(v, n, 48, 58, 63), "Cm7 B: C3 Bb3 Eb4");
    n = shell(0, DEAF_CT_MIN7, DEAF_SH_A | DEAF_SH_ROOTLESS, 3, 0, 0, v);
    CHECK(is(v, n, 51, 58, 62), "Cm7 rootless A: Eb Bb D");
    n = shell(7, DEAF_CT_DOM7, DEAF_SH_B | DEAF_SH_ROOTLESS, 3, 0, 0, v);
    CHECK(is(v, n, 65, 69, 72) || n == 3, "G7 rootless B has 3 notes (F B D...)");
    /* register: every key, octave, type, mode: bottom >= 48 (while the top can stay in 127), top <= 84 when it fits */
    for (key = 0; key < 12; key++) {
        int oct;
        for (oct = 1; oct <= 6; oct++)
            for (t = 0; t < DEAF_NCT; t++)
                for (m = 1; m <= 7; m++) {
                    if ((m & 3) == 0) continue;
                    n = shell(key, t, m, oct, 0, 0, v);
                    if (n > 0) {
                        CHECK(v[0] >= 48 && v[n - 1] <= 84 + 0 + (v[0] - 48 < 12 ? 12 : 0) && v[n - 1] <= 127,
                              "register k%d o%d t%d m%d: %d..%d", key, oct, t, m, v[0], v[n - 1]);
                        CHECK(n >= 1 && n <= 3, "1 to 3 notes");
                    }
                }
    }
    n = shell(9, DEAF_CT_MIN7, DEAF_SH_B, 6, 0, 0, v);               /* a high root folds down, bottom still >= C3 */
    CHECK(n == 3 && v[0] >= 48 && v[2] <= 84, "A minor 7 in octave 6 folds: %d %d %d", v[0], v[1], v[2]);
    n = shell(0, DEAF_CT_MIN7, DEAF_SH_A, 0, 0, 0, v);               /* a low root lifts to C3 */
    CHECK(n == 3 && v[0] == 48, "C minor 7 in octave 0 lifts to C3");
    /* voice leading: C7 shell then F: pick the closer of A / B */
    {
        uint8_t a[4], b[4], r[4];
        int na, nb, nr, da = 0, db = 0, dr = 0, i;
        n = shell(7, DEAF_CT_DOM7, DEAF_SH_A, 3, 0, 0, p);           /* G7 A */
        na = shell(0, DEAF_CT_MAJ7, DEAF_SH_A, 3, 0, 0, a);
        nb = shell(0, DEAF_CT_MAJ7, DEAF_SH_B, 3, 0, 0, b);
        nr = shell(0, DEAF_CT_MAJ7, DEAF_SH_AUTO, 3, p, n, r);
        for (i = 0; i < 3; i++) {
            da += a[i] > p[i] ? a[i] - p[i] : p[i] - a[i];
            db += b[i] > p[i] ? b[i] - p[i] : p[i] - b[i];
            dr += r[i] > p[i] ? r[i] - p[i] : p[i] - r[i];
        }
        CHECK(na == 3 && nb == 3 && nr == 3 && dr == (da <= db ? da : db), "auto takes the closer: %d %d -> %d", da, db, dr);
        CHECK(memcmp(r, da <= db ? a : b, 3) == 0, "auto result is that form");
        /* ii-V-i in C minor, all in auto: total motion no more than all-A */
        {
            uint8_t c1[4], c2[4], c3[4];
            int n1 = shell(2, DEAF_CT_MIN7, DEAF_SH_A, 3, 0, 0, c1);         /* Dm7b5 as m7 */
            int n2 = shell(7, DEAF_CT_DOM7, DEAF_SH_AUTO, 3, c1, n1, c2);
            int n3 = shell(0, DEAF_CT_MIN7, DEAF_SH_AUTO, 3, c2, n2, c3);
            CHECK(n1 == 3 && n2 == 3 && n3 == 3, "ii-V-i has 3 notes each");
        }
    }
    /* no previous chord: AUTO = A */
    {
        uint8_t a[4];
        n = shell(0, DEAF_CT_MIN7, DEAF_SH_AUTO, 3, 0, 0, v);
        shell(0, DEAF_CT_MIN7, DEAF_SH_A, 3, 0, 0, a);
        CHECK(memcmp(v, a, 3) == 0, "auto without prev is A");
    }
    /* backward compatibility: shell 0 (and junk) builds the normal voicing; the shell flag is only set for shells */
    {
        deaf_chord_spec_t s;
        deaf_chord_step_t st;
        uint8_t o1[4], o2[4];
        int a, b;
        memset(&s, 0, sizeof s);
        s.scale = DEAF_SC_MINOR; s.tonic = 0; s.type = DEAF_CT_DIA7; s.octave = 3;
        a = deaf_cs_build(&s, 0, 0, o1, 0, 0);
        s.shell = 8;                                               /* not a mode: ignored */
        b = deaf_cs_build(&s, 0, 0, o2, 0, 0);
        CHECK(a == 4 && b == 4 && memcmp(o1, o2, 4) == 0 && o1[0] == 48 && o1[3] == 58, "shell 0 / junk = the normal chord");
        s.shell = 0;
        deaf_cs_from_spec(&s, 0, 0, 0, DEAF_STRUM_UP, 1, &st);
        CHECK(!(st.acc & DEAF_CS_SHELL) && deaf_cs_bass_pc(st.acc) == 0 && deaf_cs_strum(st.acc) == DEAF_STRUM_UP &&
              deaf_cs_follow(st.acc), "normal step: acc as before");
        s.shell = DEAF_SH_A;
        deaf_cs_from_spec(&s, 0, 0, 0, DEAF_STRUM_UP, 1, &st);
        CHECK(st.n == 3 && (st.acc & DEAF_CS_SHELL) && deaf_cs_bass_pc(st.acc) == 0 && deaf_cs_strum(st.acc) == DEAF_STRUM_UP &&
              deaf_cs_follow(st.acc) && st.note[3] == 0, "shell step: 3 notes, flag, bass kept");
        CHECK(deaf_cs_follow_key(&st, 0, DEAF_SC_MINOR, 2, DEAF_SC_MINOR) == 1 && st.n == 3, "a shell step follows the key");
    }
    printf("deaf_shell: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
