# DEAF FX: music-reactive shooting-range animations

Status: wired for the RANGE view (MENU > DISPLAY > HOME: RANGE / RANGE LOW / RANGE OFF; saved in the HOME byte, no settings layout change). The beat-grid window is not wired (see "Wiring steps left"). Host-tested only, not yet seen on the device. All art is original
(`tools/gen_deaf_fx.py`): a starburst flash, a tumbling brass case, a spark, a crosshair, a radar scope, and the zombies: shaded, "3D-looking" sprites
pre-rendered from a small clay-style model of our own (`tools/render_zombies.py`, needs numpy, output committed as `tools/zombie_frames.py`; lit from the upper
left, camera 10-36 degrees above, so a round limb reads round). Each shoots through five frames: idle (two shamble steps), hit (flinch, red spray), reel,
fall (tumbling sideways, chunks) and lying (in a pool). Hit, reel and fall hold 4 ticks (60 ms) each; the bar's wrap raises them again in reverse. Nothing is taken or traced from a game.

Previews (BUNKER, 2 bars of boom-bap at 90 BPM, kick/snare/hats + a clap, a perc and one chord change), rendered by the
real `hud_fx.c`: `docs/hud-preview/range_fx.gif`, `range_fx@2x.gif`, `beat_grid_fx.gif`, `beat_grid_fx@2x.gif`
(`python tools/preview_deaf_fx.py`).

## What reacts to what

| Event | RANGE view (FULL) | Beat grid header window (LOW) |
|---|---|---|
| KICK | muzzle flash (3 sizes by velocity, 6 ticks) + the four lane brackets and the barrel kick in/down for 3 ticks | small flash |
| SNARE | brass case ejects, arcs and tumbles (8 frames, drawn 2x), fades over the last 6 ticks | small case |
| HAT | tracer streak muzzle -> the target of that step (longer when louder) | - |
| CLAP | spark + 1..3 ricochet particles at the target hit | - |
| PERC | the same in the accent tone, the particles fall | - |
| STEP | the crosshair snaps to the target of that step (two steps per target), the step gauge advances; step 0 = a new bar: fallen targets pop back up one after another | - |
| any hit | the crosshair "fires" (red, 4 ticks); the target at the crosshair folds down (4 frames) | - |
| CHORD | radar ping on the scope, the blip at the root's clock position | - |

Velocity picks the flash size, the shell's speed, the tracer length and the number of sparks.

## Where it shows

* **RANGE**: a dedicated performance view (`hud_range_draw()`), FX default FULL.
* **Beat grid**: only a 36 x 20 px window of the header strip at (46, 3) (the empty plate between "PT1 S1" and the BPM
  well), FX default LOW. The grid's cells, playhead and the editing screens are never touched.
* Every other screen: nothing (the loop is not even asked to run).

## The FX setting

`HFX_AUTO` (default: FULL on RANGE, LOW elsewhere) / `HFX_OFF` / `HFX_LOW` / `HFX_FULL` (`hud_fx_set()`).
OFF: the ring is drained and discarded, nothing moves (RANGE stays as drawn). LOW: at most 2 effects, only KICK flash and
SNARE case; no tracers, sparks, radar, brackets. FULL: 4 effects, everything. One byte; persistence comes with the wiring
(`settings_persist.c`, a menu row "FX: AUTO / OFF / LOW / FULL").

## Design

* **Event ring** (`hud_fx.h`): 32 x 4 B slots, one writer (the sequencer/audio side: `hud_fx_push`), one reader (the UI).
  Wait-free, no lock, no allocation, no drawing, 3 stores and a release; when full the new event is dropped and counted
  (`dropped`). The audio can never be delayed by an effect.
* **Pool** (`hud_fx.c`): 4 transient effects (88 B). Priority KICK > SNARE > CLAP/PERC > HAT > CHORD: when full a new event
  replaces the oldest effect of lower priority, else is dropped (counted). Targets (8), the crosshair and the kick offset are
  tiny state bytes, not pool entries.
