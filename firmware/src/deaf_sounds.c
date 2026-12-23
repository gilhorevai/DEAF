/* SPDX-License-Identifier: GPL-3.0-only */
/* DEAF's hip-hop sounds. ANALOG and WHEEL come from Felucca-Engines (firmware/engines, kept as it is upstream), so their
 * preset lists are written again here with DEAF's sounds after the factory ones: a stored project or user preset names a
 * sound by its number, so a list only ever grows at its end. FM6's and DRUM's own files hold theirs. Included by engines.c
 * right after the two engines, whose tables it has renamed *_FE. */

/* {WAVE, DTN, MIX, NOIS, CUT, RES, DRV, KTR}, {A D S R}, fenv, mono */
static const preset_t ANALOG_PRESETS[] = {
    {"SAW LEAD", {0, 12, 64, 0, 90, 30, 10, 64}, {4, 70, 100, 50}, 20, 1, FX(0, 10, 45, 30), PAT(4)},
    {"SOFT PAD", {0, 20, 64, 4, 60, 10, 0, 32}, {80, 90, 110, 95}, 10, 0, FX(0, 60, 20, 70), PAT(5)},
    {"SQR BASS", {1, 0, 0, 0, 50, 70, 40, 64}, {0, 60, 40, 30}, 30, 1, FX(5, 0, 10, 10), PAT(2)},
    {"PWM STR", {4, 8, 40, 0, 75, 20, 0, 48}, {60, 80, 110, 85}, 8, 0, FX(0, 50, 20, 60), PAT(5)},
    {"ACID", {0, 0, 0, 0, 50, 100, 25, 64}, {0, 55, 20, 30}, 48, 1, FX(20, 0, 45, 15), PAT(1)},
    {"SINE KEY", {3, 6, 50, 0, 127, 0, 0, 0}, {2, 80, 30, 70}, 0, 0, FX(0, 30, 25, 40), PAT(6)},
    {"RAVE", {4, 30, 64, 0, 85, 20, 30, 64}, {20, 80, 110, 60}, 10, 1, FX(30, 40, 30, 30), PAT(13)},
    {"SUB BASS", {3, 0, 0, 0, 40, 0, 20, 0}, {0, 60, 100, 20}, 0, 1, FX(0, 0, 0, 10), PAT(8)},
    {"PLUCK", {0, 8, 50, 0, 30, 40, 0, 64}, {0, 88, 0, 60}, 55, 0, FX(0, 20, 50, 30), PAT(3)},
    {"BRASS", {0, 10, 64, 0, 45, 20, 10, 64}, {35, 70, 90, 45}, 40, 0, FX(0, 20, 20, 40), PAT(6)},
    {"WIND", {0, 0, 0, 90, 30, 90, 0, 0}, {60, 90, 60, 80}, 50, 0, FX(0, 30, 30, 70), PAT(5)},
    {"STRINGS", {0, 25, 64, 0, 70, 10, 0, 32}, {70, 90, 115, 90}, 5, 0, FX(0, 60, 20, 70), PAT(5)},
#define ANALOG_NFE 12u                                /* the factory's, up to here */
    /* the 808s: a sine with a long fall and no sustain. The drive and the filter's opening give the overtones a small
     * speaker needs to show the note. One voice: notes that overlap run on, and GLIDE's bend into each other */
    {"808 BASS", {3, 0, 0, 0, 84, 0, 96, 24}, {0, 108, 0, 62}, 22, 1, FX(0, 0, 0, 0), PAT(16)},
    {"808 GLIDE", {3, 0, 0, 0, 84, 0, 96, 24}, {0, 114, 24, 66}, 18, 1, FX(0, 0, 0, 0), PAT(16)},
    {"808 DIRT", {3, 0, 0, 0, 100, 10, 127, 32}, {0, 106, 0, 58}, 20, 1, FX(92, 0, 0, 0), PAT(16)},
    {"808 SHORT", {3, 0, 0, 0, 78, 0, 84, 24}, {0, 88, 0, 44}, 34, 1, FX(0, 0, 0, 0), PAT(8)},
    {"BOOM BASS", {2, 0, 0, 3, 60, 12, 64, 40}, {1, 84, 34, 40}, 26, 1, FX(0, 0, 0, 8), PAT(2)},   /* a round, plucked bass */
    {"REESE", {0, 22, 64, 0, 46, 24, 30, 40}, {4, 80, 118, 44}, 6, 1, FX(8, 26, 0, 12), PAT(8)},
    {"DUST PAD", {2, 14, 64, 10, 54, 8, 24, 32}, {62, 92, 108, 88}, 10, 0, FX(6, 64, 14, 60), PAT(5)},
    {"DUST KEYS", {2, 7, 48, 5, 50, 12, 40, 48}, {1, 98, 18, 66}, 22, 0, FX(8, 40, 14, 34), PAT(6)},   /* chords, worn tape */
    {"SOUL STR", {0, 18, 64, 3, 48, 12, 8, 40}, {54, 88, 112, 78}, 10, 0, FX(0, 58, 12, 58), PAT(5)},
    {"SOUL BRASS", {0, 9, 64, 0, 40, 18, 28, 60}, {14, 72, 70, 40}, 38, 0, FX(6, 24, 14, 34), PAT(6)},
    {"WEST LEAD", {3, 5, 24, 0, 100, 0, 10, 32}, {10, 80, 122, 48}, 0, 1, FX(0, 20, 38, 36), PAT(4)},  /* the high whine */
    {"TRAP PLUCK", {4, 6, 40, 0, 38, 30, 0, 64}, {0, 82, 0, 66}, 48, 0, FX(0, 22, 46, 44), PAT(3)},
};
_Static_assert(NELEM(ANALOG_PRESETS_FE) == ANALOG_NFE, "Felucca-Engines' ANALOG presets changed: bring them here");

