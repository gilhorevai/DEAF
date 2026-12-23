#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 DEAF contributors
"""Dev-only: cuts the four real boom-bap kicks of the DRUM engine (assets/kicks-cc0/*.wav) from their CC0 sources.

  tools/prep_kicks.py STARGATE_SAMPLE_PACK_DIR

The sources are Karoryfer Samples' kicks (Big Rusty Drums, Unruly Drums, Swirly Drums: CC0 1.0), as bundled in the
Stargate DAW sample pack (https://github.com/stargatedaw/stargate-sample-pack, CC0 1.0), karoryfer/kicks/. Each is
trimmed to its onset, faded out, (DAMP: pitched up 7 semitones, a 24 inch kick that sat at 40 Hz), low-passed and
resampled to 22.05 kHz, high-passed at 25 Hz, normalised to -1 dBFS and written as 16-bit mono. tools/gen_kicks.py
turns them into the firmware's table. Needs numpy and scipy (this script only; the build does not)."""
import sys
from fractions import Fraction
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.signal import butter, resample_poly, sosfilt

OUT = Path(__file__).resolve().parents[1] / "assets" / "kicks-cc0"
RATE = 22050
# name: (source file, length s, fade s, pitch shift semitones)
KICKS = {
    "CLEAN": ("kick_Polmuz_mod_20_clean.wav", 0.34, 0.08, 0),
    "BUZZ": ("kick_Polmuz_mod_20_buzz.wav", 0.34, 0.08, 0),
    "DAMP": ("kick_Szpaderski_24_dampened.wav", 0.26, 0.06, 7),
    "OLD": ("kick_marching_20_old.wav", 0.40, 0.10, 0),
}

def main(src):
    for name, (f, length, fade, st) in KICKS.items():
        x, sr = sf.read(Path(src) / "karoryfer" / "kicks" / f, dtype="float64", always_2d=True)
        x = x.mean(1)
        on = int(np.argmax(np.abs(x) > 0.03 * np.abs(x).max()))
        x = x[max(on - int(0.0005 * sr), 0):]
        ratio = 2 ** (st / 12)                                   # pitching up shortens it: read more of the source
        x = x[:int(length * ratio * sr)]
        # resample so that it plays st semitones higher at RATE: new length = len / ratio * RATE / sr
        fr = Fraction(RATE / (sr * ratio)).limit_denominator(400)
        up, down = fr.numerator, fr.denominator
        sos = butter(6, 9000, fs=sr, output="sos")
        x = resample_poly(sosfilt(sos, x), up, down)
        x = sosfilt(butter(2, 25, "high", fs=RATE, output="sos"), x)
        nf = int(fade * RATE)
        x[-nf:] *= 0.5 * (1 + np.cos(np.linspace(0, np.pi, nf)))
        x = x / np.abs(x).max() * 10 ** (-1 / 20)
        sf.write(OUT / f"{name}.wav", x, RATE, subtype="PCM_16")
        print(name, f, len(x), "samples", round(len(x) / RATE, 3), "s")

if __name__ == "__main__":
    main(sys.argv[1])
