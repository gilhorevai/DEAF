#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 DEAF contributors
"""Animated previews of the RANGE FX: builds tests/hud_fx_render.c (the REAL firmware/src/hud_fx.c + gfx.c + hud.c on a
fake LCD, `python -m ziglang cc`), feeds it a 2-bar boom-bap at 90 BPM (kick / snare / hats, one clap, one perc, one
chord change) through the event ring, and assembles the frames into GIFs (30 ms per frame = every second UI tick):
  docs/hud-preview/range_fx.gif, range_fx@2x.gif      the RANGE view
  docs/hud-preview/beat_grid_fx.gif, beat_grid_fx@2x.gif   the beat grid: the C-rendered header window over the
                                                       grid mock-up, whose playhead steps with the beat
Usage: preview_deaf_fx.py [out dir] [--pal BUNKER]"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))
from PIL import Image  # noqa: E402

import gen_ui_palettes as gp  # noqa: E402
import preview_deaf_hud as pv  # noqa: E402

GRID_WIN = (46, 3, 36, 20)
EVERY = 2          # one GIF frame per EVERY UI ticks (15 ms)


def build(tmp):
    gen = Path(tmp)
    for script, out in (("gen_deaf_fonts.py", "ui_fonts.h"), ("gen_aa_keycaps.py", "ui_keycaps.h"),
                        ("gen_ui_palettes.py", "ui_palettes.h"), ("gen_deaf_logo.py", "deaf_logo.h"),
                        ("gen_deaf_fx.py", "deaf_fx.h")):
        subprocess.run([sys.executable, str(ROOT / "tools" / script), str(gen / out)], check=True, stdout=subprocess.DEVNULL)
    exe = gen / "hud_fx_render.exe"
    subprocess.run([sys.executable, "-m", "ziglang", "cc", "-O1", f"-I{gen}", f"-I{ROOT / 'firmware' / 'src'}",
                    str(ROOT / "tests" / "hud_fx_render.c"), "-o", str(exe)], check=True)
    return exe


def frames(raw):
    data = raw.read_bytes()
    n = len(data) // 115200
    lut = [bytes(gp.from565(((v & 0xFF) << 8) | (v >> 8))) for v in range(65536)]   # the stored value is byte-swapped
    import array
    for i in range(n):
        a = array.array("H")
        a.frombytes(data[i * 115200:(i + 1) * 115200])
        yield Image.frombytes("RGB", (240, 240), b"".join(map(lut.__getitem__, a)))


def save_gif(ims, path, scale):
    if scale != 1:
        ims = [im.resize((im.width * scale, im.height * scale), Image.NEAREST) for im in ims]
    cols = set()
    for im in ims:
        cols.update(c for _, c in im.getcolors(65536))
    if len(cols) <= 256:                      # the palettes are small: an exact global palette, no colour is lost
        pal = Image.new("P", (1, 1))
        flat = [v for c in sorted(cols) for v in c]
        pal.putpalette(flat + flat[-3:] * (256 - len(cols)))
    else:
        sheet = Image.new("RGB", (ims[0].width, ims[0].height * 8))
        for i, k in enumerate(range(0, len(ims), max(1, len(ims) // 8))[:8]):
            sheet.paste(ims[k], (0, i * ims[0].height))
        pal = sheet.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    q = [im.quantize(palette=pal, dither=Image.Dither.NONE) for im in ims]
    q[0].save(path, save_all=True, append_images=q[1:], duration=15 * EVERY, loop=0, optimize=False, disposal=1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out", nargs="?", default=str(ROOT / "docs" / "hud-preview"))
    ap.add_argument("--pal", default="BUNKER")
    ap.add_argument("--keep", help="also write every 20th frame of both views as PNGs here (for review)")
    a = ap.parse_args()
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    idx = [p[0] for p in gp.PALETTES].index(a.pal)
    with tempfile.TemporaryDirectory() as tmp:
        exe = build(tmp)
        res = {}
        for view in ("range", "grid"):
            raw = Path(tmp) / f"{view}.raw"
            r = subprocess.run([str(exe), view, str(idx), str(raw), str(EVERY)], capture_output=True, text=True)
            print(r.stdout.strip())
            if r.returncode:
                sys.exit(f"{view}: the dirty-rectangle repaint check failed")
            res[view] = list(frames(raw))
    ims = res["range"]
    save_gif(ims, out / "range_fx.gif", 1)
    save_gif(ims, out / "range_fx@2x.gif", 2)
    base = {}
    grid = []
    for j, fr in enumerate(res["grid"]):
        step = min(31, int(j * EVERY * 15 / (500 / 3))) & 15            # the playhead follows the beat
        if step not in base:
            base[step] = pv.beat_grid(a.pal, sel_step=5, play=step).save(Path(tempfile.gettempdir()) / "_fxbase.png").copy()
        im = base[step].copy()
        x, y, w, h = GRID_WIN
        im.paste(fr.crop((x, y, x + w, y + h)), (x, y))
        grid.append(im)
    save_gif(grid, out / "beat_grid_fx.gif", 1)
    save_gif(grid, out / "beat_grid_fx@2x.gif", 2)
    for f in Path(tempfile.gettempdir()).glob("_fxbase*.png"):
        f.unlink()
    if a.keep:
        k = Path(a.keep)
        k.mkdir(parents=True, exist_ok=True)
        for name, seq in (("range", ims), ("grid", grid)):
            for i in range(0, len(seq), 6):
                seq[i].save(k / f"{name}_{i:03d}.png")
    for n in ("range_fx", "range_fx@2x", "beat_grid_fx", "beat_grid_fx@2x"):
        print(out / f"{n}.gif", (out / f"{n}.gif").stat().st_size, "B")


if __name__ == "__main__":
    main()
