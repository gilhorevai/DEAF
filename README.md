# DEAF

**DEAF** is custom firmware for the **M-VAVE FM-1**, made for hip-hop production. It plays chords the way CoralFlower does, keeps every Felucca sound and synth, has hip-hop drum kits and patterns, and wears an original retro-shooter "BUNKER" interface where zombies drop on the beat.

> **Beta.** DEAF is tested by its author on one FM-1. Flashing firmware always carries some risk: **install at your own risk**, and back up first. There is no warranty (GPL-3.0).

## What you get

- **CORAL chord mode (the home screen).** Same chord engine as CoralFlower. The top keys pick the chord type (M7, M9, s2, s4, m6, m7, m9, M, m and a HOLD button); the bottom keys are the 16 roots in your key. HOLD lights up while pressed. Strum, bass-under-chord, quantize, key, scale and glide are on the four cards. SEL opens the chord editor (type, add, inversion, bass). SELECT picks the bass sound, PRESETS the chord sound, ALGORITHM the chord algorithm.
- **Chord loop from HOME.** On a chord track's HOME, press REC and play: stopped, it counts one bar in first; playing, it starts on the next bar. Press REC again and the loop closes on the nearest bar and plays on, up to 4 bars on 1/16 steps or 8 on 1/8. PLAY (stop) closes it too. A new loop replaces the track's pattern; hold SAVE to get the old one back.
- **Chord voicings.** MENU > CHORD > VOICING: FULL plays every note of the chord, SHELL only the root, third and seventh of a seventh or larger chord.
- **Everything from Felucca**: all synth engines and presets, the sequencer, FX, projects, USB audio and MIDI.
- **Hip-hop DRUM kits and patterns** built in.
- **808s and hip-hop sounds.** 27 more, after the factory ones in each engine's list. ANALOG: 808 BASS, 808 GLIDE, 808 DIRT, 808 SHORT, BOOM BASS, REESE, DUST PAD, DUST KEYS, SOUL STR, SOUL BRASS, WEST LEAD, TRAP PLUCK. FM6: DUSTY EP, NEO EP, TRAP BELL, DARK BELL, HORN STAB, WARM PAD, SOFT MALLET, SOUL GTR. WHEEL: SOUL ORGAN, DARK ORGAN. DRUM: 808 KIT, DUST KIT, DRILL KIT, PHONK KIT, SOUL KIT. A new device starts with DUSTY EP on the chord track and 808 BASS under it.
- **Drum REPEAT.** On a DRUM track, hold ARP and a drum key and the drum plays again and again in time; or tap ARP to keep it on (tap again: off). Any of KNOB 1-4 picks the rate while it repeats, 1/4 to 1/64 with triplets. Recorded, a rate finer than the step (1/32 on 1/16 steps) becomes a ratchet of that drum alone; a triplet that does not fit the steps lands on the nearest one. ARP held alone opens the ARP page.
- **BUNKER look**: a retro war-game style interface; zombies shamble to the beat and drop as chords play. The RANGE view (MENU > DISPLAY > HOME) is the full zombie lane.
- Panel labels match the printed FM-1 (SEL, not SCL).

More: [docs/DEAF-CHORDS.md](docs/DEAF-CHORDS.md), [docs/DEAF-FX.md](docs/DEAF-FX.md).

## Install

You need a computer with Chrome or Edge (not a phone).

