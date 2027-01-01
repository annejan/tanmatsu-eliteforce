#!/bin/bash
# 32-bit headless engine: AwayTeamEF's engine and single-player bridge, ioef-sp's GL1 renderer
# (patched), components/softgl and host/null.c in place of SDL. OUT and DEFS from outside.
cd "$(dirname "$0")/.." || exit 1
J=${J:-upstream/cut}; E=$J/efcode; G=${G:-upstream/cut_efgame}
B=${OUT:-build32}/engine; mkdir -p $B
OPT=${OPT:--O2 -fno-omit-frame-pointer}
BASE="-m32 -msse2 -mfpmath=sse $OPT -g1 -fno-strict-aliasing -w ${DEFS:-}"
D="-D_GNU_SOURCE -DELITEFORCE -DBOTLIB -DNDEBUG -DDEF_COMZONEMEGS=1 -DNO_VM_COMPILED -DNO_WINDOW -DUSE_CODEC_MP3 -DUSE_INTERNAL_MP3 -DFPM_INTEL -DPRODUCT_VERSION=\"1.40\" -DEF_APP_VERSION=\"1\" -DEF_HOMEPATH_NAME=\"ef\" -DARCH_STRING=\"x86\" -DUSE_INTERNAL_JPEG -DUSE_LOCAL_HEADERS"
I="-I$J/compat -I$J/macos -I$E -I$E/zlib -I$E/jpeg-8c -I$E/libmad-0.15.1b -I$E/libmad-0.15.1b/include -I$J/sp -Icomponents/softgl -Icomponents/softgl/shim -Icomponents/softgl/sdl"
export CF="$BASE -std=gnu11 -fcommon -Wno-incompatible-pointer-types -Wno-int-conversion -Werror=implicit-function-declaration -Wno-implicit-int -include host/prefix.h $D $I" B
export XF="$BASE -std=gnu++17 -fpermissive -fno-threadsafe-statics -fcommon -DNDEBUG -DEF_DYLIB_MODULES -fsingle-precision-constant -include components/modules/ef_math.hpp -include $G/android/ef_android_compat.h -I$J/compat -I$J/macos -I$G/android -I$G/src/game -I$G/src/cgame -I$G/src/ui -I$G/src/client -I$G/src/renderer -I$G/src/qcommon -I$J/sp"
HID=upstream/hid-host KIT=port-kit/components/tpk_badge_hid
export UF="-Ihost/stubs_usb -I$KIT/include -I$HID/include"
L="$(ls $E/client/{cl_cgame,cl_cin,cl_console,cl_input,cl_keys,cl_main,cl_net_chan,cl_parse,cl_scrn,cl_ui,cl_avi,snd_adpcm,snd_dma,snd_mem,snd_mix,snd_wavelet,snd_main,snd_codec,snd_codec_wav,snd_codec_mp3}.c \
 $E/libmad-0.15.1b/*.c $E/qcommon/{cm_load,cm_patch,cm_polylib,cm_test,cm_trace,cmd,common,cvar,cfg_overlay,files,ef_card,md4,md5,msg,net_chan,net_ip,huffman,q_math,q_shared,unzip,ioapi,puff,vm,vm_interpreted,regress}.c \
 $E/server/{sv_bot,sv_ccmds,sv_client,sv_game,sv_init,sv_main,sv_net_chan,sv_snapshot,sv_world}.c $E/botlib/*.c \
 $E/renderergl1/*.c $E/renderercommon/{tr_font,tr_image_bmp,tr_image_jpg,tr_image_pcx,tr_image_png,tr_image_tga,tr_noise}.c $E/zlib/*.c $E/jpeg-8c/j*.c $E/sys/{sys_unix,con_log}.c \
 $J/sp/sp_integration.c $J/macos/bink_stub.c components/softgl/{softgl,raster,pack4}.c host/*.c components/engine/port/{ef_tour,ef_pad,ef_usb_test,ef_mkdir}.c $HID/src/hid_layout.c $HID/src/hid_gamepad.c $KIT/src/badge_hid_drivers.c | grep -v 'tr_subs.c\|plat_tanmatsu.c')"
cat > $B/one.sh <<'X'
f=$1; case $f in *.cpp) c=g++; F=$XF;; *) c=gcc; F=$CF;; esac
o=$B/$(echo ${f%.*} | sed 's/.*efcode\///;s/[\/.]/_/g').o
[ $o -nt $f ] && [ $o -nt host/sample.h ] && [ -z "$FORCE" ] && exit 0
case $f in *sys_unix.c) F="$F -DSys_Mkdir=unix_mkdir";; esac  # the badge's: port/ef_mkdir.c
case $f in *ef_pad.c|*ef_usb_test.c|*hid*.c) F="$F $UF -std=gnu17";; esac
case $f in *softgl/*) F="$F -O3 -ffast-math -fsingle-precision-constant";; *.c) F="$F -ffast-math -fsingle-precision-constant";; esac
nice $c $F -c $f -o $o 2> $o.err || { echo "FAIL $f"; grep error $o.err | head -${N:-4}; }
X
export FORCE=${FORCE:-}
# The headers that change in this project: objects older than one of theirs are built again.
newer(){ local h; h=$(ls -t "$@" | head -1); [ $h -nt $B/efsp.stamp ]; }
[ ! -e $B/efsp.stamp ] || { newer $G/src/game/*.h $G/src/cgame/*.h && rm -f $B/*sp_bridge.o $B/*sp_ui_bridge.o; newer components/softgl/*.h && rm -f $B/components_softgl_*.o $B/host_*.o; newer $E/client/*.h && rm -f $B/client_*.o; newer $E/qcommon/*.h $E/renderercommon/*.h && export FORCE=1; }
touch $B/efsp.stamp
for f in $L $J/sp/sp_bridge.cpp $J/sp/sp_ui_bridge.cpp $J/sp/sp_clink.c; do echo $f; done | tee $B/list | xargs -P2 -I{} bash $B/one.sh {}
g++ -m32 -no-pie -rdynamic -Wl,--wrap=mkdir -o ${OUT:-build32}/efsp $(sed 's/\.c*p*p*$//;s/.*efcode\///;s/[\/.]/_/g;s/$/.o/' $B/list | sed "s|^|$B/|") -lm -ldl -lpthread 2>&1 | grep -o 'undefined reference to.*\|multiple definition.*' | sort | uniq -c | sort -rn | head -${N:-80}
