#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
"""What the engine's task did between two moments of a badge profile, by outer function and by part of the picture.

    profile-parts.py profile.bin application.elf <from s>-<to s>[,...] [lines]

tools/profile_report.py of the port kit names the innermost inlined function. This one goes by the symbols of the app, and
sorts them by their source file. The samples are a ring: the oldest one is not always the first in the file.
"""
import bisect
import collections
import glob
import os
import struct
import subprocess
import sys

binary, elf = sys.argv[1:3]
lines = int(sys.argv[4]) if len(sys.argv) > 4 else 40
nm = sorted(glob.glob(os.path.expanduser("~/.espressif/tools/**/riscv32-esp-elf-nm"), recursive=True))[-1]
syms = []
for l in subprocess.run([nm, "-C", elf], capture_output=True, text=True).stdout.splitlines():
    w = l.split(" ", 2)
    if len(w) == 3 and w[0] and w[1] in "tTwW":
        syms.append((int(w[0], 16), w[2].split("(")[0]))
# The ROM's functions have no symbols of their own here.
syms.sort()
at = [s[0] for s in syms]


def name(a):
    i = bisect.bisect_right(at, a) - 1
    if i < 0 or a - at[i] > 0x8000 or (0x4FC00000 <= a < 0x4FC20000):
        return "rom or unknown"
    return syms[i][1]


a2l = nm[:-2] + "addr2line"
data = open(binary, "rb").read()
S = struct.Struct("<23I")
all_ = [S.unpack_from(data, i) for i in range(0, len(data) - S.size + 1, S.size)]
some = [s for a in sys.argv[3].split(",") for s in all_[int(float(a.split("-")[0]) * 100):int(float(a.split("-")[1]) * 100)]]
start_of = {}
for s in some:
    i = bisect.bisect_right(at, s[0]) - 1
    start_of[name(s[0])] = at[i]
out = subprocess.run([a2l, "-e", elf] + [hex(a) for a in start_of.values()], capture_output=True, text=True).stdout.splitlines()
file_of = {f: l.split(":")[0].replace("/./", "/") for f, l in zip(start_of, out)}


def part(s):
    f = name(s[0])
    if s[2] & 255 == 2:
        return "blocked"
    p = file_of[f]
    chain = [name(a) for a in s[1:2] + s[3:] if a]
    if "raster" in p or "pack4" in p:
        return "draws"
    if "/port/ef_" in p or "/efcode/" in p or "/sp/" in p or "/cut_efgame/" in p or "softgl" in p:
        d = p.split("/")
        base = d[-1]
        for key, what in (("softgl.c", "softgl.c: corners to lists"), ("tr_", "renderer " + base), ("cm_", "collision"), ("snd_", "sound"),
                          ("mad", "sound"), ("cg_", "player's side"), ("FX", "player's side"), ("sp_bridge", "bridge"), ("ef_tour", "tour")):
            if base.startswith(key):
                return what
        if "/libmad" in p:
            return "sound"
        if "/cgame/" in p:
            return "player's side"
        if "/game/" in p or "/icarus/" in p:
            return "game"
        return "engine " + base
    return "library"


fn, parts, deep, lib = collections.Counter(), collections.Counter(), collections.defaultdict(collections.Counter), collections.Counter()
for s in some:
    f, p = name(s[0]), part(s)
    fn[f] += 1
    parts[p] += 1
    deep[p][f] += 1
    if p == "library":
        lib[f + " < " + name(s[1])] += 1
N = len(some) / 100
print(f"{len(some)} samples of {len(all_)}")
for p, n in parts.most_common():
    print(f"{n / N:5.1f}%  {p}:  " + ", ".join(f"{f} {c / N:.1f}" for f, c in deep[p].most_common(14)))
print("\nlibrary, with the return address:")
for f, n in lib.most_common(25):
    print(f"{n / N:5.1f}%  {f}")
print()
for f, n in fn.most_common(lines):
    print(f"{n / N:5.1f}%  {f}")
