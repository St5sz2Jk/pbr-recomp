#!/bin/bash
# Runs inside the sandbox (see build-mod.sh): compiles and links the code of a mod for one system
set -e; R=$PWD; H=$1; O=$H/out; GAME=$2; shift 2; rm -f "$O"/*.o; T=; P=; PIC=-fPIC
if [ $SYSTEM = windows ]; then T=--target=x86_64-w64-mingw32; TG="$T -mno-ms-bitfields"; PIC=; [ "$OS" = Windows_NT ] || P=x86_64-w64-mingw32-; fi
[ $GAME = - ] || (cd work/decomp; clang++ $(cat "$R/tools/game-flags.txt") $TG "-I$R/work/gen" $GAME_FLAGS -w $PIC -fvisibility=default -std=gnu++98 -fno-exceptions "-I$H" "-I$R/src/pc" -c "$H/$GAME" -o "$O/game.o") &
[ $# = 0 ] || for f in "${@/#/$H/}" "$IM"/imgui{,_draw,_tables,_widgets}.cpp; do
    clang++ $T "-I$IM" '-DIMGUI_USER_CONFIG="aurora/imgui_config.h"' -m64 $PIC -O2 -w -fvisibility=hidden -std=c++20 "-ffile-prefix-map=$IM=imgui" "-ffile-prefix-map=$H=." "-I$AD/include" "-I$R/src/pc" "-I$H" $PAGE_FLAGS -c "$f" -o "$O/$(basename "$f").o" &
done
for j in $(jobs -p); do wait $j; done
[ $GAME = - ] || ${P}objcopy --redefine-syms="$R/tools/rename-symbols.txt" "$O/game.o"
if [ $SYSTEM = windows ]; then
    printf 'EXPORTS\n    pbr_mod_start\n' > "$O/mod.def"
    clang++ $T -fuse-ld=lld -shared -static -pthread -s "$O"/*.o "$O/mod.def" "$R/work/win/out/libgame-exports.a" -o "$O/windows-x86_64.dll"
else
    clang++ -shared -m64 -s -Wl,-Bsymbolic -Wl,--exclude-libs,ALL "$O"/*.o -o "$O/linux-x86_64.so"
    nm -D --undefined-only "$O/linux-x86_64.so" | awk '{print $2}' | grep -v @ | LC_ALL=C sort > "$O/needs"; nm -D --defined-only work/out/pbr-recomp | awk '{print $3}' | LC_ALL=C sort > "$O/has"
    LC_ALL=C comm -23 "$O/needs" "$O/has" | grep -v '^_ITM\|^__gmon\|^__cxa\|^_Unwind' | sed 's/^/missing in the game: /' || true
fi
