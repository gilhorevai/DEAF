#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 DEAF contributors
"""Design mockups of the DEAF "BUNKER HUD" for review, at the panel's 240 x 240 (and 2x): the real palettes
(gen_ui_palettes.py, derived as palette_set does), the real fonts (gen_deaf_fonts.py) and logo (gen_deaf_logo.py),
and Python copies of firmware/src/hud.c's helpers. Mockups only: the firmware screens are wired later; the data
shown (tempo, steps, chops, chords, levels) is made up.

  preview_deaf_hud.py [OUTDIR]          (default docs/hud-preview)

Writes splash, beat_grid, chop_list, chord_radar, mixer (.png and @2x.png) in BUNKER, palettes.png (the beat grid
and the chord radar in BUNKER, NIGHTSCOPE, DUSTBOWL) and fonts.png (the three faces). Needs Pillow.
"""
import math
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from PIL import Image  # noqa: E402

import gen_deaf_fonts as df  # noqa: E402
import gen_deaf_logo as dl  # noqa: E402
import gen_ui_palettes as gp  # noqa: E402

CURVE_DARK = [0, 24, 43, 62, 80, 97, 114, 130, 147, 163, 178, 194, 210, 225, 240, 255]   # gfx.c


def mix(a, b, pct):
    return gp.mix(a, b, pct)


def rgb(c):
    return gp.from565(c)


class Face:
    def __init__(self, name):
        self.meta, self.g = df.face_glyphs(name)
        self.name = name

    def glyph(self, ch):                 # gfx.c glyph(): the face, else the capital, else the base letter, else "?"
        if ch not in self.g and "a" <= ch <= "z":
            ch = ch.upper()
        if ch not in self.g and "\xc0" <= ch <= "\xff" and LATIN1_BASE[ord(ch) - 0xC0] not in "*/":
            b = LATIN1_BASE[ord(ch) - 0xC0]
            ch = b if b in self.g else b.upper()
        if ch in self.g:
            return self.g[ch]
        return self.g.get("?", self.g[" "])

    def width(self, s):
        return sum(self.glyph(c)[2] for c in s) - (1 if s else 0)


LATIN1_BASE = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty"      # gfx.c LATIN1_BASE
HUD_DB_MIN = -60                                                                 # hud.h


def firmware_version():
    """FELUCCA_VERSION of firmware/src/felucca.c (the splash shows the real one)"""
    src = (Path(__file__).resolve().parents[1] / "firmware" / "src" / "felucca.c").read_text(encoding="utf-8", errors="replace")
    m = re.search(r'#define\s+FELUCCA_VERSION\s+"([^"]+)"', src)
    return m.group(1) if m else "v?"


def db_lit(db, n):
    """hud.c hud_db_lit"""
    if db >= 0:
        return n
    if db <= HUD_DB_MIN:
        return 0
    return (db - HUD_DB_MIN) * n // -HUD_DB_MIN


FS, FM, FL = Face("S"), Face("M"), Face("L")


