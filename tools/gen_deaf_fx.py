#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 DEAF contributors
"""DEAF "RANGE" FX sprites (firmware/src/hud_fx.c): original, hand-drawn 2-bit pixel tables -> build/gen/deaf_fx.h.

Nothing here is traced or copied from any game: a starburst flash, a tumbling brass case, a spark, two neutral targets
(a paper silhouette and a steel plate on a post), a crosshair. Pixel values: '.' = transparent, '1' '2' '3' = three
tone slots; hud_fx.c maps them to the palette tokens at draw time (so BUNKER, NIGHTSCOPE, DUSTBOWL and Felucca's own
all work). Authoring shortcuts, all in this file: a "quarter" is mirrored on both axes (and transposed, so a spike
drawn once appears on both axes), a "half" is mirrored left->right; the targets' fall frames are the up frame
foreshortened about its base; an outline pass (tone 3) is added around the targets.

Packing: row-major, 4 px per byte, first pixel in bits 7..6. Usage: gen_deaf_fx.py out.h [--png sheet.png]"""
import argparse
import sys
from pathlib import Path

BUDGET = 6144          # bytes of flash for all the sprites

# ------------------------------------------------------------------ hand-drawn tables
FLASH_L = ["...........3",     # a quarter, 12 x 12: the centre is its bottom-right pixel
           "...........2",
           "..3........2",
           "...2.......2",
           "....2......2",
           ".....2....22",
           "......2...12",
           ".......2..11",
           "........2111",
           ".........111",
           "..........11",
           "...........1"]
FLASH_M = [".......3",         # 8 x 8
           ".......2",
           "..3....2",
           "...2...2",
           "....2.12",
           ".....211",
           "......11",
           ".......1"]
FLASH_S = ["....2",            # 5 x 5
           "..3.2",
           "...21",
           "..211",
           "...11"]
SPARK = [["....1",             # quarters 5 x 5: a four-point glint, then it breaks up
          "....1",
          "..2.1",
          "...21",
          "11111"],
         ["...2.",
          ".2...",
          "....1",
          ".2.11",
          "2.111"],
         ["..3..",
          "..3..",
          ".....",
          "...2.",
          ".3..2"]]
CASING = [[".......", ".......", ".22223.", ".12223.", ".......", ".......", "......."],     # 8 tumble frames, 7 x 7
          [".......", ".......", "..2223.", ".12223.", ".122...", ".......", "......."],
          [".......", "......3", ".....23", "...222.", "..222..", ".12....", "......."],
          [".......", "....13.", "....23.", "....22.", "....22.", "....12.", "......."],
          [".......", "...12..", "...22..", "...22..", "...23..", "...13..", "......."],
          [".......", ".....21", "....222", "...222.", "..23...", ".......", "......."],
          [".......", ".......", ".32221.", ".32222.", ".......", ".......", "......."],
          [".......", ".12....", "..222..", "...222.", "....23.", ".....3.", "......."]]
PAPER = ["....111",            # a half, 7 x 24: head, neck, shoulders, torso with scoring rings
         "..11111",
         ".111111",
         ".111111",
         ".111111",
         ".111111",
         "..11111",
         "....111",
         "....111",
         "..11111",
         "1111111",
         "1111111",
         "1111111",
         "1112222",
         "1121111",
         "1121122",
         "1121122",
         "1121111",
         "1112222",
         "1111111",
         "1111111",
         "1111111",
         "1111111",
         "1111111"]
STEEL = ["....111",            # a half, 7 x 24: a round plate with a ring, on a post
         "..11111",
         ".111111",
         "1111111",
         "1111111",
         "1112222",
         "1112111",
         "1112111",
         "1112222",
         "1111111",
         "1111111",
         ".111111",
         "..11111",
         "....111",
         "......1",
         "......1",
         "......1",
         "......1",
         "......1",
         "......1",
         "......1",
         "....111",
         "..11111",
         "1111111"]
ZOMBIE_A = ["....111",         # a half, 7 x 24: a zombie, arms out, mouth open, a wound on the chest, legs apart
            "...1111",
            "..11111",
            "..12111",
            "..11111",
            "...1112",
            "....111",
            "1111111",
            "1111111",
            "1.11111",
            "1.11111",
            "..11111",
            "..11211",
            "..11111",
            "..11111",
            "..11111",
            "..111..",
            "..111..",
            "..111..",
            "..111..",
            "..111..",
            "..111..",
            ".1111..",
            ".1111.."]
ZOMBIE_B = ["....111",         # the other step: arms up and a lurch, one leg dragging
            "...1111",
            "..11111",
            "..12111",
            "1.11111",
            "1..1112",
            "1...111",
            "1.11111",
            "1111111",
            "..11111",
            "..11111",
            "..11111",
            "..11211",
            "..11111",
            "..11111",
            "..11111",
            "..111..",
            "..111..",
            "...111.",
            "...111.",
            "....11.",
            "....11.",
            "...111.",
            "...111."]
