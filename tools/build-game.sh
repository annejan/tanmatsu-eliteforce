#!/bin/bash
# tools/build-game.sh: Raven's two modules for the PC build, with tools/b.sh.
set -u
cd "$(dirname "$0")/.." || exit 1
G=${G:-upstream/cut_efgame}; S=$G/src; A=$G/android; export O=${OUT:-build32}; B=$O/efgame; mkdir -p $B/game $B/ui
F="${DEFS:-} -m32 -msse2 -mfpmath=sse -O2 -g1 -std=gnu++17 -fpermissive -w -Wno-narrowing -fno-strict-aliasing -fno-threadsafe-statics -fcommon -fPIC -DNDEBUG -DEF_DYLIB_MODULES -fsingle-precision-constant -include components/modules/ef_math.hpp -include $A/ef_android_compat.h -I$A -I$S/game -I$S/cgame -I$S/ui -I$S/icarus -I$S/qcommon -I$S/client -I$S/renderer -I$S/speedrun -I$S/speedrun/strafe_helper"
export F
# Objects older than any header are built again: the headers are few and nearly all files read them.
newest=$(find $S $A \( -name '*.h' -o -name '*.hpp' \) -printf '%T@ %p\n' | sort -n | tail -1 | cut -d' ' -f2-)
find $B -name '*.o' ! -newer "$newest" -delete
(ls $S/game/*.cpp $S/cgame/*.cpp $S/icarus/*.cpp $(find $S/speedrun -name '*.cpp' -o -name '*.c') $S/ui/gameinfo.cpp | grep -v 'Overbounce\|bg_lib.cpp\|icarus/Interface.cpp\|Interpreter.cpp\|Tokenizer.cpp') | xargs -P2 -I{} sh -c 'o=$O/efgame/game/$(basename {} | sed "s/\.[a-z]*$//").o; [ $o -nt {} ] || nice g++ $F -c {} -o $o || echo FAIL {}'
(ls $S/ui/*.cpp $S/game/q_math.cpp $S/game/q_shared.cpp $S/game/g_weaponLoad.cpp; ls $S/game/q_color.cpp 2>/dev/null) | xargs -P2 -I{} sh -c 'o=$O/efgame/ui/$(basename {} | sed "s/\.[a-z]*$//").o; [ $o -nt {} ] || nice g++ $F -D_USRDLL -DUI_EXPORTS -DEF_APP_VERSION="\"1\"" -c {} -o $o || echo FAIL {}'
g++ -m32 -shared -o $O/libefgame.so $B/game/*.o -Wl,--version-script=$A/efgame.ver -Wl,--unresolved-symbols=ignore-all
g++ -m32 -shared -o $O/libefui.so $B/ui/*.o -Wl,--version-script=$A/efui.ver -Wl,--unresolved-symbols=ignore-all
size $O/*.so