* **Frame-timed to the UI loop**: `hud_fx_frame(now_ms)` advances the world by whole 15 ms ticks. A stall of up to 32 ticks is
  played catch-up in one pass (drawn once); beyond that the clock resyncs. Behind (ring backlog > 12): the older non-STEP
  events are dropped and only the newest 4 play; STEP events always apply, so the playhead state never goes wrong.
* **Drawing**: dirty rectangles only. Every change marks the old and new box (merged while <= 48 x 48); each rectangle is
  painted into `cv_px` (`cv_begin(w,h)`, the static scene for that rectangle, the live effects over it, `cv_blit`), so overlaps
  are always right. A frame pushes at most `HFX_PX_BUDGET` = 6000 px (~8 ms at 12 MHz SPI); the rest waits for the next frame.
  `tests/hud_fx_render.c` checks that after every flushed frame the strips equal a full repaint (0 bad pixels).
* **Palette**: sprites are 2 bpp with 3 tone slots, mapped to the tokens at draw time (`ux.theme`, `text`, `accent`, `rec`,
  `bg`, mixes of them), so BUNKER, NIGHTSCOPE, DUSTBOWL and Felucca's palettes all work.

## Budgets (measured)

| | |
|---|---|
| Sprite flash | **1468 B** of 6144 (`HFX_SPRITE_BYTES`, generator fails the build above it) |
| Code | about 3 KB simulation + 4-5 KB drawing (thumb `-Os` estimate; shares gfx/hud helpers) |
| RAM | ring 131 B + pool 88 B + dirty list 128 B + tones/state ~100 B = **~0.45 KB** (limit 4 KB); drawing reuses `cv_px` |
| LCD per frame | 2-boom-bap run: avg 777 px, max 6808 px (the budget plus one rectangle) = ~1 ms avg, ~9 ms worst at 12 MHz |
| Rect size | every effect <= 48 x 48 (casing 17, tracer <= 48 x 48 by clip, spark 40, flash 24, scope 48) |

## Checks

```
T=$(mktemp -d)
python tools/gen_deaf_fx.py $T/deaf_fx.h
python -m ziglang cc -Wall -DHFX_NO_GFX -I$T tests/hud_fx_test.c -o $T/hud_fx_test && $T/hud_fx_test      # ring, pool, timing, behind, targets, budgets
# with gfx.c + hud.c (the generated fonts/palettes/keycaps/logo headers in $T too, as tools/build.py makes them):
python -m ziglang cc -Wall -I$T -Ifirmware/src tests/hud_fx_render.c -o $T/hud_fx_render && $T/hud_fx_render range 10 /dev/null
python tools/preview_deaf_fx.py          # the four GIFs
```

## Wiring steps left (1-3 are done for the RANGE view: seq.c pushes, ui_draw.c draws, HOME holds the setting; the grid window and step 4 are open)

1. `hud_fx_view(HFX_VIEW_RANGE / HFX_VIEW_GRID)` when a view is entered; for RANGE call `hud_range_draw()` once, then
   `hud_fx_frame(ms)` once per UI pass (main.c's ~15 ms loop). For the grid, replace `hfx_grid_paint()` by the real header
   painter so the window repaints identically (today it fills the plain plate).
2. **Sequencer hook** (the only audio-side change): where `seq.c` triggers a drum voice for a step add
   `hud_fx_push(HFX_KICK|SNARE|HAT|CLAP|PERC, velocity, step & 15)`; once per step boundary
   `hud_fx_push(HFX_STEP, 0, step & 15)`; in the chord engine on a chord change `hud_fx_push(HFX_CHORD, 0, root_pc)`.
   Call from the audio ISR or core 1 only through `hud_fx_push` (never anything else from `hud_fx.c`).
3. A RANGE entry in the view list / menu, the FX menu row and its persistence, `hud_fx_set()` at boot.
4. Optional: map more voices (toms, rim) to PERC; sound-test the timing against the real step clock.