XHAIR = [[".....111",          # a quarter, 8 x 8: a ring and four ticks, a gap at the centre
          "...11..2",
          "..1....2",
          ".1.....2",
          ".1......",
          "1.......",
          "1.......",
          "1222...."],
         [".....111",          # fired: the ticks run in
          "...11...",
          "..1.....",
          ".1......",
          ".1......",
          "1.......",
          "1.......",
          "122222.."]]


# ------------------------------------------------------------------ builders
def grid(rows):
    w = len(rows[0])
    assert all(len(r) == w for r in rows), rows
    return [[0 if c == "." else int(c) for c in r] for r in rows]


def quarter(rows):
    """mirror on both axes; a spike drawn on one axis appears on the other (transpose)"""
    q = grid(rows)
    n = len(q)
    assert all(len(r) == n for r in q)
    s = [[q[y][x] or q[x][y] for x in range(n)] for y in range(n)]       # symmetric about the main diagonal
    top = [r + r[::-1] for r in s]
    return top + top[::-1]


def half(rows):
    g = grid(rows)
    return [r + r[::-1] for r in g]


def outline(g, tone=3):
    h, w = len(g), len(g[0])
    o = [[0] * (w + 2) for _ in range(h + 2)]
    for y in range(h):
        for x in range(w):
            if g[y][x]:
                o[y + 1][x + 1] = g[y][x]
    for y in range(h + 2):
        for x in range(w + 2):
            if not o[y][x] and any(0 <= y + dy < h + 2 and 0 <= x + dx < w + 2 and
                                   o[y + dy][x + dx] and o[y + dy][x + dx] != tone
                                   for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                o[y][x] = -1
    return [[tone if v == -1 else v for v in r] for r in o]


def fall(g, scales=(1.0, 0.68, 0.36, 0.12)):
    """the up frame foreshortened about its base (the target falls away from the shooter): same box, bottom aligned"""
    h, w = len(g), len(g[0])
    out = []
    for s in scales:
        nh = max(3, round(h * s))
        f = [[0] * w for _ in range(h)]
        for y in range(nh):
            f[h - nh + y] = list(g[min(h - 1, y * h // nh)])
        out.append(f)
    return out


def sprites():
    d = {}
    d["FLASH"] = [quarter(FLASH_L), quarter(FLASH_M), quarter(FLASH_S)]          # 24, 16, 10 px
    d["SPARK"] = [quarter(q) for q in SPARK]                                     # 10 px
    d["CASING"] = [grid(c) for c in CASING]
    za, zb = outline(half(ZOMBIE_A)), outline(half(ZOMBIE_B))
    d["PAPER"] = fall(za)                                                        # a zombie (A), falling when shot
    d["STEEL"] = fall(zb)                                                        # a second kind (B), falling when shot
    d["XHAIR"] = [quarter(q) for q in XHAIR]                                     # 16 px
    return d


def pack(g):
    h, w = len(g), len(g[0])
    flat = [v for r in g for v in r]
    flat += [0] * (-len(flat) % 4)
    return bytes(flat[i] << 6 | flat[i + 1] << 4 | flat[i + 2] << 2 | flat[i + 3] for i in range(0, len(flat), 4))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--png")
    a = ap.parse_args()
    d = sprites()
    total = 0
    L = ["/* generated by tools/gen_deaf_fx.py: the RANGE FX sprites (original, GPL-3.0-only), 2 bpp, row-major, 4 px per",
         " * byte, the first in bits 7..6; 0 transparent, 1 2 3 the tone slots hud_fx.c maps to the palette tokens */",
         "#pragma once", "#include <stdint.h>",
         "typedef struct { uint8_t w, h; const uint8_t *d; } hfx_spr_t;"]
    for name, frames in d.items():
        refs = []
        for i, g in enumerate(frames):
            b = pack(g)
            total += len(b) + 4          # + the hfx_spr_t (w, h, pointer on a 32-bit core)
            L.append(f"static const uint8_t HFX_{name}_{i}[{len(b)}] = {{" + ", ".join(f"0x{v:02x}" for v in b) + "};")
            refs.append(f"{{{len(g[0])}, {len(g)}, HFX_{name}_{i}}}")
        L.append(f"static const hfx_spr_t HFX_{name}[{len(frames)}] = {{" + ", ".join(refs) + "};")
        L.append(f"#define HFX_{name}_N {len(frames)}")
    L.append(f"#define HFX_SPRITE_BYTES {total}u")
    assert total <= BUDGET, f"FX sprites {total} B > {BUDGET} B"
    Path(a.out).write_text("\n".join(L) + "\n")
    print(f"DEAF FX sprites: {total} B (budget {BUDGET}) -> {a.out}")
    if a.png:
        from PIL import Image
        cols = {0: (24, 24, 24), 1: (255, 240, 200), 2: (255, 182, 0), 3: (110, 60, 20)}
        W = sum(len(g[0]) + 2 for fr in d.values() for g in fr) + 4
        im = Image.new("RGB", (W, 40), (24, 24, 24))
        x = 2
        for fr in d.values():
            for g in fr:
                for y, r in enumerate(g):
                    for xx, v in enumerate(r):
                        im.putpixel((x + xx, 2 + y), cols[v])
                x += len(g[0]) + 2
        im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(a.png)


if __name__ == "__main__":
    main()