static const engine_t ENG_ANALOG = {
    .name = "ANALOG",
    .page_title = {"OSC", "FLT"},
    .edit = {
        {"WAVE", F_ENUM, 0, 6, 0, N_ANALOG_WAVE, 0},
        {"DTN", F_INT, 0, 127, 10, 0, "ct"},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 90, 0, 0},
        {"RES", F_PCT, 0, 127, 30, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"KTR", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = ANALOG_PRESETS,
    .npresets = NELEM(ANALOG_PRESETS),
    .note_on = analog_note_on,
    .render = analog_render,
    .desc = analog_desc,
    .knob = {P_E4, P_E5, P_ATK, P_REL},
    .keep = 0x03,                                      /* the filter */
};

/* {REG, SUB, BODY, TOP, PERC, CLICK, DRIVE, ROTR} */
static const preset_t WHEEL_PRESETS[] = {
    {"FULL ORGAN", {15, 0, 0, 0, 0, 30, 20, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 10, 35), PAT(5)},
    {"JAZZ PERC", {4, 0, 0, 0, 2, 50, 8, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 25), PAT(3)},
    {"GOSPEL", {6, 0, 0, 0, 1, 60, 40, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 40), PAT(6)},
    {"SOFT FLUTE", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 20, 15, 55), PAT(5)},
    {"ROCK DRIVE", {7, 0, 0, 0, 0, 70, 100, 2}, {0, 64, 127, 40}, 0, 0, FX(35, 0, 10, 25), PAT(4)},
#define WHEEL_NFE 5u
    {"SOUL ORGAN", {5, 1, 0, -3, 3, 34, 34, 1}, {2, 64, 127, 50}, 0, 0, FX(6, 18, 0, 34), PAT(6)},
    {"DARK ORGAN", {12, 2, -1, -6, 0, 6, 12, 1}, {22, 64, 127, 66}, 0, 0, FX(0, 34, 12, 62), PAT(5)},
};
_Static_assert(NELEM(WHEEL_PRESETS_FE) == WHEEL_NFE, "Felucca-Engines' WHEEL presets changed: bring them here");

static const engine_t ENG_WHEEL = {
    .name = "WHEEL",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, 15, 4, N_DRW_REG, 0},
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = WHEEL_PRESETS,
    .npresets = NELEM(WHEEL_PRESETS),
    .note_on = wheel_note_on,
    .render = wheel_render,
    .knob = {P_E0, P_E4, P_E6, P_E7},
    .block = wheel_block,
};

/* GLIDE a preset sets (a preset_t has no field for it): 0 for every other sound */
static int16_t deaf_preset_glide(const engine_t *e, uint32_t pi)
{
    if (e != &ENG_ANALOG)
        return 0;
    return pi == ANALOG_NFE + 1u ? 62 : pi == ANALOG_NFE + 10u ? 48 : 0;   /* 808 GLIDE, WEST LEAD */
}
