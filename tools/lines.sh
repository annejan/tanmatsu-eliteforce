#!/bin/bash
# tools/lines.sh <first frame> <last> <tour file> [args]: the functions that bring the most lines from PSRAM a picture, counted with the
# badge's caches (host/lines.c). Pictures of 80 ms, as on the badge. BUILD=1 builds first, into build32l.
cd "$(dirname "$0")/.." || exit 1
if [ -n "$BUILD" ]; then
    OUT=build32l ENGINE_ONLY=$ENGINE_ONLY DEFS="-DEF_LINES -mstringop-strategy=libcall -fsanitize=kernel-address --param asan-instrumentation-with-call-threshold=0 --param asan-stack=0 --param asan-globals=0 --param asan-kernel-mem-intrinsic-prefix=0" bash tools/b.sh | tail -4
    exit
fi
a=$1 b=$2 t=$3; shift 3
rm -f run/lines.txt
LINES_OF=$a,$b,run/lines.txt BIN=build32l TOUR=$t bash tools/tour.sh run/lines +set com_maxfps 12 "$@"
python3 -I tools/lines.py run/lines.txt
