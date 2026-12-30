#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Fetches the sources that are not in this repository, each at one commit, and puts this port's changes on them:
#   upstream/orig                   the engine as its authors have it: AwayTeamEF, with the OpenGL 1 renderer of ioef-sp
#   upstream/cut                    the same with patches/engine.patch and patches/bridge.patch: this is built
#   upstream/efgame                 Raven's game code from AwayTeamEF, under Raven's own agreement (raven/)
#   upstream/cut_efgame             the same with raven/game.patch: this is built
#   upstream/hid-host               the decoder of USB gamepads, for the PC build only
# It does nothing when upstream/ is there. tools/patches.sh writes the patches again after a change.
#
# tools/getengine.sh
set -e
cd "$(dirname "$0")/.."
[ ! -d upstream ] || { echo "upstream/ is there"; exit 0; }
new=upstream.part
[ ! -e "$new" ] || { echo "$new is left from a run that stopped: remove it first" >&2; exit 1; }
mkdir "$new"

get() { # <folder> <repository> <commit> <paths>...: only these paths
    d=$new/$1 r=$2 c=$3
    shift 3
    git init -q "$d"
    git -C "$d" remote add origin "https://github.com/$r"
    git -C "$d" sparse-checkout set --no-cone "$@"
    git -C "$d" fetch -q --depth 1 --filter=blob:none origin "$c"
    git -C "$d" -c advice.detachedHead=false checkout -q FETCH_HEAD
    echo "$r at $c"
}
J=EFAndroid-SP/app/jni
# Not: libraries that the port does not use, and overbounce_prediction, which has no licence of its own
get AwayTeamEF marinohardin/AwayTeamEF 575608033a03684f91718339219429f04f8825b3 \
    "/efgame/" '!/efgame/src/speedrun/overbounce_prediction/' "/$J/compat/" "/$J/macos/" "/$J/sp/" "/$J/efcode/" \
    "!/$J/efcode/SDL2/" "!/$J/efcode/libs/" "!/$J/efcode/curl-7.54.0/" "!/$J/efcode/opus-1.2.1/" "!/$J/efcode/opusfile-0.9/"
get ioef-sp elliotttate/ioef-sp 1dbb0bca7fc4a150eb18ff5a557fe582b60b4629 /code/renderergl1/
get hid-host badgeteam/esp32-component-hid-host dcfc2c11410981c1701da63f8915fbe09e639974 /include/ /src/ /LICENSE

cd "$new"
mkdir orig
cp -r AwayTeamEF/$J/efcode AwayTeamEF/$J/sp AwayTeamEF/$J/compat AwayTeamEF/$J/macos orig/
rm -rf orig/efcode/renderergl1
cp -r ioef-sp/code/renderergl1 orig/efcode/renderergl1
cp -r AwayTeamEF/efgame efgame
rm -rf AwayTeamEF ioef-sp

cp -r orig cut
cp -r efgame cut_efgame
patch -s -p1 -d cut < ../patches/engine.patch
patch -s -p1 -d cut < ../patches/bridge.patch
patch -s -p1 -d cut_efgame < ../raven/game.patch
cd ..
mv "$new" upstream
echo "upstream/ is ready"
