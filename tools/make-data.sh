#!/bin/bash
# tools/make-data.sh <folder BaseEF of your own copy of the game> [<out folder>]
#
# Makes what the badge reads from the paks of the full game: pak0.pk3 to pak2.pk3, about 660 MB, in <out>/BaseEF (without
# <out>: run/card/eliteforce). Copy that folder BaseEF to /eliteforce on the SD card.
#
# The badge has no room to unpack textures, sounds and the poses of the crew. So the PC build of the same engine (tools/b.sh)
# loads every mission once, writes them out as they lie in memory, and tools/pack.py makes the paks of that.
# It needs Linux on x86, git, patch, python3, GCC and G++ with the 32-bit libraries (gcc-multilib and g++-multilib on Debian and
# Ubuntu, gcc-32bit and gcc-c++-32bit on openSUSE), and 2 GB on the disk. It opens no window. The game's files are only read.
paks=$(realpath "${1:?tools/make-data.sh <folder BaseEF of the game> [<out folder>]}") || exit 1
out=$(realpath -m "${2:-$(dirname "$0")/../run/card/eliteforce}")
cd "$(dirname "$0")/.." || exit 1
set -e -o pipefail
for i in 0 1 2; do
    [ -f "$paks/pak$i.pk3" ] || { echo "$paks has no pak$i.pk3. The full game has pak0.pk3 to pak2.pk3, and pak3.pk3 of the expansion pack."; exit 1; }
done
# All missions of the full game, and what more is there of tools/tours/maps.txt (the tour of the ship: the expansion pack)
maps=$(python3 -I tools/pack.py --maps "$paks" tools/tours/maps.txt) || exit 1
mkdir -p run "$out/BaseEF"
w=$(mktemp -d "$PWD/run/data.XXXXXX")
mkdir -p "$w/base/baseEF"
ln -s "$paks"/pak[0-3].pk3 "$w/base/baseEF/"
# The keys that the app sets, for the walks through the menus: from main/main.c, where they are a string of C
python3 -I - > "$w/tanmatsu.cfg" <<'P'
import re
text = open("main/main.c").read().split("static const char keys[] =")[1].split('";\n')[0] + '"'
print(end="".join(re.findall(r'^ +"(.*)"$', text, re.M)).replace("\\n", "\n").replace('\\"', '"'))
P

tools/getengine.sh
echo "Building the engine for this PC (a few minutes) ..."
OUT=build32d bash tools/b.sh > "$w/build.txt" 2>&1 || { tail -20 "$w/build.txt"; exit 1; }
if [ ! -x build32d/efsp ] || grep -q "FAIL\|undefined" "$w/build.txt"; then
    tail -20 "$w/build.txt"
    exit 1
fi

for m in $maps; do printf 'map %s 3 100\n2000 shot %s\n' "$m" "$m"; done > "$w/all.txt"

export BIN=build32d SGL_THREADS=1 HUNK=64 ZONE=16 T=3000 EF_CLOCK=1 CONFIG=$w/tanmatsu.cfg
trace() { # <name> <file of ef_tour.c>...: what these runs open, and their textures
    local n=$1 f t
    shift
    mkdir "$w/$n"
    for f in "$@"; do
        t=$(basename "$f" .txt)
        TOUR=$f BASE="$w/base" EF_TEXOUT="$w/$n/$t.raw" bash tools/tour.sh "$w/$n/$t" +set fs_debug 1 +exec tanmatsu.cfg \
            +set ui_initialsetup 1 > "$w/$n/$t.txt" 2>&1 || { cat "$w/$n/$t.txt"; tail "$w/$n/$t/log.txt"; exit 1; }
        if grep "SIGNAL\|Sys_Error" "$w/$n/$t/log.txt"; then exit 1; fi
        cat "$w/$n/$t/log.txt" >> "$w/$n/log.txt"
        cat "$w/$n/$t.raw" >> "$w/$n/tex.raw"
        rm "$w/$n/$t.raw"
    done
}
pack() { # <pak> <name of the trace> <mission>...
    local p=$1 d=$w/$2
    shift 2
    rm -f "$d/snd.raw" "$d/sounds.txt"
    python3 -I tools/pack.py "$paks" - "$d" "$@"
    BASE="$w/base" EF_SNDLIST="$d/sounds.txt" EF_SNDOUT="$d/snd.raw" bash tools/run.sh "" +set com_soundMegs 8 \
        +set fs_homepath "$w/home" > "$d/sounds-log.txt" 2>&1 || { tail "$d/sounds-log.txt"; exit 1; }
    python3 -I tools/pack.py "$paks" "$out/BaseEF/$p.pk3" "$d" "$@" | tail -1
    rm -f "$d/snd.raw"
    BESIDE=${BESIDE:+$BESIDE:}$out/BaseEF/$p.pk3
    export BESIDE
}
echo "Loading five missions (a minute) ..."
trace five tools/tours/pack.txt
pack pak0 five forge5 borg1 stasis2 scav5 voy5
echo "Walking through the menus ..."
trace menus tools/tours/menu-[1-6].txt
pack pak1 menus
echo "Loading all $(wc -w <<< "$maps") missions (a few minutes) ..."
trace all "$w/all.txt"
export EVERYTHING=1
pack pak2 all $maps
[ -n "$KEEP" ] || rm -r "${w:?}"
echo "Ready: copy the folder $out/BaseEF to /eliteforce on the SD card."
