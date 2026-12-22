# DEAF chord core

The chord core is pure logic. A track with CHRD = CORAL plays it (`firmware/src/seq.c`, `coral_key`), live, recorded and
from step entry; see "Recorded chords" and "CORAL HOME" below.

Licence: GPL-3.0-only. The chord model and theory are ported from **CoralFlower** by FicusFicusov. CoralFlower is a
fork of **ChoralRoot FM-1** by Quixotic7, and both are GPL-3.0-only.

## Files (`firmware/src/`)

| File | What it is | Origin |
|---|---|---|
| `deaf_theory.c/h` | 27 scales, snapping, spelling, chord forms and masks, chord names, voicing, auto-inversion and bass degree | CoralFlower `cf_theory.*`. Logic unchanged; only the `cf_`/`CF_` prefixes are renamed to `deaf_`/`DEAF_`. |
| `deaf_chord.c/h` | The key-to-chord model: Top/Side (+Lock) layouts, button merging, HOLD, Quantize, and the resolved chord in `deaf_chord_t.out` | CoralFlower `cf_chord.*`. Logic unchanged; prefixes renamed. |
| `deaf_strum.c/h` | STRUM UP/DOWN order and per-note start times in ticks, plus swing step lengths and starts | The order comes from CoralFlower `cfa_strum_start`; the swing comes from Felucca `swing_step_len`. |
| `deaf_bass.c/h` | The auto-bass note from the chord root and bass pitch class, with octave (−3..+3), octaver and key zone | CoralFlower `cfp_bass_calc` |
| `deaf_chordstep.c/h` | The CHORD step encoding and the spec→notes converter | New for DEAF |

All of this code is integer-only. It uses no float or double and no libc beyond `<stdint.h>`, and it does no 64-bit
division. It touches no hardware. It is safe to call from the audio ISR. The prefixes are renamed because Felucca
builds the firmware as a single unit (`felucca.c` includes every `.c` file), so names would otherwise clash.

## API in short

- **Live keys:**
  - Setup: `deaf_chord_defaults(&cfg)`, then `deaf_chord_init(&c, &cfg)`.
  - Each key: call `deaf_chord_key(&c, key 0..26 | DEAF_KEY_EXT+midi, down)`. It returns 1 when `c.out` changed.
  - `c.out` gives the notes (up to 12), `root_pc`, `root_note` and `bass_pc`, and `serial` changes with each new chord.
  - Note: `deaf_chord_reset` clears the keys but does **not** re-resolve `c.out`. Release the sounding notes yourself.
- **Names (main loop):** `deaf_key_spell`, `deaf_chord_name`, `deaf_form_label`, `deaf_numeral`.
- **Strum:**
  - `start = deaf_swing_step_start(step_len, idx, swing) + nudge`.
  - `gap = deaf_strum_gap(strum_ms, ticks_per_s)`. 0 means unset (40 ms); 1..4 ms are raised to 5 ms.
  - `deaf_strum_plan(&p, notes, n, DEAF_STRUM_UP|DOWN, octaves, start, gap, limit)` plays `p.note[i]` at `p.at[i]`.
    `limit` must be the **swung** step length, `deaf_swing_step_len(base, idx, swing)` (an odd swung step is shorter
    than `base`); the gap shrinks so the strum never spills into the next step. `deaf_strum_plan_step(...)` takes
    base, idx, swing and nudge and does both.
- **Bass:**
  - Defaults come from `deaf_bass_defaults(&b)`: zone 28..55 (E1..G3, a hip-hop bass);
    `deaf_bass_defaults_cf(&b)` gives CoralFlower's 12..96.
  - For a low key zone, set `b.lo`/`b.hi` (for example 36..47) and `b.oct`.
  - `deaf_bass_of(&c.out, &b, out)` returns 0–2 notes.

## Recorded chords (CORAL)

A chord played on the keys goes into one step whole, in Felucca's `step_t` with no format change (`seq.c` `coral_enc`,
`coral_dec`, `coral_step_bass`):

- **Notes:** at most four. `deaf_cs_reduce` (below) picks them; the root stays, and so does the degree the bass plays.
- **Bass:** `note[0]` is the note the bass doubles. How many octaves under it the bass was played (0-3) is in the order of
  the other three notes, or, in a step of fewer than four, in the free slot `note[3]` (`0x78` + the octaves).
- **Older steps:** notes in rising or falling order say nothing, so a step recorded before, or drawn by hand, has its bass
  under its lowest note as it had.
- A chord recorded over a chord takes its place. STEP REC enters the whole chord too.

## CHORD step encoding (`deaf_chordstep.c`)

CORAL uses this module's note reduction and shells. Its step format below is built and tested but not used by the sequencer.

A CHORD step reuses Felucca's `step_t`. `deaf_chord_step_t` mirrors the three fields used:

