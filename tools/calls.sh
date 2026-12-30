#!/bin/bash
# tools/calls.sh <out> <first frame> <last> <tour file>: which functions run in how many of these pictures (host/calls.c), for
# tools/hot-functions.py. BUILD=1 builds first, into build32f.
cd "$(dirname "$0")/.." || exit 1
if [ -n "$BUILD" ]; then
    OUT=build32f DEFS="-DEF_CALLS -finstrument-functions" bash tools/b.sh | tail -4
    exit
fi
CALLS_OF=$2,$3,$1 BIN=build32f TOUR=$4 bash tools/tour.sh run/calls +set com_maxfps 12
wc -l "$1"
