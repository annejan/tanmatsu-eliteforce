#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Links one of the game's modules to a file for the card, efgame.plg or efui.plg.

    link_module.py --name efgame --area ef_game_area --app application.elf --map application.map --lib libefgame.a
        --head module_head.o --lds module.ld.in --order order.txt --out efgame.plg --tools <folder>/riscv32-esp-elf-

The module gets addresses in the app only for functions of the C and C++ library, the compiler's own helpers and the chip's
ROM: LIBRARIES. Any other name that it needs stops the link. So the only ways between engine and module are the tables of
functions that both hand over, as with the DLLs of the original. <out>.border.txt lists what crosses, and from where.
After tanmatsu-descent3's link_plugin.py.
"""
import argparse
import bisect
import hashlib
import os
import re
import subprocess
import sys

# Archives of the toolchain and of ESP-IDF that hold the C library, malloc() included. None is of the engine or the port.
LIBRARIES = {"libc.a", "libm.a", "libgcc.a", "libstdc++.a", "libsupc++.a", "libesp_libc.a", "libheap.a", "libcxx.a", "libpthread.a",
             "libesp_rom.a", "libesp_stdio.a"}

p = argparse.ArgumentParser()
for option in ("name", "area", "app", "map", "lib", "head", "lds", "out", "tools"):
    p.add_argument("--" + option, required=True)
p.add_argument("--order")
a = p.parse_args()


def names(*files):
    lines = subprocess.run([a.tools + "nm", "-P", *files], check=True, capture_output=True, text=True).stdout.splitlines()
    return [line.split() for line in lines if line and not line.endswith(":")]


app = {w[0]: (int(w[2], 16), int(w[3], 16) if len(w) > 3 else 0, w[1]) for w in names(a.app) if len(w) > 2}
if a.area not in app:
    sys.exit(f"link_module: the app has no {a.area}")
area, room, _ = app[a.area]

# Where each address of the app comes from: "<section> <address> <size> <archive>(<member>)", also over two lines
pieces = []
for m in re.finditer(r"^ \S+\s+0x([0-9a-f]+)\s+0x([0-9a-f]+) (\S+\(\S+\)|\S+\.(?:o|obj))$", open(a.map).read(), re.M):
    at, size = int(m[1], 16), int(m[2], 16)
    if at and size:
        pieces.append((at, at + size, m[3]))
pieces.sort()
starts = [s[0] for s in pieces]


def origin(at, kind):
    i = bisect.bisect_right(starts, at) - 1
    if i >= 0 and at < pieces[i][1]:
        return pieces[i][2]
    return "ROM of the chip" if kind == "A" and 0x4FC00000 <= at < 0x4FC20000 else "?"


listed = names(a.lib, a.head)
own = {w[0] for w in listed if w[1] not in "Uwv"}
defs, border, missing = [], [], []
for n in sorted({w[0] for w in listed if w[1] in "Uwv"} - own):
    if n.startswith("__module_"):
        continue
    at = app.get("__wrap_" + n) or app.get(n)
    if at is None:
        missing.append(n)  # an error in the link below, unless only code that is left out uses it
        continue
    home = origin(at[0], at[2])
    archive = home.split("(")[0].split("/")[-1]
    if archive not in LIBRARIES and home != "ROM of the chip":
        sys.exit(f"link_module: {a.name} needs {n}, which is in {home} of the app: not a library's (LIBRARIES in link_module.py)")
    defs.append(f"{n} = {at[0]:#x};\n")
    border.append((n, home.split("/")[-1]))

order = ""
if a.order:
    for n in (line.strip() for line in open(a.order) if line.strip() and not line.startswith("#")):
        n = n.split()[0]
        order += f"        *(.text.{n} .text.{n}.isra.* .text.{n}.constprop.* .text.{n}.part.*)\n"
script = a.out + ".ld"
with open(script, "w") as f:
    f.write(f"__module_area = {area:#x};\n__module_area_end = {area + room:#x};\n" + "".join(defs))
    f.write(open(a.lds).read().replace("@ORDER@", order))
elf = a.out + ".elf"
if subprocess.run([a.tools + "gcc", "-nostdlib", "-nostartfiles", "-Wl,--gc-sections", "-Wl,--no-warn-rwx-segments", f"-Wl,-T,{script}",
                   a.head, "-Wl,--whole-archive", a.lib, "-Wl,--no-whole-archive", f"-Wl,-Map,{a.out}.map", "-o", elf]).returncode:
    sys.exit(f"link_module: {a.name}: not linked. Names that are not in the app: {' '.join(missing) or 'none'}")
subprocess.run([a.tools + "objcopy", "-O", "binary", elf, a.out], check=True)

linked = {w[0]: int(w[2], 16) for w in names(elf) if len(w) > 2}
image = bytearray(open(a.out, "rb").read())
size, end = linked["__module_file_end"] - area, linked["__module_end"] - area
if len(image) > size:
    sys.exit(f"link_module: {len(image)} bytes, more than __module_file_end ({size})")
image += bytes(size - len(image))
mark = re.search(rb'EF_MODULE_SHA "([^"]+)"', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "module_head.h"), "rb").read())[1]
if len(mark) != 64 or image.count(mark) != 1:
    sys.exit("link_module: no single place for the SHA-256")
at = image.index(mark)
image[at:at + 64] = hashlib.sha256(open(a.app, "rb").read()).hexdigest().encode()
open(a.out, "wb").write(image)
used = {w[0] for w in names(elf)}
with open(a.out + ".border.txt", "w") as f:
    f.write(f"What {a.name} uses of the app: {len(border)} names, all of the C and C++ library.\n")
    f.writelines(f"{n}  {home}\n" for n, home in border)
print(f"{a.name}: file {len(image)} bytes, {end} in memory with its zeroed variables, room {room}; {len(border)} names of the library; "
      f"not in the app and not needed: {' '.join(missing) or 'none'}")
