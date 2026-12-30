#!/bin/bash
# tools/b.sh: the game modules and the engine with every cut, into build32d.
cd "$(dirname "$0")/.." || exit 1
export G=upstream/cut_efgame J=upstream/cut OUT=${OUT:-build32d}
[ -n "$ENGINE_ONLY" ] || bash tools/build-game.sh | grep -v '^ *text'
bash tools/build-engine.sh; size $OUT/efsp $OUT/*.so
