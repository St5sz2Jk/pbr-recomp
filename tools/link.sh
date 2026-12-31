#!/bin/bash
# Runs inside the sandbox (see build.sh): compiles the port's own files and links everything to work/out/pbr-recomp,
# or with WINDOWS=1 to work/win/out/pbr-recomp.exe
set -e
R=$PWD; [ "$OS" != Windows_NT ] || R=$(cygpath -m "$PWD"); O=$R/work/out; EXE=pbr-recomp; T=; TG=; TO=; TS=; OBJCOPY=objcopy; AR=ar
[ -z "$WINDOWS" ] || { O=$R/work/win/out; EXE=pbr-recomp.exe; M=x86_64-w64-mingw32; T="--target=$M -D_WIN32_WINNT=0x0A00"; TG="--target=$M -mno-ms-bitfields"; TS=--windows
    P=$M-; [ "$OS" != Windows_NT ] || P=; OBJCOPY=${P}objcopy; AR=${P}ar; AURORA_DIR=$R/work/win/aurora; AURORA_BUILD=$R/work/win/aurora-build; }
G="$(tr '\n' ' ' < tools/game-flags.txt) $TG -I$R/work/gen"
python3 tools/table_layouts.py work/decomp work/gen/table_layouts.inc
cd "$R/work/decomp"
for f in "$R"/src/game/*.cpp; do clang++ $G $(case $f in */sound_chip.cpp|*/sharp_text.cpp) echo -O2;; esac) -std=gnu++98 -fno-exceptions -c "$f" -o "$O/game_$(basename "$f").o"; done
for f in "$R"/src/game/*.c; do clang $G -std=gnu99 -c "$f" -o "$O/sdk_$(basename "$f").o"; done
for f in libs/RVL_SDK/src/mem/*.c; do clang $G -std=gnu99 -Ilibs/RVL_SDK/include/private -c "$f" -o "$O/sdk_$(basename "$f").o"; done
# the game's own new, free, sinf... must not replace those of the PC libraries
for f in "$O"/game_*.o; do $OBJCOPY --redefine-syms="$R/tools/rename-symbols.txt" "$f"; done
$OBJCOPY --redefine-syms="$R/tools/rename-symbols.txt" "$O/libgame.a" "$O/libgame_renamed.a"
rm -f "$O/libsdk.a"; $AR rcs "$O/libsdk.a" "$O"/sdk_*.o
A="$T -I$R/work/imgui -DIMGUI_USER_CONFIG=\"aurora/imgui_config.h\" -m64 -fno-pic -O1 -g -w -DTARGET_PC=1 -DAURORA -DAURORA_RVL=1 -I$AURORA_DIR/include $(ls -d "$R"/work/win/dl/sdl/SDL3-*/x86_64-w64-mingw32/include 2>/dev/null | sed -n "s/^/${WINDOWS:+-I}/p" | grep ^-I || true)"
for f in "$R"/src/pc/*.cpp; do clang++ $A $(case $f in */glyphs.cpp) echo -O2;; esac) -std=c++20 -c "$f" -o "$O/pc_$(basename "$f").o"; done
for f in "$R"/src/pc/*.c; do clang $A -c "$f" -o "$O/pc_$(basename "$f").o"; done
cd "$AURORA_BUILD"
# -no-pie: the game's code and variables have to be at low addresses, see docs/design.md
# the same libraries as Aurora's own example
L=$(ninja -t commands simple | tail -1 | grep -o ' -o examples/simple .*' | sed 's/ -o examples.simple//; s/ && :.*//')
[ -z "$WINDOWS" ] || L=$(awk '/^build examples.simple\.exe/ { on = 1 } on && /^  LINK_LIBRARIES = / { sub(/^  LINK_LIBRARIES = /, ""); print; exit }' build.ninja | sed 's/\$\(.\)/\1/g; s|\\|/|g')
[ -n "$L" ] || { echo "link.sh: no list of libraries in $AURORA_BUILD"; exit 1; }
AL='-Wl,--start-group libaurora_mtx.a libaurora_os.a libaurora_vi.a libaurora_core.a libaurora_gx.a libaurora_kpad.a libaurora_wpad.a libaurora_pad.a libaurora_si.a -Wl,--end-group'
# mods with code may use the game's own functions and variables (not those of the menu toolkit or of the system)
{ echo '{'; nm -g --defined-only -f posix "$O/libgame_renamed.a" "$O"/game_*.o 2>/dev/null | awk 'NF >= 2 && ($1 ~ /^_Z/ && $1 !~ /^_Z(S|NS[a-z]|NKS[a-z]|T|n|d)/ || $1 ~ /^(lbl|fn|s?[A-Z][A-Za-z0-9]*)_/) { print "\"" $1 "\";" }' | sort -u; echo '};'; } > "$O/exports.txt"
if [ -z "$WINDOWS" ]; then
link() { clang++ -m64 -no-pie -Wl,--dynamic-list="$O/exports.txt" -Wl,--gc-sections -Wl,-z,muldefs "$O"/pc_*.o "$O"/game_*.o -Wl,--start-group $1 "$O/libgame_renamed.a" "$O/libsdk.a" -Wl,--end-group $L $AL -Wl,--no-demangle -o "$O/$EXE" 2> "$O/link.log" || true; }
else
# low addresses as well: a fixed place below 2 GB. The manifest makes UTF-8 the encoding of file names and settings.
${P}windres "$R/tools/windows.rc" -I "$R/tools" -O coff -o "$O/windows.o"
link() { clang++ $T -fuse-ld=lld -static -pthread -Wl,--subsystem,windows -Wl,--disable-dynamicbase,--disable-high-entropy-va,--image-base,0x10000000 -Wl,--gc-sections -Wl,--allow-multiple-definition -Wl,--error-limit=0 "$O"/pc_*.o "$O"/game_*.o "$O/windows.o" -Wl,--start-group $1 "$O/libgame_renamed.a" "$O/libsdk.a" -Wl,--end-group $L $AL -Wl,--no-demangle -o "$O/$EXE" 2> "$O/link.log" || true; }
fi
rm -f "$O/$EXE"; link
python3 "$R/tools/stubs.py" "$O/link.log" "$O/stubs.s" $TS; clang $T -c "$O/stubs.s" -o "$O/stubs.o"
link "$O/stubs.o"
if [ -n "$WINDOWS" ]; then
    # the list for the mods: what the program really has of it, code and variables apart; mods are linked with libgame-exports.a
    ${P}nm --defined-only "$O/$EXE" | python3 "$R/tools/exports.py" "$O/exports.txt" > "$O/exports.def"
    L="$O/exports.def $L"; link "$O/stubs.o"
    ${P}dlltool -m i386:x86-64 -d "$O/exports.def" -l "$O/libgame-exports.a"
fi
[ -f "$O/$EXE" ] || { grep -vE 'in function|warning' "$O/link.log" | head -20; exit 1; }
mkdir -p "$O/resources"; cp "$R"/resources/* "$O/resources/"
[ -z "$WINDOWS" ] || cp "$R"/work/win/dl/dawn/bin/*.dll "$R"/work/win/dl/sdl/SDL3-*/x86_64-w64-mingw32/bin/SDL3.dll "$O/"
