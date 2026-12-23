#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 DEAF contributors
"""Pre-renders the RANGE zombies as shaded, "3D-looking" 2-bit sprites -> tools/zombie_frames.py (committed).

Nothing is taken from any game. The zombie is a small clay-style model of our own (ellipsoids and limbs made of
spheres), posed by hand, lit from the upper left, ray-cast orthographically (camera pitched 18 degrees down) at 4x
supersampling and reduced to the three body tones of a 2 bpp sprite (1 lit, 2 shadow, 3 the dark outline/sockets;
the lit/shadow border is dithered so a round shape reads as round), plus a depth-edge pass that darkens the edge of a
limb in front of the body. That is the same trick the classic shooters used (render a sculpted model, keep the sprite),
done with our own model.

Frames per zombie kind (16 x 26 px): 0 idle, 1 hit (flinch), 2 reeling back, 3 falling, 4 lying on the floor. Kind A
shambles with its left foot forward, kind B with its right and both arms up. GORE: a red overlay (3 tones: bright,
mid, dark) with the spray, the chunks and the pool for frames 1..4.

Needs numpy; dev-only (the build reads the committed zombie_frames.py).  Usage: render_zombies.py [--png sheet.png]"""
import argparse
import math
import random
from pathlib import Path

import numpy as np

W, H, S = 16, 26, 4
PITCH = math.radians(18)
LIGHT = np.array([-0.55, 0.60, 0.58])
LIGHT = LIGHT / np.linalg.norm(LIGHT)


def rot(rx=0.0, ry=0.0, rz=0.0):
    a, b, c = math.radians(rx), math.radians(ry), math.radians(rz)
    X = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
    Y = np.array([[math.cos(b), 0, math.sin(b)], [0, 1, 0], [-math.sin(b), 0, math.cos(b)]])
    Z = np.array([[math.cos(c), -math.sin(c), 0], [math.sin(c), math.cos(c), 0], [0, 0, 1]])
    return Z @ X @ Y


class Prim:
    def __init__(self, c, r, alb=1.0, kind="skin", R=None):
        self.c, self.r, self.alb, self.kind = np.array(c, float), np.array(r, float), alb, kind
        self.R = np.eye(3) if R is None else R


def limb(a, b, r0, r1, alb, kind, n=7):
    a, b = np.array(a, float), np.array(b, float)
    return [Prim(a + (b - a) * (i / (n - 1)), [r0 + (r1 - r0) * i / (n - 1)] * 3, alb, kind) for i in range(n)]


def figure(p):
    """p: dict of pose joints (body space: x right, y up, z toward the viewer, feet at y = 0)"""
    prims = []
    head = np.array(p["head"], float)
    hr = p.get("hr", 2.8)
    prims.append(Prim(p["pelvis"], [3.0, 2.6, 2.2], 0.55, "pants"))
    prims.append(Prim(p["chest"], [3.7, 5.0, 2.6], 0.80, "shirt", rot(*p.get("chest_rot", (0, 0, 0)))))
    prims.append(Prim(head, [hr, hr * 1.1, hr * 0.95], 1.0, "skin", rot(*p.get("head_rot", (0, 0, 0)))))
    f = head + rot(*p.get("head_rot", (0, 0, 0))) @ np.array([0, -0.3, hr * 0.9])      # the face: sockets and mouth
    for sx in (-1, 1):
        prims.append(Prim(f + rot(*p.get("head_rot", (0, 0, 0))) @ np.array([sx * 1.25, 1.0, 0.1]), [0.75, 0.7, 0.5], 0, "dark"))
    prims.append(Prim(f + rot(*p.get("head_rot", (0, 0, 0))) @ np.array([0.1, -1.5, 0.0]), [1.2, 0.8, 0.5], 0, "dark"))
    for side in ("l", "r"):
        sh, el, ha = p["sh" + side], p["el" + side], p["ha" + side]
        prims += limb(sh, el, 1.7, 1.4, 0.8, "shirt")
        prims += limb(el, ha, 1.4, 1.2, 1.0, "skin")
        prims.append(Prim(ha, [1.4, 1.4, 1.4], 1.0, "skin"))
        hip, kn, ft = p["hip" + side], p["kn" + side], p["ft" + side]
        prims += limb(hip, kn, 1.9, 1.6, 0.55, "pants")
        prims += limb(kn, ft, 1.6, 1.4, 0.55, "pants")
        prims.append(Prim(np.array(ft) + [0, 0, 0.9], [1.4, 0.8, 2.0], 0.4, "pants"))
    return prims