- **`note[0..3]`, `n`:** the voicing, low to high, at most 4 notes. When a chord has more than 4 tones,
  `deaf_cs_reduce` drops them in this order:
  1. the 5th;
  2. doubled pitch classes;
  3. the 9th;
  4. the 11th;
  5. then the highest tones.

  The root is never dropped. A pitch class that appears twice in an octave is collapsed before the cut.
- **`acc`:** bits 0–3 hold the bass pitch class + 1 (0 means no bass). Bits 4–5 hold the strum (0 off, 1 up, 2 down).
  Bit 6 is the follow-key flag. Bit 7 marks a shell voicing (label only). An all-zero `acc` decodes as no bass, no strum and no follow, so old
  projects with an empty track 4 are unchanged. Use `deaf_cs_acc`, `deaf_cs_bass_pc`, `deaf_cs_strum` and
  `deaf_cs_follow` to pack and read it.
- **From a spec:** `deaf_cs_from_spec(&spec, prev, n_prev, bass_degree, strum, follow, &step)` takes a spec of
  `{scale, tonic, degree, DEAF_CT_* type, inv 0..3 | DEAF_CS_INV_AUTO, octave}`. The types are:
  - DIA and DIA7: the scale's own triad and seventh;
  - maj, min, 7, sus2, sus4, 6, add9, M7, m7, m6, M9, m9, dim, aug and 5.
- **From the live keys:** `deaf_cs_from_out(&c.out, bass, strum, follow, &step)` builds a step from what the keys play.
  Live recording does not use it (see "Recorded chords").
- **Follow key:** `deaf_cs_follow_key(&step, old_tonic, old_scale, new_tonic, new_scale)` moves the step to the new
  key:
  - It transposes by the nearest interval, between −6 and +5 semitones.
  - It keeps each note's scale degree when the two scales have the same number of tones. For example, C major goes
    to C minor as C E G → C Eb G.
  - Otherwise it snaps each note to the new scale.

## Shell voicings

MENU > CHORD > VOICING SHELL plays a CORAL chord of four or more tones as its closest shell (`DEAF_SH_AUTO`, from the notes that
sound now); a triad stays as it is. Recording keeps what was played.

`deaf_chord_spec_t.shell` (0 = off, so every old spec builds as before) picks a 3-note guide-tone voicing instead of
the 4-note chord. `inv` is ignored.

- **A** is root, 3rd, 7th. **B** is root, 7th, then the 3rd an octave up (`DEAF_SH_A`, `DEAF_SH_B`).
- **No 7th in the chord:** the colour tone takes the 7th's place: the 6th, else the added 9th, else the 5th (b5 for
  dim, #5 for aug). A sus chord's sus tone stands for the 3rd. A power chord gives root + 5th (2 notes).
- **`| DEAF_SH_ROOTLESS`** leaves the root out for when the auto-bass plays it: 3rd, 7th, 9th. A triad (no 7th) gives
  3rd, 5th, 9th. A chord with no 3rd (sus, dim, aug) takes its 5th in place of the 9th, so it can have 2 notes.
- **`DEAF_SH_AUTO`** (with `prev` and `n_prev` from the caller, no globals) builds A and B and keeps the one that moves
  fewer semitones from the previous chord (pair by pair, low to high). Without `prev` it is A.
- **Register:** the lowest note is at least C3 (48); the whole shell drops an octave while its top is over `reg_hi`
  (default C5 = 84), as long as the bottom stays at or over C3.
- **Step:** the step stores the 3 notes (`n = 3`), so decoding is unchanged. `acc` bit 7 (`DEAF_CS_SHELL`) is set by
  `deaf_cs_from_spec` as a label only; steps from before have it 0.

C minor ii-V-i in shells, octave 3, `DEAF_SH_AUTO` (the V uses harmonic minor, so it is G7):

| chord | form | notes (MIDI) |
|---|---|---|
| ii-7 (Dm7b5) | A | 50 53 60 (D F C) |
| V7 (G7) | A | 55 59 65 (G B F) |
| i7 (Cm7) | B | 48 58 63 (C Bb Eb) |

## Worked example: a hip-hop loop (C minor, DIA7 chords, octave 3)

`deaf_cs_build` with scale MINOR, tonic C, type DIA7, inversion 0, octave 3, degrees 0, 3, 6, 2:

| chord | notes (MIDI) | caps name (`deaf_chord_name_caps`) |
|---|---|---|
| i7 | 48 51 55 58 (C Eb G Bb) | C MIN7 |
| iv7 | 53 56 60 63 (F Ab C Eb) | F MIN7 |
| VII7 | 58 62 65 68 (Bb D F Ab) | BB7 |
| III maj7 | 51 55 58 62 (Eb G Bb D) | EB MAJ7 |

