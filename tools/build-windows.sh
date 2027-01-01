#!/bin/bash
# build-windows.sh [--fast]: compiles the game and the port for Windows, on Linux or on Windows, to work/win/out/pbr-recomp.exe.
# Run setup-windows.sh once before. TABLES=--empty builds without a disc, to check the code; the game does not work then. --fast skips the game code.
set -e; . "$(dirname "$0")/env.sh"; O=work/win/out; mkdir -p "$O"
[ "$1" = --fast ] || { japanese_files; rm -rf work/gen; python3 tools/tables.py "${TABLES:-$DISC/sys/main.dol}" work/gen; box -- python3 tools/compile_game.py --windows; }
IM=$(ls -d work/win/aurora-build/_deps/imgui-src); mkdir -p work/imgui; cp "$IM"/{imgui,imconfig,imstb_truetype}.h work/imgui/
rm -f "$O"/{game,sdk,pc}_*.o; box --setenv WINDOWS 1 -- bash tools/link.sh; ls -la "$O/pbr-recomp.exe"
# the folder to take to a Windows PC. It contains tables from your disc, so it is not for sharing.
P=work/win/pbr-recomp; mkdir -p "$P/mods" "$P/disc"; cp -r "$O/resources" "$O/SDL3.dll" "$O/webgpu_dawn.dll" "$P/"
$([ "$OS" = Windows_NT ] || echo x86_64-w64-mingw32-)strip -o "$P/pbr-recomp.exe" "$O/pbr-recomp.exe"; du -sh "$P"
