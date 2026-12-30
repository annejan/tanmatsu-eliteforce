#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
"""Looks for lines of Raven's code in the part of this repository that is under the GPL.

    tools/raven-lines.py [least length, 24]

A line counts when Raven's tree (upstream/efgame/src) has it and the engine (upstream/orig: GPL) has not: much of both is
from Quake III. Spaces do not count. raven/, port-kit/ and the texts of licences are left out.
"""
import os
import re
import subprocess
import sys

least = int(sys.argv[1]) if len(sys.argv) > 1 else 24
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))


def lines(folder):
    found = {}
    for at, _, files in os.walk(folder):
        for name in files:
            if name.endswith((".c", ".cpp", ".h", ".hpp")):
                for number, line in enumerate(open(os.path.join(at, name), errors="replace"), 1):
                    found.setdefault(re.sub(r"\s", "", line), f"{os.path.join(at, name)}:{number}")
    return found


raven, engine = lines("upstream/efgame/src"), set(lines("upstream/orig"))
count = 0
for path in subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], capture_output=True, text=True).stdout.splitlines():
    if path.startswith(("raven/", "port-kit", "LICENSES/", "metadata/")) or not os.path.isfile(path):
        continue
    for number, line in enumerate(open(path, errors="replace"), 1):
        bare = re.sub(r"\s", "", line)
        for form in (bare, bare[1:] if path.endswith(".patch") else bare):
            if len(form) >= least and form in raven and form not in engine:
                print(f"{path}:{number}: {line.strip()[:110]}   <- {raven[form]}")
                count += 1
                break
print(f"{count} lines")
