# DEAF licensing

DEAF is free software, licensed under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). It is built on Felucca 1.8.5 by Hügelton Instruments and brings forward the sampler of PIGEON (a Felucca
1.5.1 derivative by The Shrimp Blimp and contributors). Original copyright and license notices remain intact. A few
bundled or ported parts keep their own licences; they are listed below, and their licence texts are in `LICENSES/`.

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (Felucca)

## PIGEON's sampler

The sampler code (`firmware/src/ko*.c`, `ko*.h`, `usb_sample_*.h`, `announce.c`, `pigeon_reader.c`,
`firmware/hal/ko_layout.h`, `firmware/hal/fm1_web_sample.h`, its changes across the Felucca sources, `tools/ko_bank.py`,
`tools/ko_codec_host.py`, `tools/pigeon_*.py`, and its tests in `tests/`) comes from PIGEON
(<https://github.com/TheShrimpBlimp/pigeon>), directed and maintained by The Shrimp Blimp with human contributors,
GPL-3.0-only. PIGEON's authors keep their copyrights. PIGEON's project statement: AI was used for menial coding; all
its assets, direction, conceptualization and thought are human. The boot stub (`firmware/stub/`) is from the ChoralRoot
FM-1 contributors via PIGEON, GPL-3.0-only.

DEAF does **not** use PIGEON's name or logo for itself: PIGEON's logo (by Dendy0097) and its splash art are not part
of DEAF. DEAF does not bundle PIGEON's MP3 decoder (libmad): DEAF's samples are IMA ADPCM only.

The sampler UI font is Little Character Regular by S M Astrid Bin (Disastrid), copyright May 2025, SIL OFL 1.1 (as
PIGEON uses it): `assets/fonts/LittleCharacterRegular.ttf`, `assets/fonts/LittleCharacter-OFL.txt`,
`LICENSES/LittleCharacter-OFL.txt`. The record-view geometry of the
sampler UI follows VoltViz (MIT, `LICENSES/MIT-VoltViz.txt`).

## What is GPL-3.0-only

Every file in this tree that carries an `SPDX-License-Identifier: GPL-3.0-only` header:

- the firmware: `firmware/` (app, update loader, `firmware/hal/`; not `firmware/engines/`, MIT, nor `firmware/bsp/`, MPL-2.0: below)
- the build script and tools: `build.sh`, `tools/` (not `tools/gen_waves.py`, the Hügelton Sample Pack: CC0 1.0, below)
- the web pages (installer, editor, the browser emulator `web/emu/`) and their tests: `web/` (not the Fukiai and DotGothic16 fonts, below)
- the host tests: `tests/`

Four source files are ports and keep the licence of their originals:
`firmware/src/phys_dsp.c` (DaisySP, MIT), `firmware/src/phys_symp.c` (Rings, MIT),
`firmware/src/fm6_core.c` (msfa, Apache-2.0) and `firmware/src/adpcm_dsp.c` (snes_spc, LGPL-2.1-or-later; built only
with `FELUCCA_ADPCM=1`, not by default). The firmware built with them is GPL-3.0-only as a whole.

Six engines and the code they share are under the MIT licence, not the GPL. They are
Hügelton Instruments' own work and live in their own repository, Felucca-Engines
(<https://github.com/hugelton/Felucca-Engines>), included here as the git submodule
`firmware/engines/`: the ANALOG, LOFI, TRIO, WHEEL, NOISE and PHASE engines (`eng_analog.c`,
`eng_lofi.c`, `eng_trio.c`, `eng_wheel.c`, `eng_noise.c`, `eng_phase.c`), the engine interface
(`felucca_engine.h`), the shared DSP helpers (`dsp.c`) and the generator of their tables
(`SPDX-License-Identifier: MIT`, `firmware/engines/LICENSE`, also
`LICENSES/MIT-Felucca-Engines.txt`). The firmware built with them is GPL-3.0-only as a whole.
Felucca's complete source includes that submodule: clone with `--recurse-submodules`, and
give it along with the rest when you share the source. Each release also offers
`felucca-X.Y.Z-source.tar.gz`, the whole source with the submodule's files in it (GitHub's
own source archives leave the submodule empty).

The hardware layer (the chip: clock, interrupts, guards, flash, USB, the update entry, the second core, the boot
entry and libc; and the FM-1's board code: keys, LEDs, audio, display, ADC) is felucca-bsp
(<https://github.com/hugelton/felucca-bsp>), included as the git submodule `firmware/bsp/`, under the Mozilla
Public License 2.0 (`SPDX-License-Identifier: MPL-2.0`, `firmware/bsp/LICENSE`, also
`LICENSES/MPL-2.0-felucca-bsp.txt`; its authors and origins in `firmware/bsp/NOTICE`). Felucca builds
`firmware/bsp/chip/` and `firmware/bsp/boards/fm1/` with its own code; `firmware/hal/fm1_uart.h` (GPL-3.0-only) is
Felucca's own and is used instead of the BSP's. AFTERTOUCH's key readings, `firmware/src/keytouch.{c,h}`, are
MPL-2.0 too: a port of charlesvestal's fm1-base (<https://github.com/charlesvestal/fm1-base>, `lib/sense.c`,
`lib/touch.c`, MPL-2.0). The firmware built with them is GPL-3.0-only as a whole; the MPL files stay MPL-2.0, and
their source is part of Felucca's complete source as the engines' is.

You may use, study, change and share DEAF under the GPL. If you distribute DEAF, or
firmware derived from it, you must also give your recipients its complete corresponding
source under the same licence. That includes devices that ship with modified DEAF inside.

## Inherited Hügelton Instruments work

The following foundation material remains credited to Hügelton Instruments (Leo Kuroshita):

| What | Licence | Where |
| --- | --- | --- |
| Felucca: firmware, tools, web pages, tests | GPL-3.0-only | `LICENSE` |
| The DRUM voices and kit | GPL-3.0-only | `firmware/src/drum_voice.c`, `firmware/src/eng_drum.c` |
| The Hügelton Sample Pack: Felucca's drum sounds, made by `tools/gen_waves.py`, from which the SLICE engine's BREAK is built; the script and the sounds it makes | CC0 1.0 (<https://creativecommons.org/publicdomain/zero/1.0/>) | `tools/gen_waves.py` |
| The controls picture | GPL-3.0-only | `docs/controls.jpg` |
| The Fukiai icon font (<https://github.com/hugelton/Fukiai>): the firmware's icons (rasterised at build time by `tools/gen_aa_icons.py`) and the web editor's | MIT | `web/fukiai.ttf`, `LICENSES/MIT-Fukiai.txt`, `web/FUKIAI-LICENSE.txt` |
| The ANALOG, LOFI, TRIO, WHEEL, NOISE and PHASE engines, the engine interface and the shared DSP helpers: Felucca-Engines (<https://github.com/hugelton/Felucca-Engines>) | MIT | `firmware/engines/`, `LICENSES/MIT-Felucca-Engines.txt` |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Instrument samples (Versilian Studios VSCO-2 Community Edition, VCSL): the SAMPLE sets, also the SLICE engine's PIANO (the PIANO set's middle C) | CC0 1.0 | `assets/samples-cc0/`, provenance in `ATTRIBUTION.txt` there |
| DaisySP by Electrosmith, Corp and Emilie Gillet (<https://github.com/electro-smith/DaisySP>): the PHYS engine's modal and string models and the resonator, ported to fixed point | MIT | `firmware/src/phys_dsp.c`, `LICENSES/MIT-DaisySP.txt` |
| Rings by Emilie Gillet (<https://github.com/pichenettes/eurorack>): the PHYS engine's sympathetic strings, ported to fixed point | MIT | `firmware/src/phys_symp.c`, `LICENSES/MIT-Rings.txt` |
| snes_spc 0.9.0 by Shay Green (<http://www.slack.net/~ant/>): the ADPCM engine's DSP (BRR decoding, Gaussian interpolation, ADSR and GAIN envelopes, noise, echo and FIR), ported to C one voice at a time by ugotworms; `tools/gen_adpcm.py`'s BRR decoder follows its `decode_brr`. Built only with `FELUCCA_ADPCM=1` (off by default) | LGPL-2.1-or-later | `firmware/src/adpcm_dsp.c`, `LICENSES/LGPL-2.1-snes_spc.txt` |
| msfa by Google Inc. and Pascal Gauthier, from Dexed (<https://github.com/asb2m10/dexed>): the FM6 engine's synthesis, ported to integer C (Dexed itself is GPL-3.0; only msfa is used; the FM6 factory patches are Felucca's own) | Apache-2.0 | `firmware/src/fm6_core.c`, `LICENSES/Apache-2.0-msfa.txt` |
| klattsch by Tony Gies (<https://github.com/tgies/klattsch>): design reference for the VOICE engine; no code copied. Formant data from Klatt (1980) / Hillenbrand et al. (1995) | MIT (klattsch) | credit only |
| X0X by charlesvestal (<https://github.com/charlesvestal/fm1-x0x>), a Felucca fork: the design of the browser emulator (the worklet, the device clock driven by its audio, the exports); its files credit it in their headers | GPL-3.0 | `web/emu/` |
| The second core: Melodee's by keremimo (<https://github.com/keremimo/melodee>), in felucca-bsp under MPL-2.0 by agreement, with charlesvestal's start and API (X0X, <https://github.com/charlesvestal/fm1-x0x>) | MPL-2.0 | `firmware/bsp/chip/fm1_cpu1.{h,S}`, `firmware/bsp/NOTICE` |
| The parts' split across the two cores, its measurements and hardening after Jangada by zednaked (<https://github.com/zednaked/jangada>); credited in its files | GPL-3.0 | `firmware/src/fx.c`, `tests/c1_host.h`, `tests/dualcore_test.c` |
| DotGothic16 font by The DotGothic16 Project Authors (<https://github.com/fontworks-fonts/DotGothic16>): the browser emulator's knob labels, served with its page (cut to printable ASCII; the font declares no Reserved Font Name) | SIL OFL 1.1 | `web/emu/fonts/DotGothic16-subset.woff`, `LICENSES/OFL-DotGothic16.txt` (also `web/emu/fonts/OFL.txt`) |
| JieLi AC79 SDK by JieLi Technology: three of its files go into every `.fwsc` package (below); none are in this tree | Apache-2.0 | `LICENSES/Apache-2.0.txt` |

On the device, HOME held > ABOUT opens the information screen; turning PRESETS scrolls on into
CREDITS, a short list of these authors, licences and source URLs.

## JieLi SDK files in the packages (Apache-2.0)

A `.fwsc` package made by `tools/build.py` (with `tools/fm1pkg_make.py`; this is the package the
web installer installs) holds three unmodified files from the JieLi AC79 SDK
(<https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK>, `cpu/wl82/tools/`). They are read from your SDK
checkout at build time (see BUILDING.md); no SDK files are in this tree.

| File in the package | What it is |
| --- | --- |
| `uboot.boot` | the first-stage boot loader (SPL) |
| `cfg_tool.bin` | the chip configuration block |
| `eq_cfg_hw.bin` | the default hardware EQ table |

They are licensed under the Apache License, Version 2.0 (`LICENSES/Apache-2.0.txt`), not under
the GPL, and their copyright stays with JieLi Technology. The SDK has no NOTICE file. Apache-2.0
files may be distributed together with GPL-3.0 code; Felucca itself stays GPL-3.0-only.

Every distribution of a package carries the licence texts with it: the release folder
(`tools/build.py --release`) and the site (`web/make_site.py`, next to the package in
`firmware/` and linked from the installer page).

## No vendor material

No M-VAVE material is part of Felucca. The firmware links no vendor code and contains no vendor
data, and the packages hold only Felucca and the three SDK files above. The installer's
"Return to official firmware" holds only the official V15 and V16 files' sizes and SHA-256: you select
the official firmware file you downloaded yourself, and it is checked and installed in your browser,
never uploaded or redistributed.

## Contributions

Contributions are welcome under GPL-3.0-only. Changes to the six engines and the code they
share (`firmware/engines/`) go to the Felucca-Engines repository, under the MIT licence.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments.

"M-VAVE" and "FM-1" are trademarks of their respective owners. Felucca is independent
firmware that runs on FM-1 hardware. It is not affiliated with, endorsed by or supported
by those owners.

## Radio

Felucca never enables the Bluetooth / Wi-Fi radio of the hardware.

## Little Character display font

PIGEON uses Little Character Regular by S M Astrid Bin, copyright May 2025,
under the SIL Open Font License 1.1. The unmodified font is vendored at
`assets/fonts/LittleCharacterRegular.ttf`; its original license is in
`assets/fonts/LittleCharacter-OFL.txt` and `LICENSES/LittleCharacter-OFL.txt`.
Source: https://github.com/disastrid/LittleCharacter . The firmware embeds
rasterized glyphs generated from this font.

## Browser sample encoder

The PIGEON sample GUI bundles lamejs 1.2.1, Alex Zhukov's JavaScript port of
LAME, under LGPL-3.0. Its readable runtime at `web/pigeon/vendor/lame.js` is
modified only to set the output sample rate explicitly. Original corresponding
source, attribution, and LGPL/GPL texts are shipped in that directory and with
the generated website. See [encoder provenance](web/pigeon/vendor/README.md).
This browser dependency is separate from the firmware image.

## ChoralRoot recovery and installer safeguards

PIGEON's boot stub (`firmware/stub/`), commit-marker packing, commit-last loader
ordering, staged-loader retention, and installer source-firmware classification
are adapted from [ChoralRoot FM-1](https://github.com/Quixotic7/ChoralRootFM1)
by Quixotic7 and the ChoralRoot FM-1 contributors, under GPL-3.0-only.
Reference revision: `aa5875af20e3046ee161f988c5d91d3ae66d0c74`.
Their copyright notices are retained. PIGEON uses its own KOPOOL2 flash layout;
see [recovery details](docs/PIGEON_RECOVERY.md). The linked Felucca and ChoralRoot
credits in the tools follow ChoralRoot's explicit foundation attribution.
