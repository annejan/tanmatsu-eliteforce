#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
"""Memory of each mission with the badge's pools: missions.py <nm> <application.elf> <folder with <mission>/log.txt>

The logs are of tools/tour.sh with EF_STAT, one mission each. Says how much of the badge's 31.75 MB stays free at the worst moment.
"""
import glob
import os
import re
import subprocess
import sys

nm, elf, folder = sys.argv[1:4]
ends = {w[2]: int(w[0], 16) for w in (l.split() for l in subprocess.run([nm, elf], capture_output=True, text=True).stdout.splitlines()) if len(w) == 3}
fixed = ends["_ext_ram_bss_end"] - ends["_ext_ram_bss_start"]
rows = []
for log in glob.glob(os.path.join(folder, "*", "log.txt")):
    text = open(log, errors="replace").read()
    m = re.findall(r"== frame (\d+) hunk (\d+) loadpeak (-?\d+) zone (\d+) zonepeak (\d+) heap (\d+) heappeak (\d+) tex (\d+) texfail (\d+)", text)
    why = "; ".join(sorted(set(re.findall(r"^(?:SIGNAL.*|Sys_Error.*|ERROR.*|.*is full.*|AUTORUN BAD.*|HEAP:.*)$", text, re.M))))[:150]
    if m:
        f, hunk, load, zone, zonepeak, heap, peak, tex, fail = map(int, m[-1])
        rows.append((31.75 - (peak + fixed) / 1e6, os.path.basename(os.path.dirname(log)), hunk / 1e6, load / 1e6, zonepeak / 1e6, heap / 1e6, peak / 1e6, tex / 1e6, fail, why))
    else:
        rows.append((-99, os.path.basename(os.path.dirname(log)), 0, 0, 0, 0, 0, 0, 0, why or "no figures"))
print("| mission | free, worst | hunk | with load | zone | blocks | worst | textures | failed | |\n|---|---|---|---|---|---|---|---|---|---|")
for r in sorted(rows):
    print("| {1} | {0:.2f} | {2:.2f} | {3:.2f} | {4:.2f} | {5:.2f} | {6:.2f} | {7:.2f} | {8} | {9} |".format(*r))
