#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DEAF: the felucca-bsp files with DEAF's patches applied, outside the submodule.

  bsp_patch.py [OUT]        (default build/bsp)

Writes to OUT only the files firmware/bsp-patches/*.patch change (unified diffs, paths relative to the bsp root:
a/chip/ota.c; applied in name order to the submodule's copy). Only those: a header there and in firmware/bsp/chip
both would be two files to #pragma once; the patched files' own includes find the rest through the include path. The submodule itself is never written. tools/build.py
and tests/run_tests.sh put OUT/chip before firmware/bsp/chip, so a patched file wins. Each hunk must match exactly
(context and removed lines); a patch that does not apply stops the build. docs/DEAF-BSP.md says what each changes.
"""
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HUNK = re.compile(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@")


def apply(text, patch, name):
    """the unified diff `patch` applied to `text` (both LF); SystemExit when a hunk does not match"""
    src = text.split("\n")
    out, at = [], 0
    lines = patch.split("\n")
    i = 0
    while i < len(lines) and not lines[i].startswith("@@"):
        i += 1
    while i < len(lines):
        m = HUNK.match(lines[i])
        if not m:
            i += 1
            continue
        start = int(m.group(1)) - 1 if int(m.group(2) or 1) else int(m.group(1))
        i += 1
        old, new = [], []
        while i < len(lines) and not lines[i].startswith("@@"):
            l = lines[i]
            if l.startswith("\\"):
                pass
            elif l.startswith(" ") or l == "":
                if i == len(lines) - 1 and l == "":
                    break
                old.append(l[1:]); new.append(l[1:])
            elif l.startswith("-"):
                old.append(l[1:])
            elif l.startswith("+"):
                new.append(l[1:])
            i += 1
        if src[start:start + len(old)] != old:
            raise SystemExit(f"bsp_patch: {name}: a hunk at line {start + 1} does not match the bsp file")
        if start < at:
            raise SystemExit(f"bsp_patch: {name}: overlapping hunks")
        out += src[at:start] + new
        at = start + len(old)
    return "\n".join(out + src[at:])


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "bsp"
    bsp = ROOT / "firmware" / "bsp"
    if not (bsp / "chip").is_dir():
        raise SystemExit("bsp_patch: firmware/bsp is empty (git submodule update --init)")
    if out.exists():
        shutil.rmtree(out)
    for p in sorted((ROOT / "firmware" / "bsp-patches").glob("*.patch")):
        diff = p.read_text(encoding="utf-8").replace("\r\n", "\n")
        files = re.findall(r"^\+\+\+ b/(\S+)", diff, re.M)
        parts = re.split(r"^(?=--- a/)", diff, flags=re.M)
        for f, part in zip(files, [x for x in parts if x.startswith("--- a/")]):
            target = out / f
            text = (target if target.exists() else bsp / f).read_text(encoding="utf-8").replace("\r\n", "\n")
            target.parent.mkdir(parents=True, exist_ok=True)
            with open(target, "w", encoding="utf-8", newline="\n") as fo:   # (LF on every OS)
                fo.write(apply(text, part, f"{p.name} {f}"))
        print(f"bsp_patch: {p.name}: {', '.join(files)}")


if __name__ == "__main__":
    main()