With the default bass zone 28..55 the bass plays C2, F2, Bb2, Eb2 (36, 41, 46, 39). The voicing register
(`reg_hi`, default C5 = 84) folds a whole chord down an octave when its top note would pass C5.

## Labels for an all-caps font

`deaf_chord_name` / `deaf_form_label` keep the CoralFlower names ("Cm7", "M7"); on a font where lowercase folds to
capitals "m7" and "M7" would read the same. Use `deaf_chord_name_caps` ("C MIN7", "C MAJ7", "C7") and
`deaf_form_label_caps` ("MIN7", "MAJ7") there.

## Tests

```
sh tests/run_deaf_chord_tests.sh                               # cc
CC="python -m ziglang cc" sh tests/run_deaf_chord_tests.sh     # no C compiler: pip install ziglang
```

`tests/run_tests.sh` runs this script too.

| Test | What it checks |
|---|---|
| `deaf_theory_test`, `deaf_chord_test` | CoralFlower's own tests, with the names renamed |
| `deaf_strum_test` | Order, octaves, gaps, the limit, and swing equal to Felucca's formula |
| `deaf_bass_test` | Results equal CoralFlower's `cfp_bass_calc` for every root, pitch class, octave and octaver; zones |
| `deaf_shell_test` | Shell spellings of every type in several keys, rootless forms, register bounds, voice-led A/B pick, old specs and steps unchanged |
| `coral_mode_test`, `coral_rec_test` | CORAL on the real keyboard, sequencer and UI code: live chords, and chords recorded and played back with their bass (run by `tests/run_tests.sh`) |
| `deaf_chordstep_test` | `acc` round trip, the converter across every scale, degree, type, inversion and octave, the cut, live steps, follow key |

Every test runs a second time under UBSan when the compiler supports it.

## MENU > CHORD (settings)

Three saved settings on their own MENU tab (the last tab, CHORD): **STRUM** (the gap between a strum's notes: 20, 30, 40, 60, 80
or 120 ms; default 40), **BASS OCT** (the +OCT bass note's octave, -3..+3; default 0) and **VOICING** (FULL or SHELL; `chord_cfg_c`
bit 6). They apply to the live CORAL keys and to
recorded chords on playback (VOIC STRU / STRD / +OCT). Stored in `favorites.factory[13][30..31]` (bytes no engine uses; the saved
record keeps its size and version), 0 = the old behaviour, so an older save reads exactly as before and an unknown code reads as
the default. The editor's MENU_DESC does not list them (device only).

## CORAL HOME (CoralFlower's play screen)

A track with CHRD = CORAL shows CoralFlower's screen on HOME: the chord and its numeral, the chord-button pills, the
root cells, and the cards QUANTIZE / KEY / SCALE / GLIDE. ALGORITHM turns the chord algorithm there (Top+Lock, Top,
Side+Lock, Side); on every other page it still picks the track. SEL (the button Felucca calls SCL) opens the chord
editor: press a chord button's key, then KNOB 1-4 = TYPE / ADD / INV / BASS (saved in factory[13][4..25] and
[12][4..17]). PRESETS = the chord sound, SELECT = the bass sound (the bass note plays on track 2, or track 1 when the
chords are on track 2), tempo = GLO + SELECT. OCT-/OCT+ move the chords. A recorded chord's bass note plays on the
bass track too. The first start sets track 1 to CORAL with bass and applies BUNKER (chord_cfg_c bits 4 and 5); with
nothing saved to restore, track 1 gets DUSTY EP and track 2 the 808 BASS. A CORAL track plays its chords in POLY whatever the
sound's VOICE is. The knobs here and in the chord editor save the settings once they are left alone; KEY and SCALE belong to
the project.

## Chord loop (`firmware/src/loop.c`)

On a chord track's HOME, press REC and play: stopped, it counts one bar in first; playing, it starts on the next bar. Press REC again and the loop closes on the nearest bar and plays on, up to 4 bars on 1/16 steps or 8 on 1/8. PLAY (stop) closes it too. A new loop replaces the track's pattern; hold SAVE to get the old one back.

REC before a bar line records on up to it; just after one, what came since is dropped and the loop goes on as if it had wrapped there.
REC while it waits cancels it. A chord played just before the start goes into step 1. A song playing refuses it. Overdubbing stays on the
SEQ pages. `tests/loop_test.c` runs it on the real sequencer and UI code.

The scene behind the CORAL HOME is CoralFlower's own flower (firmware/src/dflora/, from CoralFlower's firmware/src/flora/,
GPL-3.0-only; its plant anatomy follows PlantStudio by Paul D. Fernhout and Cynthia F. Kurtz, as CoralFlower's
LICENSING.md says). A plant for the Top algorithms, a coral for the Side ones; the chord grows it, its notes light the
branches, the sound's loudness opens it. 120 x 61 px doubled; 20 KB of the pool.
