#!/bin/bash
# tools/run.sh <map> [args]: the PC build on a mission, without a window. BIN=build folder, T=seconds.
cd "$(dirname "$0")/.." || exit 1
m=$1; shift
exec timeout ${T:-60} env ${PRE:+LD_PRELOAD=$PRE} nice ${BIN:-build32}/efsp +set fs_basepath ${BASE:-$PWD/run} +set fs_homepath $PWD/run/home +set com_hunkMegs ${HUNK:-256} +set com_zoneMegs ${ZONE:-64} \
 +set com_introplayed 1 +set r_picmip ${PICMIP:-0} +set com_maxfps 60 "$@" ${m:++efsp $m}
