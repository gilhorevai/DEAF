# DEAF phase 1: PIGEON's sampler on Felucca 1.8.5 (notes for QC)

Branch `phase1-sampler`. DEAF main is Felucca 1.8.5 with DEAF's names (package `deaf.fwsc`, identity FM-1_966, splash
"DEAF"). Phase 1 brings in PIGEON's sampler (hip-hop beats: chops, two songs, arrange, choke, rolls, swing) by a
3-way merge: base Felucca 1.5.1, ours Felucca 1.8.5 + DEAF, theirs PIGEON (a fork of 1.5.1). CoralFlower chords are
phase 2; **track 4 is kept free for the CHORD track** (`SAMPLER_PARTS` 3, `MIX_PARTS` leaves T4 alone).

## What merged
- PIGEON's sampler sources (`firmware/src/ko*.c/h`, `pigeon_reader.c`, `announce.c`, `usb_sample_*.h`,
  `firmware/hal/ko_layout.h`), the bank tools (`tools/ko_bank.py`, `pigeon_library.py`, `fm1pkg_make.py`'s bank
  stub and marker), its tests, `web/ko_bank.js`, the Little Character font.
- Kept from 1.8.5: flash IDs (UC25HQ80 etc.), MIDI clock, USB, LCD, the second core, its OTA. 1.8.5's code wins
  wherever PIGEON only backported an older form (duplicates such as `seq_time`, `midi_lit` were removed).
- `tools/build.py` builds the **sampler profile by default** (`DEAF_PROFILE=felucca ./build.sh` builds plain
  Felucca): FELUCCA_KO, KO_STORAGE, SAMPLER_ONLY, KO_DUAL, KO_MAINT on; CDC, KO_SCRATCH, USB_SAMPLE off. As PIGEON
  does, the synth engines, FM6, the factory sample pack and the AA fonts are compiled out; the SAMPLE engine stays
  (the chord path for phase 2). The KO link uses `--gc-sections`.
- BSP: see `docs/DEAF-BSP.md` (one patch, to `ota.c`, applied outside the submodule).

## Decisions
- **MP3 removed** (libmad and its build, `ko_codec_host.py`, the MP3 tests `ko_storage_test.c/.py`). Banks are IMA ADPCM
  only; firmware, `tools/ko_bank.py` and `web/ko_bank.js` refuse codec 2. `ko_pcm.c` is a stub (no compressed
  songs), which also frees pool: the second PCM cache (~13.8 KB), the MP3 input (856 B) and ENG_MEM_PART
  12448 -> 4352 B x2 (~16 KB). Flash saved: libmad and its tables (~55-75 KB, PIGEON's figure). WAV -> ADPCM import
  works (`tools/ko_bank.py`, `tests/pigeon_library_test.py`).
- KO is always on in a KO build: PIGEON's KO MODE menu row / PREF_KO bit collided with 1.8.5's prefs and was removed
  (tests that toggled `MI_KO` now set `ko_states[0].on`).
- AFTERTOUCH is off in KO builds (FUN10 flags fit); the KO parameter set has a 4-byte pad in `track_t` (RSV_KO).
- Quick layers: the sampler profile offers GLO and SEQ (PIGEON's FX/PATTERNS/CHOPS/REC cards); plain Felucca keeps
  1.8.5's full layers (PIGEON had deleted 1.8.5's FX/SCL/REC layer code; ui_layer.c is 1.8.5's with PIGEON's parts
  under `FELUCCA_SAMPLER_ONLY`).
- No PIGEON name in UI strings: page "SAMPLER", menus "DEAF / ...". Credits kept in headers, CREDITS.md, LICENSING.md.
  PIGEON's logo and sprites are **not** copied. TODO (art team): DEAF's own splash/logo art.

## Known gaps
- **USB sampling (recording the computer's audio) is off**: PIGEON's EP4 OUT stream needs felucca-bsp usb.c /
  fm1_usb.h / flash-wait changes; 1.8.5 has its own `FELUCCA_UAC_OUT` to port it onto. `FELUCCA_USB_SAMPLE=1` stops
  the build with an #error. The page still exists and shows SELECT USB AUDIO OUT. Tests `usb_sample_test.c`,
  `usb_sample_flash_test.c`, `ko_usb_sample_test.c` are not in run_tests.sh.
- Track 4's MIDI channel is not stored in the KO project (phase 2, with the CHORD track).
- MP3 still named in a few comments/docs (`docs/sampler/*`, `eng_slice.c`, `ko_blend.c`); `pigeon_library.py render()`
  has a dead codec-2 path.
- Upstream drift (fails on DEAF main too; not fixed here): `sx_ready` / `sx_frame_len` are gone from 1.8.5's usb.c but
  still used by `tests/midi_uart_test.c`, `fm6_eff_test.c` and `editor_test.c`, so also by everything that includes
  editor_test.c: `robust_test.c`, `fuzz_ed/proj/smp.c` and PIGEON's new `browser_controller_test.c`.
  `tests/uac_test.c` fails on `fm1_ticks` / `UA_LO`. One fix of editor_test.c's SysEx stubs would bring back most of them.
- `tests/ko_preview_test.py` needs `build/ko-fixtures/*.kob`, which the removed MP3 test made; it is not in run_tests.sh.
- Not measured: image size, RAM and pool for the sampler profile (needs the JieLi toolchain: GitHub Actions).
  Targets: about 364 KB code with PIGEON's 500 KiB bank layout; 1.8.5 main was 521,344 B, .data+.bss 62,452 B,
  pool 326,236 B. `tests/target_budget.py` checks the disassembly on CI.

## What was tested locally (Windows, no toolchain)
- `felucca.c` (the whole unity build) type-checks with `zig cc -target riscv32 -fsyntax-only` in the sampler profile
  and in plain Felucca.
- Every C host test line of `run_tests.sh` (101) compile-checked for `x86_64-linux-musl` (they need fork/wait: not
  run here): 89 compile; the 12 that fail are the upstream drift above.
- Python: target_budget_test (23), fm1pkg_test (4), pigeon_library_test, ko_upload_test,
  fm1_rescue_flash_ids_test pass.
- Fonts were generated locally without kerning (Pillow without raqm): CI's build is the reference.

## For QC on hardware / CI
Boot and splash; record/chop/play a bank; two songs, arrange, choke, rolls; save/load; OTA update from 1.8.5-DEAF
and back (the bank must survive; a smaller layout must refuse with -17); MIDI clock in/out; USB MIDI;
track 4 untouched by the sampler.