1. **Back up first.** Open the [Felucca web editor](https://hugelton.github.io/Felucca/webapp/editor/), connect the FM-1 by USB, and use BACKUP > Save.
2. Download `deaf.fwsc` from the [latest release](../../releases).
3. Install it with the [Felucca web installer](https://hugelton.github.io/Felucca/webapp/installer/) (the installer has the way back to the official M-VAVE firmware too), or from a command line: `python3 tools/fm1_install.py deaf.fwsc`.
4. Rescue mode: hold **OCT-** while powering on.

**Restore / go back.** To return to your old setup, put the official firmware (or Felucca) back with the installer, then use BACKUP > Restore in the web editor. DEAF keeps Felucca's save format, with a few chord settings stored in spare bytes, so older backups load.

## Build

`./build.sh` produces `build/deaf.fwsc`. See [BUILDING.md](BUILDING.md).

## Credits and licence

DEAF is GPL-3.0-only, free software with no warranty. It stands on other people's work:

- [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita / Hügelton Instruments (GPL-3.0): the base firmware, engines, drum voices and samples.
- [CoralFlower](https://github.com/FicusFicusov/CoralFlower) by FicusFicusov and [ChoralRoot](https://github.com/Quixotic7) by Quixotic7 (GPL-3.0): the chord engine and the play-screen layout.
- Everyone else is in [CREDITS.md](CREDITS.md); licences in [LICENSES/](LICENSES/) and [LICENSING.md](LICENSING.md).

DEAF is an independent project and is not affiliated with M-VAVE.

---

# Felucca

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

> **Felucca 1.x is now Legacy** and receives bug fixes as needed. **[Fune](https://github.com/hugelton/Fune)**, a small music studio for multiple platforms, is Hügelton's successor to Felucca ([web installer for the FM-1](https://hugelton.com/fune/install/)). Fune is currently not compatible with Felucca: songs, presets and plugins do not currently carry over.
>
> Before switching to Fune, save a full backup with the [web editor](https://hugelton.github.io/Felucca/webapp/editor/) (BACKUP > Save). To return to Felucca from Fune, put M-VAVE's official firmware back with their updater, then install Felucca with the [web installer](https://hugelton.github.io/Felucca/); restore the backup from the web editor (BACKUP > Restore).

Felucca is open-source custom synthesizer firmware for the **M-VAVE FM-1**.

The FM-1 is the only supported hardware target. This project does not provide, maintain, or accept requests for ports to other devices or software platforms.

## Install

**Stable release: 1.8.5.** Connect your FM-1 by USB and use the [web installer](https://hugelton.github.io/Felucca/) in Chrome or Edge. The installer offers a way back to the official V15 or V16 firmware. Back up your projects and presets before changing firmware.

**Newer FM-1 flash.** Some newer FM-1 units use UC25HQ80 flash (JEDEC ID `0xB36014`). 1.8.2 and later recognise it. On such a unit, 1.8.1 and earlier cannot start an update; see the [1.8.2 release notes](https://github.com/hugelton/Felucca/releases/tag/v1.8.2) for the way back through the official V15.

## Project resources

- [Web installer](https://hugelton.github.io/Felucca/)
- [Web editor](https://hugelton.github.io/Felucca/webapp/editor/) ([source](https://github.com/hugelton/Felucca-WebApp))
- [Try it in your browser](https://hugelton.github.io/Felucca/webapp/try/): a demo of the firmware, no FM-1 needed
- [Manual and release notes](https://github.com/hugelton/Felucca/wiki/Home)
- [Building from source](BUILDING.md)
- [Issue tracker](https://github.com/hugelton/Felucca/issues)

The firmware uses [Felucca-Engines](https://github.com/hugelton/Felucca-Engines) (MIT) for its built-in sound engines and [felucca-bsp](https://github.com/hugelton/felucca-bsp) (MPL-2.0) for the FM-1 hardware layer. Neither repository implies support for Felucca on other hardware.

## Development and support

Felucca focuses on the FM-1. Third-party modifications and ports are independent projects and are not tested or supported here. Contributions are considered at the maintainer's discretion; no development schedule or ongoing support is promised.

Earlier ports to other platforms (a desktop with SDL2, a libretro core, PortMaster, the M5Stack CoreS3) are kept for research on the [research/platforms](https://github.com/hugelton/Felucca/tree/research/platforms) branch. They come with no guarantee or support; fork the repository to use them.

Felucca is developed with the assistance of AI coding agents (code, tests, documentation, translation, maintenance). Design, features, sounds and direction are the maintainer's or the community's; no generative AI is used for music, icons or artwork. See [On AI-Assisted Development and Responsibility](https://github.com/hugelton/Felucca/discussions/166).

## Credits and licence

Felucca is free software under [GPL-3.0-only](LICENSE); the Hügelton Sample Pack is CC0 1.0. The engines and hardware layer retain their own licences. See [CREDITS.md](CREDITS.md) and [LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their respective owners. Felucca is not affiliated with, endorsed by or supported by M-VAVE.

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