class Canvas:
    def __init__(self, pal):
        name, d = dict((p[0], gp.derive(p)) for p in gp.PALETTES)[pal]
        self.t = d
        self.im = Image.new("RGB", (240, 240), rgb(d["bg"]))
        self.px = self.im.load()
        self.buf = [[d["bg"]] * 240 for _ in range(240)]
        t = d
        # hud.c hud_tones()
        self.h = dict(plate=t["surf"], edge_lt=mix(t["surf"], t["text"], 38), edge_dk=mix(t["bg"], t["text"], 10),
                      rivet=mix(t["surf"], t["text"], 55), rivet_dk=mix(t["bg"], t["surf"], 50), well=t["bg"],
                      seg_off=mix(t["bg"], t["text"], 16), header=mix(t["surf"], t["accent"], 14), stripe=t["theme"])

    # ---- gfx.c primitives
    def pset(self, x, y, c):
        if 0 <= x < 240 and 0 <= y < 240:
            self.buf[y][x] = c

    def rect(self, x, y, w, h, c):
        for j in range(max(0, y), min(240, y + h)):
            row = self.buf[j]
            for i in range(max(0, x), min(240, x + w)):
                row[i] = c

    def frame(self, x, y, w, h, c):
        self.rect(x, y, w, 1, c); self.rect(x, y + h - 1, w, 1, c)
        self.rect(x, y, 1, h, c); self.rect(x + w - 1, y, 1, h, c)

    def line(self, x0, y0, x1, y1, c):
        dx, sx = abs(x1 - x0), 1 if x0 < x1 else -1
        dy, sy = -abs(y1 - y0), 1 if y0 < y1 else -1
        err = dx + dy
        while True:
            self.pset(x0, y0, c)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * err
            if e2 >= dy:
                err += dy; x0 += sx
            if e2 <= dx:
                err += dx; y0 += sy

    def text(self, x, y, f, s, fg):
        """y: the line top (as cv_text); returns the pen x at the end"""
        for ch in s:
            rows, top, adv = f.glyph(ch)
            for j, r in enumerate(rows):
                for i, v in enumerate(r):
                    if v and 0 <= x + i < 240 and 0 <= y + top + j < 240:
                        bg = self.buf[y + top + j][x + i]
                        self.buf[y + top + j][x + i] = mix(bg, fg, CURVE_DARK[v] * 100 // 255)
            x += adv
        return x

    def text_c(self, cx, y, f, s, fg):
        return self.text(cx - f.width(s) // 2, y, f, s, fg)

    def text_r(self, xr, y, f, s, fg):
        return self.text(xr - f.width(s), y, f, s, fg)

    # ---- hud.c
    def rivet(self, x, y):
        self.rect(x, y, 2, 2, self.h["rivet"]); self.pset(x, y, self.h["edge_lt"]); self.pset(x + 2, y + 2, self.h["rivet_dk"])

    def panel(self, x, y, w, h, inset=False, rivets=False, outline=False, fill=None):
        H = self.h
        tl, br = (H["edge_dk"], H["edge_lt"]) if inset else (H["edge_lt"], H["edge_dk"])
        if outline:
            self.frame(x, y, w, h, self.t["bg"]); x += 1; y += 1; w -= 2; h -= 2
        self.rect(x + 1, y + 1, w - 2, h - 2, fill if fill is not None else (H["well"] if inset else H["plate"]))
        self.rect(x, y, w - 1, 1, tl); self.rect(x, y + 1, 1, h - 2, tl)
        self.rect(x + 1, y + h - 1, w - 1, 1, br); self.rect(x + w - 1, y, 1, h - 1, br)
        self.pset(x + w - 1, y, mix(tl, br, 50)); self.pset(x, y + h - 1, mix(tl, br, 50))
        if rivets and w >= 12 and h >= 12:
            for rx, ry in ((x + 3, y + 3), (x + w - 5, y + 3), (x + 3, y + h - 5), (x + w - 5, y + h - 5)):
                self.rivet(rx, ry)

    def hazard(self, x, y, w, h, a, b, pitch=4, phase=0):
        for j in range(h):
            for i in range(w):
                self.pset(x + i, y + j, b if ((x + i + y + j + phase) // pitch) & 1 else a)

    def brackets(self, x, y, w, h, ln, c):
        ln = max(2, min(ln, w // 2, h // 2))
        for rx, ry, rw, rh in ((x, y, ln, 2), (x, y, 2, ln), (x + w - ln, y, ln, 2), (x + w - 2, y, 2, ln),
                               (x, y + h - 2, ln, 2), (x, y + h - ln, 2, ln), (x + w - ln, y + h - 2, ln, 2),
                               (x + w - 2, y + h - ln, 2, ln)):
            self.rect(rx, ry, rw, rh, c)

    def gauge(self, x, y, w, h, n, lit, vert=False, peak=False, hot=False):
        t = self.t
        on = t["accent"] if hot else t["theme"]
        pitch = ((h if vert else w) + 1) // n
        seg = pitch - 1
        shade = mix(on, t["bg"], 30)
        for i in range(n):
            c = on if i < lit else self.h["seg_off"]
            if i < lit and peak and i == lit - 1:
                c = t["rec"]
            sh = shade if c == on else mix(c, t["bg"], 30)
            if vert:
                sy = y + h - (i + 1) * pitch + 1
                self.rect(x, sy, w, seg, c)
                if i < lit and seg > 2:
                    self.rect(x, sy + seg - 1, w, 1, sh)
            else:
                sx = x + i * pitch
                self.rect(sx, y, seg, h, c)
                if i < lit and seg > 2:
                    self.rect(sx + seg - 1, y, 1, h, sh)

    def gauge_db(self, x, y, w, h, n, db, vert=False, hot=False):
        lit = db_lit(db, n)
        self.gauge(x, y, w, h, n, lit, vert=vert, peak=lit >= n, hot=hot)

    def playhead(self, x, y, w, h, fill=False):
        t = self.t
        if fill:
            self.rect(x + 1, y + 1, w - 2, h - 2, t["accent"])
            self.rect(x + 3, y + h // 2 - 1, w - 6, 1, mix(t["accent"], t["bg"], 30))
        self.rect(x, y - 4, w, 2, t["accent"])
        for i in range(2):
            self.rect(x + w // 2 - 2 + i, y - 2 + i, 5 - 2 * i, 1, t["accent"])

    def scanlines(self, x, y, w, h, pct):
        for j in range(y + (y & 1), y + h, 2):
            for i in range(x, x + w):
                if 0 <= i < 240 and 0 <= j < 240:
                    self.buf[j][i] = mix(self.buf[j][i], self.t["bg"], pct)

    def logo(self, x, y, ink, shade):
        img = dl.logo()
        for o, c in ((1, shade), (0, ink)):
            for j, row in enumerate(img):
                for i, v in enumerate(row):
                    if v:
                        self.pset(x + i + o, y + j + o, c)

    def save(self, path):
        for j in range(240):
            for i in range(240):
                self.px[i, j] = rgb(self.buf[j][i])
        self.im.save(path)
        self.im.resize((480, 480), Image.NEAREST).save(str(path).replace(".png", "@2x.png"))
        return self.im


# ---------------------------------------------------------------------------------------------------- chrome
def header(c, left, right_rec=True):
    t = c.t
    c.panel(0, 0, 240, 26, rivets=True)
    c.text(10, 26 // 2 - 7 - 5 + 1, FS, left, t["mid"])            # S: cap band rows 5..11
    c.panel(84, 3, 72, 20, inset=True)
    c.text(90, 3 + 10 - 5 - 5, FM, "092", t["theme"])
    c.text(116, 3 + 10 - 7 - 5 + 3, FS, "BPM", t["mid"])
    for i, v in enumerate([0, 0, 1, 4, -5, 2, 0, 0, 0, 1, 0]):     # the beat trace
        c.pset(137 + i, 13 - v, t["accent"])
        if i:
            c.line(137 + i - 1, 13 - [0, 0, 1, 4, -5, 2, 0, 0, 0, 1, 0][i - 1], 137 + i, 13 - v, t["accent"])
    if right_rec:
        c.rect(166, 9, 8, 8, t["rec"]); c.frame(165, 8, 10, 10, c.h["edge_dk"])
        c.text(177, 7, FS, "REC", t["rec"])
    c.text(200, 3, FS, "PWR", t["mid"])
    for i in range(4):
        c.rect(220 + i * 4, 9, 3, 8, t["theme"] if i < 3 else c.h["seg_off"])


def footer(c, hints):
    t = c.t
    c.rect(0, 224, 240, 16, c.h["edge_dk"])
    x = 6
    for k, act in hints:
        w = FS.width(k) + 6
        c.rect(x, 226, w, 12, t["key"])
        c.text(x + 3, 226 + 6 - 3 - 5 - 1 + 1, FS, k, t["ink"])
        x = c.text(x + w + 3, 225, FS, act, t["mid"]) + 8


def title_plate(c, y, text, right=""):
    t = c.t
    c.panel(4, y, 232, 16, fill=c.h["header"])
    c.hazard(6, y + 2, 10, 12, t["theme"], c.h["header"])
    c.text(20, y + 1 - 2, FS, text, t["text"])
    if right:
        c.text_r(230, y - 1, FS, right, t["mid"])


# ---------------------------------------------------------------------------------------------------- screens
def splash(pal="BUNKER"):
    c = Canvas(pal)
    t = c.t
    c.rect(0, 0, 240, 240, t["bg"])
    for y in range(0, 240, 2):                                     # CRT rows (drawn once)
        c.rect(0, y, 240, 1, mix(t["bg"], t["surf"], 40))
    c.brackets(6, 6, 228, 228, 14, c.h["edge_lt"])
    c.logo((240 - dl.W) // 2, 46, t["theme"], mix(t["bg"], t["theme"], 30))
    c.text_c(120, 102, FS, "BEAT + CHORD FIRMWARE", t["text"])
    c.text_c(120, 116, FS, f"{firmware_version()}  FM-1", t["mid"])
    c.text_c(120, 136, FS, "BASED ON FELUCCA \xb7 PIGEON", t["mid"])
    c.text_c(120, 148, FS, "CORALFLOWER \xb7 CHORALROOT", t["mid"])
    c.text_c(120, 160, FS, "GPL-3.0 \xb7 SEE CREDITS", t["dim"])
    c.text(22, 180, FS, "STARTING\x85", t["accent"])
    c.panel(20, 196, 200, 14, inset=True)
    c.hazard(22, 198, 196, 10, t["theme"], t["bg"], phase=2)      # a fixed running band, no percent
    return c


def beat_grid(pal="BUNKER", sel_step=5, play=10):
    c = Canvas(pal)
    t = c.t
    header(c, "PT1 S1")
    title_plate(c, 30, "BEAT \xb7 PATTERN A", "16/64")
    lanes = ["KICK", "SNARE", "HAT", "CLAP"]
    pat = {0: "1000001000101000", 1: "0000100000001000", 2: "1010101110101011", 3: "0000000000001001"}
    sel = 0
    for i, n in enumerate(lanes):                                   # the lane tabs
        x = 4 + i * 58
        on = i == sel
        c.panel(x, 50, 56, 14, inset=not on, fill=c.h["plate"] if on else None)
        c.text_c(x + 28, 50 - 2, FS, n, t["theme"] if on else t["dim"])
    p = pat[sel]
    for k in range(16):                                             # the ammo crates
        r, col = divmod(k, 8)
        x, y = 8 + col * 28, 70 + r * 34
        if p[k] == "1":
            c.panel(x, y, 24, 28, rivets=True, fill=t["theme"])
            c.rect(x + 3, y + 12, 18, 1, mix(t["theme"], t["bg"], 30))    # the crate's band
            c.text_c(x + 12, y + 8 - 2, FS, f"{k + 1:02d}", t["ink"])
        else:
            c.panel(x, y, 24, 28, inset=True)
            c.text_c(x + 12, y + 8 - 2, FS, f"{k + 1:02d}", t["dim"])
        if k == play:                                               # the playhead: bar + arrow, the face lit in ACCENT
            c.playhead(x, y, 24, 28, fill=p[k] == "1")
            if p[k] == "1":
                c.text_c(x + 12, y + 8 - 2, FS, f"{k + 1:02d}", t["ink"])
            else:
                c.text_c(x + 12, y + 8 - 2, FS, f"{k + 1:02d}", t["accent"])
        if k == sel_step:                                           # the edit cursor: TEXT brackets, never the playhead
            c.brackets(x - 2, y - 2, 28, 32, 6, t["text"])
    c.text(8, 133, FS, "PLAY", t["accent"]); c.rect(8 + FS.width("PLAY") + 4, 140, 8, 2, t["accent"])
    c.text(50, 133, FS, "EDIT", t["text"]); c.brackets(50 + FS.width("EDIT") + 4, 138, 6, 6, 2, t["text"])
    for k in range(4):                                              # the page lamps
        c.rect(96 + k * 12, 138, 8, 4, t["accent"] if k == 0 else c.h["seg_off"])
    for i, (lab, val, lit) in enumerate([("VEL", "112", 8), ("PITCH", "+2", 6), ("CHOKE", "HAT", 3), ("SWING", "58%", 5)]):
        x = 4 + i * 58
        c.panel(x, 150, 56, 70, rivets=True)
        c.text_c(x + 28, 156 - 2, FS, lab, t["mid"])
        c.panel(x + 6, 170, 44, 20, inset=True)
        c.text_c(x + 28, 170 + 10 - 5 - 5, FM, val, t["accent"] if i == 0 else t["theme"])
        c.gauge(x + 6, 198, 44, 8, 8, lit, hot=i == 0)
    footer(c, [("SHIFT", "FILL"), ("OCT", "PAGE")])
    return c


def chop_list(pal="BUNKER"):
    c = Canvas(pal)
    t = c.t
    header(c, "PT1 S2")
    c.panel(10, 30, 220, 72, inset=True)                            # the scope well
    gr = mix(t["bg"], t["accent"], 28)
    for x in range(12 + 27, 228, 27):
        for y in range(32, 100, 2):
            c.pset(x, y, gr)
    for y in (48, 66, 84):
        for x in range(12, 228, 2):
            c.pset(x, y, gr)
    rnd = 0x1234
    for i in range(216):                                            # a made-up break: transients, decays
        x = 12 + i
        ph = i % 54
        env = math.exp(-ph / 14.0) * (1.0 if (i // 54) % 2 == 0 else 0.7)
        rnd = (rnd * 1103515245 + 12345) & 0x7FFFFFFF
        a = int(30 * (0.25 + 0.75 * env) * (0.6 + 0.4 * ((rnd >> 16) & 255) / 255))
        c.rect(x, 66 - a, 1, 2 * a, t["theme"] if 54 <= i < 108 else mix(t["bg"], t["theme"], 45))
    for xm, lab in ((66, "A"), (120, "B")):                         # loop brackets
        c.rect(xm, 32, 1, 68, t["text"])
        c.rect(xm - 3 if lab == "B" else xm, 32, 4, 1, t["text"]); c.rect(xm - 3 if lab == "B" else xm, 99, 4, 1, t["text"])
        c.rect(xm - 8 if lab == "B" else xm + 2, 33, 7, 9, t["text"])
        c.text(xm - 7 if lab == "B" else xm + 3, 33 - 4, FS, lab, t["ink"])
    c.rect(92, 32, 1, 68, t["accent"]); c.rect(88, 66, 9, 1, t["accent"])          # the crosshair
    c.text(14, 88 - 3, FS, "C07", t["accent"])
    title_plate(c, 106, "MAGAZINE \xb7 32 CHOPS", "07/32")
    rows = [("05", "KICK HIT", "0.18"), ("06", "SNARE CRACK", "0.21"), ("07", "BREAK BAR 2", "0.42"),
            ("08", "HAT RIDE", "0.09"), ("09", "VOX STAB", "0.33")]
    brass, brass_dk = mix(t["theme"], t["text"], 20), mix(t["theme"], t["bg"], 45)
    for k, (n, name, sec) in enumerate(rows):
        y = 126 + k * 19
        cur = n == "07"
        # the cartridge: rim, case, shoulder, tip
        c.rect(8, y + 2, 3, 14, brass_dk)
        c.rect(11, y + 3, 36, 12, brass if cur else mix(t["theme"], t["bg"], 55))
        c.rect(11, y + 13, 36, 2, brass_dk)
        c.text(15, y + 9 - 3 - 5 - 1, FS, n, t["ink"])
        for j in range(6):                                          # the tip, pointed
            c.rect(47 + j, y + 3 + j // 2, 1, 12 - j, c.h["edge_lt"] if cur else c.h["rivet_dk"])
        c.text(60, y + 9 - 3 - 5 - 1, FS, name, t["text"] if cur else t["mid"])
        c.text_r(222, y + 9 - 3 - 5 - 1, FS, sec + "S", t["theme"] if cur else t["dim"])
        if cur:
            c.brackets(4, y, 232, 18, 6, t["accent"])
    footer(c, [("PLAY", "FIRE"), ("SHIFT", "CHOP")])
    return c


FIFTHS = ["C", "G", "D", "A", "E", "B", "F#", "C#", "G#", "D#", "A#", "F"]


def chord_radar(pal="BUNKER"):
    c = Canvas(pal)
    t = c.t
    header(c, "PT4 CHRD")
    c.panel(4, 30, 232, 154, inset=True)
    c.text(10, 32 - 12 + 2, FL, "Cm7", t["accent"])                 # COUNTER-16 (- = minor)
    c.text_r(230, 34, FS, "KEY C  MINOR", t["mid"])
    c.text_r(230, 46, FS, "VOICE 3 \xb7 INV 1", t["dim"])
    cx, cy, R = 148, 120, 50
    ring = mix(t["bg"], t["accent"], 30)
    for r in (R, R * 2 // 3, R // 3):
        n = int(2 * math.pi * r)
        for k in range(n):
            if k % 2 == 0:
                a = 2 * math.pi * k / n
                c.pset(cx + round(r * math.cos(a)), cy + round(r * math.sin(a)), ring)
    for k in range(12):
        a = 2 * math.pi * k / 12 - math.pi / 2
        c.line(cx, cy, cx + round(R * math.cos(a)), cy + round(R * math.sin(a)), mix(t["bg"], t["accent"], 14))
    sw = math.radians(-60)                                          # the sweep and its trail
    for d in range(18):
        a = sw - math.radians(d * 2)
        c.line(cx, cy, cx + round(R * math.cos(a)), cy + round(R * math.sin(a)), mix(t["bg"], t["accent"], 70 - d * 3))
    scale = {"C", "D", "D#", "F", "G", "G#", "A#"}
    chord = ["C", "D#", "G", "A#"]
    pos = {}
    for k, n in enumerate(FIFTHS):
        a = 2 * math.pi * k / 12 - math.pi / 2
        pos[n] = (cx + round(R * 0.82 * math.cos(a)), cy + round(R * 0.82 * math.sin(a)))
        lx, ly = cx + round((R + 11) * math.cos(a)), cy + round((R + 11) * math.sin(a))
        c.text_c(lx, ly - 10, FS, n, t["text"] if n in chord else t["mid"] if n in scale else t["dim"])
        if n in scale and n not in chord:
            c.rect(pos[n][0] - 1, pos[n][1] - 1, 3, 3, mix(t["bg"], t["accent"], 55))
    pts = [pos[n] for n in sorted(chord, key=FIFTHS.index)]
    for i in range(len(pts)):
        c.line(*pts[i], *pts[(i + 1) % len(pts)], t["accent"])
    for x, y in pts:
        c.rect(x - 2, y - 2, 5, 5, t["accent"]); c.pset(x - 2, y - 2, t["bg"]); c.pset(x + 2, y + 2, mix(t["accent"], t["bg"], 40))
    for k, deg in enumerate(["I", "II", "III", "IV", "V", "VI", "VII"]):   # the degree tags
        y = 62 + k * 16
        on = deg == "I"
        c.rect(10, y, 30, 13, t["theme"] if on else c.h["seg_off"])
        c.text_c(25, y + 6 - 3 - 5 - 1 + 1, FS, deg, t["ink"] if on else t["mid"])
    for i, (lab, val, lit) in enumerate([("MODE", "AUTO", 6), ("STRUM", "UP", 4), ("RATE", "1/16", 5), ("BASS", "808", 7)]):
        x = 4 + i * 58
        c.panel(x, 188, 56, 34, rivets=True)
        c.text_c(x + 28, 191 - 2, FS, lab, t["mid"])
        c.text_c(x + 28, 200 - 2, FS, val, t["theme"])
        c.gauge(x + 6, 212, 44, 5, 8, lit)
    footer(c, [("HOLD", "LATCH"), ("SHIFT", "TYPE")])
    return c


def mixer(pal="BUNKER"):
    """levels in dB: the bar height is hud_db_lit (10 segments over -60..0 dB, 6 dB each), the scale at the left
    names the dB of every second segment, the number under each strip is the level, the state is a word"""
    c = Canvas(pal)
    t = c.t
    header(c, "MIXER")
    title_plate(c, 30, "LEVELS \xb7 dB", "MASTER -3 dB")
    chans = [("KCK", -6, ""), ("SNR", -12, ""), ("HAT", -24, ""), ("PRC", -18, "MUTE"), ("CH1", -9, ""),
             ("CH2", -48, ""), ("CHD", -3, "SOLO"), ("BAS", 0, "CLIP")]
    gx, gy, gh, n = 0, 62, 112, 10
    pitch = (gh + 1) // n
    for db in (0, -12, -24, -36, -48, -60):                         # the scale: the top of the segment for that level
        k = (db - HUD_DB_MIN) * n // 60 - 1
        yy = gy + gh - (k + 1) * pitch + 1 if db > HUD_DB_MIN else gy + gh - 4
        c.text_r(19, yy - 8, FS, "0dB" if db == 0 else str(db), t["mid"])
    for i, (nm, db, st) in enumerate(chans):
        x = 22 + i * 27
        c.panel(x, 50, 26, 170, rivets=True)
        c.panel(x + 4, 60, 18, 116, inset=True)
        muted = st == "MUTE"
        c.gauge_db(x + 6, gy, 14, gh, n, HUD_DB_MIN if muted else db, vert=True)
        c.text_c(x + 13, 178, FS, nm, t["text"])
        c.text_c(x + 13, 187, FS, f"{db}", t["dim"] if muted else t["theme"] if db < 0 else t["rec"])
        if st == "MUTE":                                            # the state plates span the whole strip (24 px): "MUTE" is 23 px wide
            c.rect(x + 1, 199, 24, 12, t["bg"])
            c.hazard(x + 1, 199, 24, 2, t["rec"], t["bg"])
            c.hazard(x + 1, 209, 24, 2, t["rec"], t["bg"])
            c.text_c(x + 13, 196, FS, "MUTE", t["rec"])
        elif st == "CLIP":
            c.rect(x + 1, 199, 24, 12, t["rec"])
            c.text_c(x + 13, 196, FS, "CLIP", t["ink"])
        elif st == "SOLO":
            c.rect(x + 1, 199, 24, 12, t["accent"])
            c.text_c(x + 13, 196, FS, "SOLO", t["ink"])
            c.brackets(x - 1, 49, 28, 172, 8, t["accent"])
    footer(c, [("SHIFT", "SOLO"), ("REC", "MUTE")])
    return c


def fonts_sheet(pal="BUNKER"):
    t = gp.derive(next(p for p in gp.PALETTES if p[0] == pal))[1]
    W, H = 360, 330
    im = Image.new("RGB", (W, H), rgb(t["bg"]))
    px = im.load()

    def draw(x, y, f, s, fg):
        for ch in s:
            rows, top, adv = f.glyph(ch)
            for j, r in enumerate(rows):
                for i, v in enumerate(r):
                    if v and x + i < W and y + top + j < H:
                        px[x + i, y + top + j] = rgb(mix(t["bg"], fg, CURVE_DARK[v] * 100 // 255))
            x += adv
    draw(6, 2, FS, "STENCIL-7  (AF_S, 5X7)", t["mid"])
    draw(6, 16, FS, " !\"#$%&'()*+,-./0123456789:;<=>?", t["text"])
    draw(6, 30, FS, "@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`{|}~ \xb0\xb7\xa9\xc4\xd6\xdc\x85", t["text"])
    draw(6, 48, FS, "STENCIL-7 HEAVY  (AF_M, 7X10)", t["mid"])
    draw(6, 64, FM, "0123456789 ABCDEFGHIJKLM", t["theme"])
    draw(6, 84, FM, "NOPQRSTUVWXYZ +-./%:#?!", t["theme"])
    draw(6, 106, FS, "COUNTER-16  (AF_L, 10X16, TWO-TONE)", t["mid"])
    draw(6, 110, FL, "0123456789+-./:%#", t["theme"])
    draw(6, 142, FL, "ABCDEFGHIJKLMNOPQRS", t["accent"])
    draw(6, 174, FL, "TUVWXY C-7 092", t["text"])
    draw(6, 196, FS, "LOWERCASE: abcdefghijklmnopqrstuvwxyz  Cm7 CM7 Bb B\xe9 \xc7a \u4e2d", t["text"])
    draw(6, 210, FM, "Cm7 CM7 Bb Cafe_Kick", t["theme"])
    draw(6, 232, FL, "Cm7 Bb", t["accent"])
    draw(6, 272, FM, "NM0O17 nm0o17", t["text"])
    draw(170, 272, FL, "NM0O17", t["text"])
    draw(6, 312, FS, "COUNTER-16: digits, BPM, chord roots only; words in STENCIL-7", t["mid"])
    return im


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "docs" / "hud-preview")
    out.mkdir(parents=True, exist_ok=True)
    screens = {"splash": splash, "beat_grid": beat_grid, "chop_list": chop_list, "chord_radar": chord_radar,
               "mixer": mixer}
    for name, fn in screens.items():
        fn("BUNKER").save(out / f"{name}.png")
        print(out / f"{name}.png")
    beat_grid("BUNKER", sel_step=10, play=10).save(out / "beat_grid_same.png")      # cursor and playhead on one step
    print(out / "beat_grid_same.png")
    sheet = Image.new("RGB", (3 * 248 + 8, 2 * 248 + 8), (40, 40, 40))
    for i, pal in enumerate(("BUNKER", "NIGHTSCOPE", "DUSTBOWL")):
        for j, fn in enumerate((beat_grid, chord_radar)):
            cnv = fn(pal)
            cnv.save(out / f"_tmp.png")
            sheet.paste(cnv.im, (8 + i * 248, 8 + j * 248))
    for f in out.glob("_tmp*.png"):
        f.unlink()
    sheet.save(out / "palettes.png")
    print(out / "palettes.png")
    fs = fonts_sheet()
    fs.resize((fs.width * 2, fs.height * 2), Image.NEAREST).save(out / "fonts.png")
    print(out / "fonts.png")


if __name__ == "__main__":
    main()
