#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 DEAF contributors
"""DEAF "BUNKER HUD" pixel fonts: original, hand-drawn glyph tables (no TTF, no font derived from another).
Run by tools/build.py generate() in place of gen_aa_font.py when DEAF_FONT is not "0" (the default).

  gen_deaf_fonts.py OUT.h

The faces are written in the renderer's existing glyph-table format (firmware/src/gfx.c aafont_t / aag_t, as
gen_aa_font.py emits it), so they replace AF_S / AF_M / AF_L with no renderer change: one phase (psh 0), no
kerning, alpha 0 or 15 (COUNTER-16 adds a second tone, SHADE, the lower edge of every stroke).

  AF_S  STENCIL-7   5 x 7 stencil-cut capitals in the line box of the old S (h 15, baseline 12), advance 6.
                    ASCII 32..122 (capitals, and lowercase drawn small-caps style: x-height 5, so Cm7 differs from CM7) plus { | } ~ and the extras.
                    Anything missing (accents...) falls back in gfx.c glyph(): the base letter, else '?'.
                    Stored 2 px per byte, as S was (labels draw at full speed).
  AF_M  STENCIL-7 HEAVY  the same drawings made 7 x 10 (outer columns and the top / middle / bottom rows doubled:
                    2 px strokes), line box of the old M (h 19, baseline 15), advance 8. Huffman-coded.
  AF_L  COUNTER-16  10 x 16 segment digits, slanted, two-tone, plus L's letters (STENCIL-7 doubled to 10 x 16)
                    and # + - . / % : -- the sparse charset of the old L (gen_aa_font.py L_CHARS) and more.
                    Line box of the old L (h 35, baseline 28), advance 12. Huffman-coded.

A glyph is a list of rows of "#" (ink) and "." (none), the top row on the capitals' top line; a glyph may start
above it (TOP rows, e.g. the umlauts). Edit the tables below; the tool checks the sizes.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

SHADE = 9           # COUNTER-16's second tone (alpha of 15): the lower edge of each stroke
CAP = 7             # STENCIL-7: rows of a capital

# ---------------------------------------------------------------------------------------------------------
# STENCIL-7: 5 x 7, square corners, 1 px bridges cut into closed shapes (O D B 0 8 A R P Q 4 6 9 ...)
S7 = {
    " ": ["...."] * 7,
    "!": ["#", "#", "#", "#", "#", ".", "#"],
    '"': ["#.#", "#.#", "...", "...", "...", "...", "..."],
    "#": [".#.#.", "#####", ".#.#.", ".#.#.", ".#.#.", "#####", ".#.#."],
    "$": ["..#..", ".##.#", "#.#..", ".###.", "..#.#", "#.##.", "..#.."],
    "%": ["##..#", "##..#", "...#.", "..#..", ".#...", "#..##", "#..##"],
    "&": [".##..", "#..#.", "#.#..", ".#...", "#.#.#", "#..#.", ".##.#"],
    "'": ["#", "#", ".", ".", ".", ".", "."],
    "(": ["..#", ".#.", "#..", "#..", "#..", ".#.", "..#"],
    ")": ["#..", ".#.", "..#", "..#", "..#", ".#.", "#.."],
    "*": [".....", "#.#.#", ".###.", "##.##", ".###.", "#.#.#", "....."],
    "+": [".....", "..#..", "..#..", "##.##", "..#..", "..#..", "....."],
    ",": ["..", "..", "..", "..", "..", ".#", "#."],
    "-": ["....", "....", "....", "####", "....", "....", "...."],
    ".": [".", ".", ".", ".", ".", ".", "#"],
    "/": ["....#", "....#", "...#.", "..#..", ".#...", "#....", "#...."],
    "0": ["##.##", "#...#", "#..##", "#.#.#", "##..#", "#...#", "##.##"],
    "1": ["..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."],
    "2": ["##.#.", "....#", "....#", "..##.", ".#...", "#....", "#.###"],
    "3": ["##.#.", "....#", "....#", ".##..", "....#", "....#", "##.#."],
    "4": ["#..#.", "#..#.", "#..#.", "##.##", "...#.", "...#.", "...#."],
    "5": ["#.###", "#....", "#....", "##.#.", "....#", "....#", "##.#."],
    "6": [".#.##", "#....", "#....", "#.##.", "#...#", "#...#", ".#.#."],
    "7": ["###.#", "....#", "...#.", "...#.", "..#..", "..#..", "..#.."],
    "8": [".#.#.", "#...#", "#...#", ".#.#.", "#...#", "#...#", ".#.#."],
    "9": [".#.#.", "#...#", "#...#", ".##.#", "....#", "....#", "##.#."],
    ":": [".", "#", ".", ".", ".", "#", "."],
    ";": ["..", ".#", "..", "..", "..", ".#", "#."],
    "<": ["...#", "..#.", ".#..", "#...", ".#..", "..#.", "...#"],
    "=": [".....", ".....", "##.##", ".....", "##.##", ".....", "....."],
    ">": ["#...", ".#..", "..#.", "...#", "..#.", ".#..", "#..."],
    "?": ["##.#.", "....#", "....#", "..##.", "..#..", ".....", "..#.."],
    "@": [".#.#.", "#...#", "#.###", "#.#.#", "#.##.", "#....", ".#.##"],
    "A": [".#.#.", "#...#", "#...#", "##.##", "#...#", "#...#", "#...#"],
    "B": ["#.##.", "#...#", "#...#", "#.##.", "#...#", "#...#", "#.##."],
    "C": [".#.##", "#....", "#....", "#....", "#....", "#....", ".#.##"],
    "D": ["#.##.", "#...#", "#...#", "#...#", "#...#", "#...#", "#.##."],
    "E": ["#.###", "#....", "#....", "#.##.", "#....", "#....", "#.###"],
    "F": ["#.###", "#....", "#....", "#.##.", "#....", "#....", "#...."],
    "G": [".#.##", "#....", "#....", "#..##", "#...#", "#...#", ".#.##"],
    "H": ["#...#", "#...#", "#...#", "##.##", "#...#", "#...#", "#...#"],
    "I": ["#.#", ".#.", ".#.", ".#.", ".#.", ".#.", "#.#"],
    "J": ["..#.#", "....#", "....#", "....#", "....#", "#...#", ".#.#."],
    "K": ["#...#", "#..#.", "#.#..", "#....", "#.#..", "#..#.", "#...#"],
    "L": ["#....", "#....", "#....", "#....", "#....", "#....", "#.###"],
    "M": ["#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"],
    "N": ["#...#", "##..#", "#.#.#", "#.#.#", "#..##", "#...#", "#...#"],
    "O": ["##.##", "#...#", "#...#", "#...#", "#...#", "#...#", "##.##"],
    "P": ["#.##.", "#...#", "#...#", "#.##.", "#....", "#....", "#...."],
    "Q": ["##.##", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".#.##"],
    "R": ["#.##.", "#...#", "#...#", "#.##.", "#.#..", "#..#.", "#...#"],
    "S": [".#.##", "#....", "#....", ".###.", "....#", "....#", "##.#."],
    "T": ["##.##", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."],
    "U": ["#...#", "#...#", "#...#", "#...#", "#...#", "#...#", "##.##"],
    "V": ["#...#", "#...#", "#...#", "#...#", ".#.#.", ".#.#.", "..#.."],
    "W": ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"],
    "X": ["#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"],
    "Y": ["#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."],
    "Z": ["###.#", "....#", "...#.", "..#..", ".#...", "#....", "#.###"],
    "[": ["##", "#.", "#.", "..", "#.", "#.", "##"],
    "\\": ["#....", "#....", ".#...", "..#..", "...#.", "....#", "....#"],
    "]": ["##", ".#", ".#", "..", ".#", ".#", "##"],
    "^": ["..#..", ".#.#.", "#...#", ".....", ".....", ".....", "....."],
    "_": [".....", ".....", ".....", ".....", ".....", ".....", "##.##"],
    "`": ["#.", ".#", "..", "..", "..", "..", ".."],
    "{": ["..#", ".#.", ".#.", "#..", ".#.", ".#.", "..#"],
    "|": ["#", "#", "#", ".", "#", "#", "#"],
    "}": ["#..", ".#.", ".#.", "..#", ".#.", ".#.", "#.."],
    "~": [".....", ".....", ".#...", "#.#.#", "...#.", ".....", "....."],
    "\x85": [".....", ".....", ".....", ".....", ".....", ".....", "#.#.#"],   # ellipsis (gfx.c ELLIPSIS)
    "\xb0": [".#.", "#.#", ".#.", "...", "...", "...", "..."],                  # degree
    "\xb7": [".", ".", ".", "#", ".", ".", "."],                                # middle dot
    "\xa9": [".#.#.", "#...#", "#.#.#", "##..#", "#.#.#", "#...#", ".#.#."],   # (c)
}

# lowercase: small-caps style (x-height 5 rows 2..6, ascenders reach row 0, descenders g j p q y run 2 rows below
# the baseline) so "Cm7" and "CM7" differ, with no stencil bridges. Original drawings.
S7_LOW = {
    "a": [".....", ".....", ".###.", "....#", ".####", "#...#", ".####"],
    "b": ["#....", "#....", "#.##.", "##..#", "#...#", "##..#", "#.##."],
    "c": [".....", ".....", ".###.", "#...#", "#....", "#...#", ".###."],
    "d": ["....#", "....#", ".##.#", "#..##", "#...#", "#..##", ".##.#"],
    "e": [".....", ".....", ".###.", "#...#", "#####", "#....", ".###."],
    "f": ["..##.", ".#...", "####.", ".#...", ".#...", ".#...", ".#..."],
    "g": [".....", ".....", ".####", "#...#", "#...#", ".####", "....#", "....#", ".###."],
    "h": ["#....", "#....", "#.##.", "##..#", "#...#", "#...#", "#...#"],
    "i": ["#", ".", "#", "#", "#", "#", "#"],
    "j": ["..#", "...", "..#", "..#", "..#", "..#", "..#", "#.#", ".#."],
    "k": ["#....", "#....", "#..#.", "#.#..", "##...", "#.#..", "#..#."],
    "l": ["#.", "#.", "#.", "#.", "#.", "#.", ".#"],
    "m": [".....", ".....", "####.", "#.#.#", "#.#.#", "#.#.#", "#.#.#"],
    "n": [".....", ".....", "#.##.", "##..#", "#...#", "#...#", "#...#"],
    "o": [".....", ".....", ".###.", "#...#", "#...#", "#...#", ".###."],
    "p": [".....", ".....", "#.##.", "##..#", "#...#", "##..#", "#.##.", "#....", "#...."],
    "q": [".....", ".....", ".##.#", "#..##", "#...#", "#..##", ".##.#", "....#", "....#"],
    "r": [".....", ".....", "#.##.", "##..#", "#....", "#....", "#...."],
    "s": [".....", ".....", ".####", "#....", ".###.", "....#", "####."],
    "t": [".#...", ".#...", "####.", ".#...", ".#...", ".#..#", "..##."],
    "u": [".....", ".....", "#...#", "#...#", "#...#", "#..##", ".##.#"],
    "v": [".....", ".....", "#...#", "#...#", ".#.#.", ".#.#.", "..#.."],
    "w": [".....", ".....", "#...#", "#.#.#", "#.#.#", "#.#.#", ".#.#."],
    "x": [".....", ".....", "#...#", ".#.#.", "..#..", ".#.#.", "#...#"],
    "y": [".....", ".....", "#...#", "#...#", "#...#", ".####", "....#", "....#", ".###."],
    "z": [".....", ".....", "#####", "...#.", "..#..", ".#...", "#####"],
}
S7.update(S7_LOW)
UMLAUT = {"\xc4": "A", "\xd6": "O", "\xdc": "U", "\xe4": "A", "\xf6": "O", "\xfc": "U"}   # dots over (2 rows up)
S_EXTRA = "{|}~" + "\xa9\xb0\xb7\xc4\xd6\xdc\xe4\xf6\xfc\x85"
L_LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXY"            # gen_aa_font.py L_CHARS' letters
L_EXTRA = "#+-./0123456789" + L_LETTERS + "%:" + "bm"     # b, m: chord names (Cm7, Bb)


def glyph_s7(ch):
    """-> (rows, top): rows of 0/1, top = rows above the capitals' top"""
    if ch in UMLAUT:
        base = S7[UMLAUT[ch]]
        w = len(base[0])
        dots = "".join("#" if i in (1, w - 2) else "." for i in range(w))
        return [dots, "." * w] + base, 2
    return list(S7[ch]), 0


