#!/bin/bash
# tools/patches.sh: what was changed in the sources of others, written to patches/ (GPL) and raven/ (Raven's agreement), from the
# trees of tools/getengine.sh. game.patch has no context lines, so that it holds no more of Raven's lines than those that change.
cd "$(dirname "$0")/../upstream" || exit 1
undated() { sed -E '/^(---|\+\+\+) /s/\t.*//'; }
diff -Nur orig/efcode cut/efcode | undated > ../patches/engine.patch
diff -Nur orig/sp cut/sp | undated > ../patches/bridge.patch
diff -NrU0 efgame/src cut_efgame/src | undated > ../raven/game.patch
wc -l ../patches/*.patch ../raven/game.patch
