# SPDX-License-Identifier: GPL-3.0-only
"""The factory hip-hop kit: 16 audible, unclipped pads, a demo, and a bank the DEAF validator accepts."""
import sys, tempfile, wave
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import gen_hiphop_kit as g, ko_bank

with tempfile.TemporaryDirectory() as d:
    g.main(d)
    bad = 0
    for i in range(1, 17):
        w = wave.open(f"{d}/pad{i:02d}.wav"); x = np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float)
        pk, rms = np.abs(x).max(), np.sqrt((x ** 2).mean())
        ok = 0.5 * 32767 < pk <= 0.9 * 32767 and rms > 300 and 0.05 < len(x) / 22050 < 1.0 and abs(x.mean()) < 300
        print(f"pad{i:02d} {'ok' if ok else 'FAIL'} peak {pk:.0f} rms {rms:.0f} {len(x)/22050:.2f}s"); bad += not ok
    img = (Path(d) / "HIPHOP.kob").read_bytes()
    h = ko_bank.validate(img)
    ok = h[11] == 16 and len(img) < ko_bank.SIZE
    print("bank", "ok" if ok else "FAIL", len(img)); bad += not ok
    sys.exit(bad)
