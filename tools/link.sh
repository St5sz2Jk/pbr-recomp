#!/bin/bash
# Runs inside the sandbox (see build.sh): compiles the port's own files and links everything to work/out/pbr-recomp
set -e
R=$PWD; O=$R/work/out; G="$(tr '\n' ' ' < tools/game-flags.txt) -I$R/work/gen"
python3 tools/table_layouts.py work/decomp work/gen/table_layouts.inc
cd "$R/work/decomp"
for f in "$R"/src/game/*.cpp; do clang++ $G $(case $f in */sound_chip.cpp|*/sharp_text.cpp) echo -O2;; esac) -std=gnu++98 -fno-exceptions -c "$f" -o "$O/game_$(basename "$f").o"; done
for f in "$R"/src/game/*.c; do clang $G -std=gnu99 -c "$f" -o "$O/sdk_$(basename "$f").o"; done
for f in libs/RVL_SDK/src/mem/*.c; do clang $G -std=gnu99 -Ilibs/RVL_SDK/include/private -c "$f" -o "$O/sdk_$(basename "$f").o"; done
# the game's own new, free, sinf... must not replace those of the PC libraries
for f in "$O"/game_*.o; do objcopy --redefine-syms="$R/tools/rename-symbols.txt" "$f"; done
objcopy --redefine-syms="$R/tools/rename-symbols.txt" "$O/libgame.a" "$O/libgame_renamed.a"
rm -f "$O/libsdk.a"; ar rcs "$O/libsdk.a" "$O"/sdk_*.o
A="-I$R/work/imgui -DIMGUI_USER_CONFIG=\"aurora/imgui_config.h\" -m64 -fno-pic -O1 -g -w -DTARGET_PC=1 -DAURORA -DAURORA_RVL=1 -I$AURORA_DIR/include"
for f in "$R"/src/pc/*.cpp; do clang++ $A $(case $f in */glyphs.cpp) echo -O2;; esac) -std=c++20 -c "$f" -o "$O/pc_$(basename "$f").o"; done
for f in "$R"/src/pc/*.c; do clang $A -c "$f" -o "$O/pc_$(basename "$f").o"; done
cd "$AURORA_BUILD"
# -no-pie: the game's code and variables have to be at low addresses, see docs/design.md
# the same libraries as Aurora's own example
L=$(ninja -t commands simple | tail -1 | grep -o ' -o examples/simple .*' | sed 's/ -o examples.simple//; s/ && :.*//')
AL='-Wl,--start-group libaurora_mtx.a libaurora_os.a libaurora_vi.a libaurora_core.a libaurora_gx.a libaurora_kpad.a libaurora_wpad.a libaurora_pad.a libaurora_si.a -Wl,--end-group'
# mods with code may use the game's own functions and variables (not those of the menu toolkit or of the system)
{ echo '{'; nm -g --defined-only -f posix "$O/libgame_renamed.a" "$O"/game_*.o 2>/dev/null | awk 'NF >= 2 && ($1 ~ /^_Z/ && $1 !~ /^_Z(S|NS[a-z]|NKS[a-z]|T|n|d)/ || $1 ~ /^(lbl|fn|s?[A-Z][A-Za-z0-9]*)_/) { print "\"" $1 "\";" }' | sort -u; echo '};'; } > "$O/exports.txt"
link() { clang++ -m64 -no-pie -Wl,--dynamic-list="$O/exports.txt" -Wl,--gc-sections -Wl,-z,muldefs "$O"/pc_*.o "$O"/game_*.o -Wl,--start-group $1 "$O/libgame_renamed.a" "$O/libsdk.a" -Wl,--end-group $L $AL -Wl,--no-demangle -o "$O/pbr-recomp" 2> "$O/link.log" || true; }
rm -f "$O/pbr-recomp"; link
python3 "$R/tools/stubs.py" "$O/link.log" "$O/stubs.s"; clang -c "$O/stubs.s" -o "$O/stubs.o"
link "$O/stubs.o"
[ -x "$O/pbr-recomp" ] || { grep -vE 'in function|warning' "$O/link.log" | head -20; exit 1; }
mkdir -p "$O/resources"; cp "$R"/resources/* "$O/resources/"
