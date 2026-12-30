#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
"""The table of tools/lines.sh: lines of data from PSRAM a picture, by function and by place."""
import collections
import subprocess
import sys

KIND = ("read", "write", "memset", "copy from", "copy to")
by = collections.defaultdict(list)
for l in open(sys.argv[1]):
    w = l.split()
    if w[0] == "frames":
        frames, l1, l2 = int(w[1]), int(w[3]), int(w[5])
    else:
        by[w[0]].append((w[1], int(w[2]), int(w[4]), int(w[5])))
fun, place = collections.Counter(), collections.Counter()
for f, sites in by.items():
    out = subprocess.run(["addr2line", "-Cfe", f] + [hex(int(s[0], 16) - 1) for s in sites], capture_output=True, text=True).stdout.split("\n")
    for i, (_, k, a, b) in enumerate(sites):
        name, at = out[2 * i][:60], out[2 * i + 1].rsplit("/", 1)[-1].split(" ")[0]
        fun[name] += b
        place[f"{name} {at} {KIND[k]}"] += b
print(f"{frames} pictures; lines a picture: L1 {l1 / frames:.0f}, L2 {l2 / frames:.0f}")
for c, n in ((fun, 35), (place, 45)):
    print()
    for k, v in c.most_common(n):
        print(f"{v / frames:8.0f}  {k}")
