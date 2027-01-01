#!/bin/bash
# build.sh [--fast]: compiles the game code and the port to work/out/pbr-recomp. --fast skips the game code.
set -e; . "$(dirname "$0")/env.sh"
[ "$OS" != Windows_NT ] || exec bash tools/build-windows.sh "$@"
[ "$1" = --fast ] || { japanese_files; rm -rf work/gen; python3 tools/tables.py "$DISC/sys/main.dol" work/gen; box -- python3 tools/compile_game.py; }
# the menu toolkit's header, from the version in the Aurora build
IM=$(sed -n 's/^FETCHCONTENT_SOURCE_DIR_IMGUI:PATH=//p' "$AURORA_BUILD/CMakeCache.txt"); mkdir -p work/imgui; cp "${IM:-$AURORA_BUILD/_deps/imgui-src}"/{imgui,imconfig,imstb_truetype}.h work/imgui/
rm -f work/out/{game,sdk,pc}_*.o; box -- bash tools/link.sh; ls -la work/out/pbr-recomp
