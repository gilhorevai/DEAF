#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DEAF factory hip-hop kit: 16 original synthesized drum hits plus a boom-bap demo loop, built as a DEAF bank.

  gen_hiphop_kit.py [OUTDIR]        default: assets/kits/hiphop
    pad01.wav .. pad16.wav          the kit, mono 16-bit 22050 Hz (pad order = pad number)
    demo.wav                        8 bars at 90 BPM from the same hits (the bank's song)
    HIPHOP.kob                      the bank: tools/ko_bank.py build, upload with `ko_bank.py upload HIPHOP.kob`

Everything is synthesized here from oscillators and noise with a fixed seed: no third-party audio, so the kit is
GPL-3.0-only with the rest of DEAF. The pads follow the usual hip-hop layout, kicks and snares on the bottom row.
"""
import struct
import sys
import wave
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ko_bank  # noqa: E402

SR = 22050
SRC = Path(__file__).resolve().parents[1]
rng = np.random.default_rng(0xDEAF)


def t(sec):
    return np.arange(int(sec * SR)) / SR


def env(x, attack=0.001, decay=0.1):
    n = len(x)
    e = np.exp(-np.arange(n) / (decay * SR))
    a = max(1, int(attack * SR))
    e[:a] *= np.linspace(0, 1, a)
    return e


def sweep(f0, f1, sec, k=30.0):
    tt = t(sec)
    f = f1 + (f0 - f1) * np.exp(-k * tt)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def noise(sec):
    return rng.uniform(-1, 1, int(sec * SR))


def highpass(x, fc):
    a = np.exp(-2 * np.pi * fc / SR)
    y = np.zeros_like(x)
    p = q = 0.0
    for i, v in enumerate(x):
        y[i] = a * (p + v - q)
        p, q = y[i], v
    return y


def lowpass(x, fc):
    a = 1 - np.exp(-2 * np.pi * fc / SR)
    y = np.zeros_like(x)
    p = 0.0
    for i, v in enumerate(x):
        p += a * (v - p)
        y[i] = p
    return y


def soft(x, drive=1.5):
    return np.tanh(x * drive)


def kick(f0=140, f1=48, sec=0.45, decay=0.18, click=0.25):
    x = sweep(f0, f1, sec, 22) * env(t(sec), 0.0005, decay)
    x += click * lowpass(noise(sec), 3000) * env(t(sec), 0.0002, 0.006)
    return soft(x, 1.8)


def sub808(sec=0.9):
    x = sweep(90, 41, sec, 12) * env(t(sec), 0.002, 0.45)
    return soft(x * 1.4, 1.6)


def snare(tone=190, decay=0.14, sec=0.35):
    tt = t(sec)
    body = np.sin(2 * np.pi * tone * tt) * np.exp(-tt / 0.05)
    n = highpass(noise(sec), 1500) * env(tt, 0.0005, decay)
    return soft(body * 0.6 + n * 0.9, 1.3)


def clap(sec=0.32):
    tt = t(sec)
    bursts = np.zeros_like(tt)
    for off in (0.0, 0.011, 0.023):
        i = int(off * SR)
        seg = highpass(noise(sec), 900)[: len(tt) - i] * np.exp(-np.arange(len(tt) - i) / (0.012 * SR))
        bursts[i:] += seg
    tail = highpass(noise(sec), 1100) * env(tt, 0.03, 0.11) * 0.55
    return soft(bursts * 0.6 + tail, 1.3)


def rim(sec=0.12):
    tt = t(sec)
    x = (np.sin(2 * np.pi * 1700 * tt) + np.sin(2 * np.pi * 480 * tt)) * np.exp(-tt / 0.012)
    return soft(x * 0.7 + highpass(noise(sec), 3000) * np.exp(-tt / 0.006) * 0.4, 1.2)


def hat(sec, decay, fc=7000):
    x = highpass(noise(sec), fc) * env(t(sec), 0.0003, decay)
    return soft(x * 1.2, 1.1)


def shaker(sec=0.2):
    return highpass(noise(sec), 5000) * env(t(sec), 0.03, 0.05)


def tom(f=110, sec=0.5):
    tt = t(sec)
    x = sweep(f * 1.6, f, sec, 16) * np.exp(-tt / 0.2)
    return soft(x + 0.15 * lowpass(noise(sec), 1500) * np.exp(-tt / 0.01), 1.4)


def conga(f=330, sec=0.3):
    tt = t(sec)
    return soft((sweep(f * 1.15, f, sec, 40) * np.exp(-tt / 0.09)) + 0.2 * highpass(noise(sec), 2000) * np.exp(-tt / 0.004), 1.3)


def cowbell(sec=0.35):
    tt = t(sec)
    sq = np.sign(np.sin(2 * np.pi * 562 * tt)) + np.sign(np.sin(2 * np.pi * 845 * tt))
    return soft(lowpass(sq, 4500) * np.exp(-tt / 0.09) * 0.5, 1.2)


def crash(sec=0.9):
    return soft(highpass(noise(sec), 4500) * env(t(sec), 0.002, 0.3) * 1.1, 1.1)


def stab(sec=0.5):
    tt = t(sec)
    x = np.zeros_like(tt)
    for f in (220.0, 261.63, 329.63, 392.0):        # an Am(add)... minor 7 stab
        x += np.sign(np.sin(2 * np.pi * f * tt)) * 0.18
    return lowpass(x, 2200) * np.exp(-tt / 0.18)


PADS = [  # pad 1..16, left to right and bottom to top: the bottom row holds the kicks and snares
    ("KICK", lambda: kick()),
    ("KICK 2", lambda: kick(180, 55, 0.35, 0.12, 0.35)),
    ("SNARE", lambda: snare()),
    ("SNARE 2", lambda: snare(230, 0.09, 0.25)),
    ("CLAP", lambda: clap()),
    ("RIM", lambda: rim()),
    ("808", lambda: sub808()),
    ("STAB", lambda: stab()),
    ("HAT", lambda: hat(0.08, 0.018)),
    ("HAT 2", lambda: hat(0.09, 0.03, 9000)),
    ("OPEN HAT", lambda: hat(0.5, 0.16, 6000)),
    ("SHAKER", lambda: shaker()),
    ("TOM", lambda: tom()),
    ("CONGA", lambda: conga()),
    ("COWBELL", lambda: cowbell()),
    ("CRASH", lambda: crash()),
]


def norm(x, peak=0.89):
    x = x - np.mean(x)
    return x * (peak / max(1e-9, np.max(np.abs(x))))


def write_wav(path, x):
    pcm = np.clip(np.round(norm(x) * 32767), -32768, 32767).astype('<i2')
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())


def demo(pads):
    """8 bars of boom-bap at 90 BPM, 16th grid, light swing."""
    bpm, bars = 90, 8
    step = 60.0 / bpm / 4
    total = int(bars * 16 * step * SR) + SR
    out = np.zeros(total)
    names = {n: p for (n, _), p in zip(PADS, pads)}
    kick_steps = {0, 7, 10}
    for bar in range(bars):
        for s in range(16):
            at = int((bar * 16 + s) * step * SR + (0.012 * SR if s % 2 else 0))
            hits = []
            if s in kick_steps or (bar % 4 == 3 and s == 14):
                hits.append(("KICK", 1.0))
            if s in (4, 12):
                hits.append(("SNARE", 0.95))
                hits.append(("CLAP", 0.45))
            if s == 15 and bar % 2:
                hits.append(("SNARE 2", 0.4))
            if s % 2 == 0:
                hits.append(("HAT", 0.45 if s % 4 else 0.6))
            if s == 14:
                hits.append(("OPEN HAT", 0.3))
            if bar % 4 == 0 and s == 0:
                hits.append(("STAB", 0.5))
            for n, g in hits:
                h = names[n] * g
                m = min(len(h), total - at)
                out[at:at + m] += h[:m]
    return soft(out / max(1e-9, np.max(np.abs(out))) * 0.9, 1.1)


def main(outdir):
    out = Path(outdir)
    out.mkdir(parents=True, exist_ok=True)
    pads = []
    for i, (name, fn) in enumerate(PADS, 1):
        x = norm(fn())
        pads.append(x)
        write_wav(out / f"pad{i:02d}.wav", x)
    write_wav(out / "demo.wav", demo(pads))
    image = ko_bank.build(out / "demo.wav", [out / f"pad{i:02d}.wav" for i in range(1, 17)], rate=11025, name="HIPHOP")
    (out / "HIPHOP.kob").write_bytes(image)
    print(f"hip-hop kit: {len(PADS)} pads, demo {len(image):,} B bank -> {out / 'HIPHOP.kob'}")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else SRC / "assets" / "kits" / "hiphop")