def transform(prims, R, t):
    out = []
    for q in prims:
        out.append(Prim(R @ q.c + t, q.r, q.alb, q.kind, R @ q.R))
    return out


def render(prims):
    """-> (tone grid H x W of 0..3, depth grid) for a model already in view space (y up, +z at the viewer)"""
    w, h = W * S, H * S
    xs = (np.arange(w) + 0.5) / S - W / 2
    ys = (H - (np.arange(h) + 0.5) / S)                    # y up, row 0 at the top of the cell
    X, Y = np.meshgrid(xs, ys)
    zbuf = np.full((h, w), -1e9)
    val = np.zeros((h, w))
    mat = np.zeros((h, w), dtype=np.int8)
    codes = {"skin": 1, "shirt": 2, "pants": 3, "dark": 4}
    for q in prims:
        o = np.stack([X, Y, np.zeros_like(X)], -1) - q.c      # ray origin at z = 0, direction +z, in the prim frame
        loc = o @ q.R / q.r                                   # (R^T o) / r  (rows are vectors)
        a = (1.0 / q.r) ** 2                                  # unit along z in prim frame: d = R^T (0,0,1)
        d = (q.R.T @ np.array([0, 0, 1.0])) / q.r
        A = float(d @ d)
        B = 2 * (loc @ d)
        C = (loc * loc).sum(-1) - 1
        disc = B * B - 4 * A * C
        hit = disc >= 0
        zt = np.where(hit, (-B + np.sqrt(np.where(hit, disc, 0))) / (2 * A), -1e9)   # the nearer to the viewer (+z)
        upd = hit & (zt > zbuf)
        if not upd.any():
            continue
        P = loc + zt[..., None] * d                           # the hit in the prim's unit-sphere frame
        n_loc = P / q.r                                        # gradient of the ellipsoid: P / r (P is already /r) -> / r again
        n = (n_loc @ q.R.T)
        n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-9
        lam = np.clip(n @ LIGHT, 0, 1)
        v = (0.10 + 0.95 * lam ** 0.85) * (q.alb if q.kind != "dark" else 0.0)
        zbuf = np.where(upd, zt, zbuf)
        val = np.where(upd, v, val)
        mat = np.where(upd, codes[q.kind], mat)
    return zbuf, val, mat


BAYER = np.array([[0, 2], [3, 1]]) / 4.0 + 0.125