# ---------------------------------------------------------------------------------------------------------
# STENCIL-7 HEAVY (M): 5 x 7 -> 7 x 10, the outer columns and rows 0, 3, 6 doubled
M_ROWS = [0, 0, 1, 2, 3, 3, 4, 5, 6, 6]
M_OVERRIDE = {}     # a hand-drawn 7 x 10 glyph here wins over the doubled one


def heavy_cols(w):
    return [0, 0] if w == 1 else [0] + list(range(w)) + [w - 1]


def glyph_m(ch):
    if ch in M_OVERRIDE:
        return list(M_OVERRIDE[ch]), 0
    rows, top = glyph_s7(ch)
    body, head = rows[top:], rows[:top]
    cm = heavy_cols(len(rows[0]))
    out = ["".join(r[c] for c in cm) for r in head] + ["".join(body[r][c] for c in cm) for r in M_ROWS]
    for r in body[CAP:]:                                  # descenders: 2 rows each (2 px strokes)
        out += ["".join(r[c] for c in cm)] * 2
    return out, top


# ---------------------------------------------------------------------------------------------------------
# COUNTER-16 (L): 10 x 16 slanted segment digits, 2 px strokes, mitred ends, the lower edge in SHADE
SEG = {   # segment -> [(row, x0, x1)] (inclusive)
    "a": [(0, 2, 7), (1, 3, 6)],
    "b": [(r, 9, 9) for r in range(1, 7)] + [(r, 8, 8) for r in range(2, 7)],
    "c": [(r, 9, 9) for r in range(9, 15)] + [(r, 8, 8) for r in range(9, 14)],
    "d": [(14, 3, 6), (15, 2, 7)],
    "e": [(r, 0, 0) for r in range(9, 15)] + [(r, 1, 1) for r in range(9, 14)],
    "f": [(r, 0, 0) for r in range(1, 7)] + [(r, 1, 1) for r in range(2, 7)],
    "g": [(7, 2, 7), (8, 2, 7)],
    "m": [(r, 4, 5) for r in list(range(3, 7)) + list(range(9, 13))],   # (+: the upright, broken at g)
}
L_HAND = {   # "m": an arch and three upright stems on the lower half
    "m": ["." * 10] * 7 + ["#" * 10] * 2 + ["##..##..##"] * 7,
}
DIGIT = {"b": "fegcd", "0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc",
         "7": "abc", "8": "abcdefg", "9": "abcdfg", "-": "g", "+": "gm"}
