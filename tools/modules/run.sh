#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# tools/modules/run.sh <build folder> <chip's ROM.elf>: loads the two module files with the app beside them in a simulator of the
# badge's processor (harness.c). It finds a wrong address, a function of the C library that is not there, and variables
# that keep a value over a new load. It does not play the game.
set -e
cd "$(dirname "$0")/../.."
b=${1:?build folder}; rom=${2:?ROM.elf}; o=$b/modtest; mkdir -p "$o"
python3 - tools/raster/rvsim.c tools/modules/harness.c "$o/modtest.c" <<'P'
import sys
text = open(sys.argv[1]).read()
def one(s, a, b):
    assert s.count(a) == 1, a
    return s.replace(a, b)
text = one(text, "#define RAM_BASE 0x10000000u", "#define RAM_BASE 0u")
text = one(text, "#define RAM_SIZE 0x04000000u", "#define RAM_SIZE 0xFFFFFFF0u")
head, main = text.split("int main(int argc, char** argv) {")
loop = main[main.index("    for (;;) {\n        uint32_t i; memcpy(&i"):]
loop = one(loop, "        uint32_t i; memcpy(&i", "        if (pc == 0xF0000000u) return 0;\n        if (hook()) continue;\n        uint32_t i; memcpy(&i")
open(sys.argv[3], "w").write(head + "static int hook(void);\nstatic int run_loop(void) {\n    uint8_t* elf = 0; Elf32_Ehdr* h = 0;\n" + loop
                             + "static uint64_t count_all(void) { return count; }\n" + open(sys.argv[2]).read())
P
gcc -O2 -w -I. -o "$o/modtest" "$o/modtest.c" -lm
"$o/modtest" "$rom" "$b/application.elf" "$b/efui.plg" 200 10
"$o/modtest" "$rom" "$b/application.elf" "$b/efgame.plg" 200 14
