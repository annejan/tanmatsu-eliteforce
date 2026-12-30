#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""What the modules need from the app, as linker options for the app, which would else leave out what it does not use itself.

    externs.py <nm> <out> <library or object>...      the last ones are of one module each
"""
import subprocess
import sys

nm, out, *libs = sys.argv[1:]
names = set()
for lib in libs:
    undefined, defined = set(), set()
    for line in subprocess.run([nm, "-g", "-P", *lib.split(",")], check=True, capture_output=True, text=True).stdout.splitlines():
        w = line.split()
        if len(w) >= 2 and not line.endswith(":"):
            (undefined if w[1] in "Uwv" else defined).add(w[0])
    names |= undefined - defined
# _ZTH: "start of a thread's own variable", a weak name that nobody has. __module_: the module's linker script.
text = "".join(f"--undefined={n}\n" for n in sorted(names) if not n.startswith(("_ZTH", "__module_")))
try:
    same = open(out).read() == text
except OSError:
    same = False
if not same:
    open(out, "w").write(text)