L_W, L_H = 10, 16
L_ROWS = [0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 6]     # STENCIL-7's 7 rows -> 16


def blank(w, h):
    return [[0] * w for _ in range(h)]


def glyph_l(ch):
    """-> rows of alpha values 0 / SHADE / 15, before the slant"""
    if ch in L_HAND:
        g = [[15 if c == "#" else 0 for c in r] for r in L_HAND[ch]]
    elif ch in DIGIT:
        g = blank(L_W, L_H)
        for s in DIGIT[ch]:
            for r, x0, x1 in SEG[s]:
                for x in range(x0, x1 + 1):
                    g[r][x] = 15
    elif ch == ".":
        g = [[0, 0, 0] for _ in range(14)] + [[15, 15, 0], [15, 15, 0]]
    elif ch == ":":
        g = blank(3, L_H)
        for r in (4, 5, 11, 12):
            g[r][0] = g[r][1] = 15
    elif ch == "/":
        g = blank(8, L_H)
        for r in range(L_H):
            x = 7 - r * 8 // L_H
            g[r][x] = 15
            if x - 1 >= 0:
                g[r][x - 1] = 15
    else:   # a letter / symbol: STENCIL-7 doubled across, its rows stretched to 16
        rows, _ = glyph_s7(ch)
        g = [[15 if rows[r][c // 2] == "#" else 0 for c in range(2 * len(rows[0]))] for r in L_ROWS]
    for r in range(len(g)):            # the second tone: ink with no ink below it
        for c in range(len(g[0])):
            if g[r][c] and (r + 1 == len(g) or not g[r + 1][c]):
                g[r][c] = SHADE
    return g


def slant(g):
    """the upper half one pixel right: a slanted counter"""
    h = len(g)
    return [([0] + row if r < h // 2 else row + [0]) for r, row in enumerate(g)]


# ---------------------------------------------------------------------------------------------------------
def alpha_rows(rows):
    return [[15 if c == "#" else 0 for c in r] for r in rows]


def check(name, ch, rows, h=None):
    w = len(rows[0])
    assert all(len(r) == w for r in rows), f"{name} {ch!r}: ragged rows"
    if h is not None:
        assert len(rows) >= h, f"{name} {ch!r}: {len(rows)} rows, not {h}"


def face_glyphs(name):
    """-> (meta, {ch: (alpha rows, top_row_in_line, advance_px)})"""
    out = {}
    if name == "S":
        meta = dict(h=15, asc=12, cap_y=12 - CAP, first=32, last=122, extras=S_EXTRA)
        for code in list(range(32, 123)) + [ord(c) for c in S_EXTRA]:
            ch = chr(code)
            rows, top = glyph_s7(ch)
            check("S", ch, rows, CAP + top)
            out[ch] = (alpha_rows(rows), meta["cap_y"] - top, len(rows[0]) + 1)
    elif name == "M":
        meta = dict(h=19, asc=15, cap_y=15 - 10, first=32, last=122, extras=S_EXTRA)
        for code in list(range(32, 123)) + [ord(c) for c in S_EXTRA]:
            ch = chr(code)
            rows, top = glyph_m(ch)
            check("M", ch, rows, 10 + top)
            out[ch] = (alpha_rows(rows), meta["cap_y"] - top, len(rows[0]) + 1)
    else:
        meta = dict(h=35, asc=28, cap_y=28 - L_H, first=32, last=32, extras=L_EXTRA)
        out[" "] = ([[0] * 6], meta["cap_y"], 6)
        for ch in L_EXTRA:
            g = slant(glyph_l(ch))
            check("L", ch, g, L_H)
            out[ch] = (g, meta["cap_y"], len(g[0]) + 1 if ch in ".:/" else 12)
    return meta, out


def trim(rows):
    """-> (bx, by, bw, bh, values) of the ink box; an empty glyph -> zeros"""
    ys = [y for y, r in enumerate(rows) if any(r)]
    if not ys:
        return 0, 0, 0, 0, []
    xs = [x for x in range(len(rows[0])) if any(r[x] for r in rows)]
    x0, x1, y0, y1 = xs[0], xs[-1], ys[0], ys[-1]
    vals = [rows[y][x] for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)]
    return x0, y0, x1 - x0 + 1, y1 - y0 + 1, vals


def nibbles(vals):
    b = bytearray()
    for i in range(0, len(vals), 2):
        b.append(vals[i] << 4 | (vals[i + 1] if i + 1 < len(vals) else 0))
    return bytes(b)


def c_array(name, ctype, values, per_line=16, fmt="{}"):
    lines = [f"static const {ctype} {name}[{len(values)}] = {{"]
    for i in range(0, len(values), per_line):
        lines.append("    " + ", ".join(fmt.format(v) for v in values[i:i + per_line]) + ",")
    lines.append("};")
    return "\n".join(lines)


HUFF = ("M", "L")


def emit(name):
    meta, gl = face_glyphs(name)
    chars = [chr(c) for c in range(meta["first"], meta["last"] + 1)] + list(meta["extras"])
    boxes, shared = [], {}
    for ch in chars:
        rows, ytop, adv = gl[ch]
        bx, by, bw, bh, vals = trim(rows)
        boxes.append((ch, adv, bx, ytop + by, bw, bh, tuple(vals)))
    data, table, cost_raw = bytearray(), [], 0
    if name in HUFF:
        import gen_aa_font as gf                     # the one Huffman codec (gfx.c cv_alpha_hc)
        uniq = []
        for b in boxes:
            if b[4] and b[6] not in shared:
                shared[b[6]] = len(uniq)
                uniq.append(list(b[6]))
        hc, packed = gf.huff_pack(uniq)
        offs = []
        for v, p in zip(uniq, packed):
            assert gf.huff_unpack(hc, p, len(v)) == v
            offs.append(len(data))
            data += p
            cost_raw += (len(v) + 1) // 2
        data += bytes(2)                             # gfx.c cv_alpha_hc reads up to 2 bytes ahead
        for ch, adv, bx, by, bw, bh, vals in boxes:
            table.append((offs[shared[vals]] if bw else 0, adv * 16, bx, by, bw, bh))
    else:
        hc = []
        for ch, adv, bx, by, bw, bh, vals in boxes:
            if bw and vals not in shared:
                shared[vals] = len(data)
                data += nibbles(vals)
            table.append((shared[vals] if bw else 0, adv * 16, bx, by, bw, bh))
        cost_raw = len(data)
    assert len(data) < 65536
    title = {"S": "STENCIL-7", "M": "STENCIL-7 HEAVY", "L": "COUNTER-16"}[name]
    ex = [ord(c) for c in meta["extras"]]
    L = [f"/* {name}: {title}, h {meta['h']}, baseline {meta['asc']}, {len(chars)} glyphs x 1 phase, {len(data)} B data"
         + (f" (Huffman; {cost_raw} B as nibbles) */" if hc else " */"),
         c_array(f"AF_{name}_DATA", "uint8_t", list(data), 24, "0x{:02x}")]
    if hc:
        L.append(c_array(f"AF_{name}_HC", "uint8_t", hc, 24))
    L.append(f"static const aag_t AF_{name}_G[{len(table)}] = {{")
    L += [f"    {{{o}, {a}, {bx}, {by}, {bw}, {bh}}}," for o, a, bx, by, bw, bh in table]
    L.append("};")
    L.append(f"static const uint8_t AF_{name}_EX[{max(1, len(ex))}] = {{{', '.join(map(str, ex)) or '0'}}};")
    L.append(f"static const aafont_t AF_{name} = {{{meta['h']}, {meta['asc']}, {meta['first']}, {meta['last']}, "
             f"{len(ex)}, 0, AF_{name}_G, AF_{name}_DATA, 0, 0, AF_{name}_EX, 0, {'AF_%s_HC' % name if hc else '0'}}};")
    hrow = table[chars.index("H")]
    L.append(f"#define AF_{name}_CAP_Y {hrow[3]}   /* the ink of H: rows {hrow[3]} .. {hrow[3] + hrow[5] - 1} of the line */")
    L.append(f"#define AF_{name}_CAP_H {hrow[5]}")
    total = len(data) + len(hc) + 8 * len(table) + len(ex)
    return "\n".join(L) + "\n", total, len(chars)


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    out = ["/* generated by tools/gen_deaf_fonts.py: DEAF BUNKER HUD pixel fonts (original glyph tables, GPL-3.0-only) */",
           "#pragma once", "#include <stdint.h>", "#define DEAF_FONT 1", ""]
    total = 0
    for name in ("S", "M", "L"):
        text, n, g = emit(name)
        out.append(text)
        total += n
        print(f"face {name}: {g} glyphs, {n} B")
    Path(sys.argv[1]).write_text("\n".join(out))
    print(f"DEAF fonts total {total} B  -> {sys.argv[1]}")


if __name__ == "__main__":
    main()