def to_tones(zbuf, val, mat):
    cover = (mat > 0).reshape(H, S, W, S).mean(axis=(1, 3))
    opaque = cover >= 0.5
    n = np.maximum((mat > 0).reshape(H, S, W, S).sum(axis=(1, 3)), 1)
    shade = (val * (mat > 0)).reshape(H, S, W, S).sum(axis=(1, 3)) / n
    dark = ((mat == 4).reshape(H, S, W, S).sum(axis=(1, 3)) / n) > 0.45
    depth = (np.where(mat > 0, zbuf, 0)).reshape(H, S, W, S).sum(axis=(1, 3)) / n
    g = np.zeros((H, W), dtype=int)
    for y in range(H):
        for x in range(W):
            if not opaque[y, x]:
                continue
            s = shade[y, x]
            th = BAYER[y & 1, x & 1] * 0.22
            g[y, x] = 3 if dark[y, x] or s < 0.12 else 2 if s + th * 0.3 < 0.36 else 1 if s + th * 0.3 > 0.56 else (1 if th > 0.12 + 0.5 * (0.56 - s) else 2)
    # depth edges: a pixel much farther back than a neighbour in front of it becomes the dark outline tone
    out = g.copy()
    for y in range(H):
        for x in range(W):
            if not opaque[y, x]:
                continue
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                yy, xx = y + dy, x + dx
                if 0 <= yy < H and 0 <= xx < W and opaque[yy, xx] and depth[yy, xx] - depth[y, x] > 2.2:
                    out[y, x] = 3
                    break
    # the silhouette: a one pixel dark border drawn inside the cell where the figure meets transparency
    res = out.copy()
    for y in range(H):
        for x in range(W):
            if out[y, x] and any(not (0 <= y + dy < H and 0 <= x + dx < W and out[y + dy, x + dx])
                                 for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                res[y, x] = 3 if out[y, x] != 1 or (x + y) % 2 == 0 else 2
    return res


# ------------------------------------------------------------------ poses
def pose(**k):
    base = dict(pelvis=(0, 11.2, 0), chest=(0, 16.4, 0.3), head=(0, 22.2, 0.8),
                shl=(-4.2, 18.2, 0), shr=(4.2, 18.2, 0),
                hipl=(-1.9, 10.2, 0), hipr=(1.9, 10.2, 0))
    base.update(k)
    return base


IDLE_A = pose(chest=(0.3, 16.4, 0.9), head=(-0.4, 22.0, 2.0), head_rot=(15, 0, -10), chest_rot=(14, 0, 0),
              ell=(-6.6, 15.0, 3.2), hal=(-7.3, 14.4, 7.8), shl=(-4.2, 18.2, 0.5), shr=(4.2, 18.2, 0.5),
              elr=(7.0, 16.0, 3.6), har=(8.6, 15.6, 8.2),
              knl=(-2.2, 5.6, 1.8), ftl=(-2.4, 0.9, 2.2), knr=(2.0, 5.4, -0.6), ftr=(2.1, 0.9, -1.4))
IDLE_B = pose(chest=(-0.2, 16.4, 0.9), head=(0.5, 21.8, 2.0), head_rot=(18, 0, 12), chest_rot=(12, 0, 0),
              ell=(-6.8, 17.8, 3.0), hal=(-7.6, 19.6, 7.4), shl=(-4.2, 18.2, 0.5), shr=(4.2, 18.2, 0.5),
              elr=(6.8, 18.4, 3.2), har=(8.0, 20.4, 7.8),
              knl=(-2.0, 5.4, -0.5), ftl=(-2.1, 0.9, -1.6), knr=(2.3, 5.6, 1.8), ftr=(2.4, 0.9, 2.2))
HIT = pose(chest=(0, 16.6, 1.6), head=(0, 22.6, -0.6), head_rot=(-30, 20, 14), chest_rot=(-10, 0, 0),
           ell=(-7.2, 20.8, 0.6), hal=(-9.2, 24.0, 0.5), elr=(7.6, 20.4, 0.6), har=(9.6, 23.4, 0.4),
           knl=(-2.2, 5.6, 1.2), ftl=(-2.5, 0.9, 1.0), knr=(2.2, 5.4, 0.4), ftr=(2.6, 0.9, 0.0))
REEL = pose(chest=(0, 16.0, 0.0), head=(0, 22.0, -0.8), head_rot=(-25, -15, -16), chest_rot=(-14, 0, 6),
            ell=(-7.0, 17.0, -1.0), hal=(-8.8, 20.4, -2.0), elr=(7.2, 17.4, -0.6), har=(9.4, 21.0, -1.6),
            knl=(-2.3, 5.7, 2.2), ftl=(-2.2, 0.9, 1.4), knr=(1.9, 5.5, 2.8), ftr=(1.8, 0.9, 0.0))
LIMP = pose(chest=(0, 16.0, 0.0), head=(0, 22.0, -0.6), head_rot=(-30, 0, 10),
            ell=(-6.0, 15.0, -1.6), hal=(-7.4, 12.2, -2.4), elr=(6.4, 15.6, -1.0), har=(7.8, 13.0, -2.0),
            knl=(-2.2, 5.6, 2.0), ftl=(-2.3, 0.9, 0.8), knr=(2.0, 5.4, 1.6), ftr=(2.2, 0.9, 0.2))
FLOP = pose(chest=(0, 16.0, 0.0), head=(0, 22.2, -0.4), head_rot=(-20, 0, 22),
            ell=(-6.8, 15.6, 0.6), hal=(-9.4, 14.4, 0.2), elr=(6.8, 15.2, 0.2), har=(9.0, 14.6, 1.0),
            knl=(-2.3, 5.3, 2.4), ftl=(-3.0, 0.9, 0.2), knr=(2.1, 5.2, 1.6), ftr=(3.4, 0.9, -0.4))


def frame(p, ry=0, rx=0, rz=0, dx=0.0, dy=0.0, pitch=10):
    R = rot(0, ry, 0) @ rot(rx, 0, rz)                       # body spin, lean/fall about the feet
    P = transform(figure(p), R, np.array([0, 0, 0.0]))
    cam = rot(rx=pitch)                         # the camera looks down from above: pitch the world
    P = transform(P, cam, np.array([dx, dy, 0.0]))
    zbuf, val, mat = render(P)
    return to_tones(zbuf, val, mat)


def align(g, ymax=H - 1):
    """slide the figure so its lowest pixel sits at the box floor and its centre of mass at x = 8"""
    ys, xs = np.nonzero(g)
    dy = ymax - ys.max()
    dx = int(round(W / 2 - xs.mean()))
    out = np.zeros_like(g)
    for y, x in zip(ys, xs):
        yy, xx = y + dy, x + dx
        if 0 <= yy < H and 0 <= xx < W:
            out[yy, xx] = g[y, x]
    return out


def gore(seed, spec):
    rnd = random.Random(seed)
    g = np.zeros((H, W), dtype=int)
    for (cx, cy, rad, n, t) in spec:
        for _ in range(n):
            x = int(round(cx + rnd.uniform(-rad, rad)))
            y = int(round(cy + rnd.uniform(-rad, rad)))
            if 0 <= x < W and 0 <= y < H:
                g[y, x] = t
    return g


def blob(g, cx, cy, rx, ry, t):
    for y in range(H):
        for x in range(W):
            if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1:
                g[y, x] = t


def make():
    # (pose, body spin about the vertical, lean back, lean sideways, shift)
    zs = {
        "A": [frame(IDLE_A), frame(HIT, ry=28, rx=-6, rz=6), frame(REEL, ry=-18, rx=-22, rz=10),
              frame(LIMP, ry=-25, rx=-34, rz=46, pitch=14), frame(FLOP, ry=0, rx=-90, rz=0, pitch=36)],
        "B": [frame(IDLE_B)],
    }
    zs["B"] += zs["A"][1:]
    zs = {k: [align(g) if i else g for i, g in enumerate(v)] for k, v in zs.items()}
    # idle frames keep their feet where they are (aligned to the box bottom too, for the same ground line)
    zs = {k: [align(g) if i == 0 else g for i, g in enumerate(v)] for k, v in zs.items()}
    G = []
    g1 = gore(5, [(10, 11, 3.2, 9, 1), (12, 9, 3.5, 6, 2), (13, 13, 3, 5, 3)])
    g1[9:11, 10:12] = 1
    g2 = gore(9, [(11, 8, 5.0, 9, 2), (4, 10, 3.6, 7, 3), (12, 15, 4, 6, 1)])
    g2[7:9, 12:14] = 1
    g2[11:13, 3:5] = 2
    g3 = gore(11, [(8, 20, 7, 10, 2), (13, 22, 3, 5, 3), (3, 21, 3, 4, 1)])
    g3[19:21, 12:14] = 3
    g4 = np.zeros((H, W), dtype=int)
    blob(g4, 8, 23.2, 7.2, 2.2, 3)
    blob(g4, 8, 23.2, 5.2, 1.4, 2)
    g4[22, 6:8] = 1
    g4[24, 11:13] = 1
    gs = [np.zeros((H, W), dtype=int), g1, g2, g3, g4]
    return zs, gs


def rows(g, mask=None):
    return ["".join(".123"[v] for v in r) for r in g]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--png")
    ap.add_argument("--out", default=str(Path(__file__).with_name("zombie_frames.py")))
    a = ap.parse_args()
    zs, gs = make()
    L = ['# SPDX-License-Identifier: GPL-3.0-only',
         '# Copyright (C) 2026 DEAF contributors',
         '"""GENERATED by tools/render_zombies.py: the pre-rendered zombie frames (16 x 26, tones . 1 2 3). Do not edit."""',
         'ZOMBIE_FRAMES = {']
    for k, v in zs.items():
        L.append(f'    "{k}": [')
        for g in v:
            L.append("        [" + ",\n         ".join(repr(r) for r in rows(g)) + "],")
        L.append("    ],")
    L.append("}")
    L.append("GORE_FRAMES = [")
    for g in gs:
        L.append("    [" + ",\n     ".join(repr(r) for r in rows(g)) + "],")
    L.append("]")
    Path(a.out).write_text("\n".join(L) + "\n")
    if a.png:
        from PIL import Image
        zc = {0: (40, 40, 40), 1: (230, 225, 190), 2: (130, 130, 100), 3: (20, 20, 14)}
        gc = {0: None, 1: (255, 90, 60), 2: (200, 30, 20), 3: (110, 10, 10)}
        n = 5
        sc = 8
        im = Image.new("RGB", ((W + 2) * n * sc, (H + 2) * 4 * sc), (40, 40, 40))
        for row, key in enumerate(("A", "B")):
            for i in range(n):
                for y in range(H):
                    for x in range(W):
                        c = zc[zs[key][i][y, x]] if zs[key][i][y, x] else (40, 40, 40)
                        if gs[i][y, x]:
                            c = gc[gs[i][y, x]]
                        for yy in range(sc):
                            for xx in range(sc):
                                im.putpixel((i * (W + 2) * sc + x * sc + xx, (row * (H + 2) + y) * sc + yy), c)
        im.save(a.png)


if __name__ == "__main__":
    main()
