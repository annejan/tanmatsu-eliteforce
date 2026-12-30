#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
"""Writes components/engine/psram/functions.txt: the functions that the PC build is busiest in, for the badge's PSRAM.

    hot-functions.py <KB> <application.elf of the badge> <file of host/sample.h>...

Takes them in the order of their share of the instructions, until their sizes on the badge fill <KB>.
"""
import collections
import re
import subprocess
import sys

room, elf, files = int(sys.argv[1]) * 1024, sys.argv[2], sys.argv[3:]
size = collections.defaultdict(int)
for l in subprocess.run(["nm", "-S", elf], capture_output=True, text=True).stdout.splitlines():
    w = l.split()
    if len(w) == 4 and w[2] in "tTwW":
        size[re.sub(r"\.(isra|constprop|part|cold).*", "", w[3])] += int(w[1], 16)
FROM = [("components/softgl", "softgl"), ("/sp/sp_bridge", "bridge"), ("/sp/sp_ui_bridge", "bridge"), ("/cut_efgame/src/ui/ui_", "ui"),
        ("/cut_efgame/", "game"), ("/cut/", "engine")]
share = collections.Counter()
for name in files:
    maps, hits, base = [], collections.Counter(), {}
    for l in open(name):
        w = l.split()
        if w[0] == "map":
            lo, hi = (int(x, 16) for x in w[1].split("-"))
            maps.append((lo, hi, w[6]))
            base[w[6]] = min(base.get(w[6], lo), lo)
        elif w[0] != "frames":
            hits[int(w[0], 16)] += 1
    by, total = collections.defaultdict(collections.Counter), sum(hits.values())
    for h, c in hits.items():
        for lo, hi, f in maps:
            if lo <= h < hi:
                by[f][h - (base[f] if ".so" in f else 0)] += c
                break
    for f, at in by.items():
        if "/lib" in f and "libef" not in f:
            continue
        a = list(at)
        out = subprocess.run(["addr2line", "-f", "-e", f] + [hex(x) for x in a], capture_output=True, text=True).stdout.split("\n")
        for k, x in enumerate(a):
            lib = next((v for s, v in FROM if s in out[2 * k + 1]), None)
            if lib and lib != "ui":
                share[(lib, re.sub(r"\.(isra|constprop|part|cold).*", "", out[2 * k]))] += at[x] / total / len(files)
used, lines, seen = 0, [], 0.0
for (lib, fn), s in share.most_common():
    if fn not in size or (lib == "softgl" and fn.startswith(("raster", "span"))):
        continue
    if used + size[fn] > room or s < 1e-5:
        continue
    used += size[fn]
    seen += s
    lines.append(f"{lib} {fn}")
print("# The functions that run from PSRAM, busiest first (tools/hot-functions.py; port/ef_psram.c).")
print("\n".join(lines))
maths = "sinf cosf sqrtf atan2f acosf asinf atanf floorf ceilf fabsf powf expf logf fmodf tanf".split()
print("\n".join(f"maths {m}" for m in maths))
print(f"{len(lines)} functions, {used} bytes, {seen:.1%} of the instructions in the files", file=sys.stderr)
