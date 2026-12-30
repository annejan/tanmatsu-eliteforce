#!/bin/bash
# tools/tour.sh <out>: the badge's own run (tools/tour.txt) on the PC, from the badge's pak, with the badge's pools.
cd "$(dirname "$0")/.." || exit 1
o=${1:?tools/tour.sh <out>}; shift; mkdir -p "$o"; o=$(realpath "$o")
# A new home for each run, so that nothing has to be removed; HOME_IN=<folder> keeps one over several runs.
h=${HOME_IN:-$(mktemp -d "$o/home.XXXXXX")}; mkdir -p "$h/baseEF"
[ -z "$CONFIG" ] || cp "$CONFIG" "$h/baseEF/tanmatsu.cfg"
export BASE=${BASE-$PWD/run/card/eliteforce} STORE_KB=640 POSE_KB=512 SGL_THREADS=${SGL_THREADS:-1} BIN=${BIN:-build32d} T=${T:-240} HUNK=${HUNK:-8} ZONE=${ZONE:-1}
export EF_TOUR=${TOUR:-tools/tour.txt} EF_SHOTS=$o
bash tools/run.sh "" +set r_lodbias 1 +set r_picmip 1 +set r_subdivisions 12 +set r_detailtextures ${DETAIL:-0} +set com_soundMegs 1 +set fs_homepath "$h" "$@" > $o/log.txt 2>&1
grep "AUTORUN\|SIGNAL\|ERROR\|Sys_Error\|ready$\|hunk is full\|zone is full" $o/log.txt
