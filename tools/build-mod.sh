#!/bin/bash
# build-mod.sh FOLDER NAME GAME_FILE [FILE...]: builds the code of a mod and puts it into mods/NAME: code/linux-x86_64.so for the Linux
# game, code/windows-x86_64.dll for the Windows one, whichever of the two is built here. The same mod folder works on both.
# GAME_FILE (- for none) is compiled like the game's own code, the FILEs like the port's (with Dear ImGui, for pages in the menu; none: without it).
# FOLDER has mod.ini too. Variables: GAME_FLAGS, PAGE_FLAGS for the two kinds; MODS=folder:folder instead of mods
set -e; H=$(readlink -f "$1"); NAME=$2; shift 2; P=$(readlink -f "$(dirname "$0")/.."); PLACES=${MODS:-$P/mods}
. "$P/tools/env.sh"; [ "$OS" != Windows_NT ] || H=$(cygpath -m "$H"); mkdir -p "$H/out"; made=
one() { # linux | windows
    local ab=$AURORA_BUILD ad=$AURORA_DIR im; [ $1 = linux ] || { ab=$R/work/win/aurora-build; ad=$R/work/win/aurora; }
    im=$(sed -n 's/^FETCHCONTENT_SOURCE_DIR_IMGUI:PATH=//p' "$ab/CMakeCache.txt"); im=${im:-$ab/_deps/imgui-src}
    box --ro-bind "$H" "$H" --bind "$H/out" "$H/out" --ro-bind "$im" "$im" --setenv SYSTEM $1 --setenv GAME_FLAGS "$GAME_FLAGS" --setenv PAGE_FLAGS "$PAGE_FLAGS" --setenv IM "$im" --setenv AD "$ad" -- bash "$R/tools/build-mod-in.sh" "$H" "${@:2}"
}
[ ! -f work/out/pbr-recomp ] || { one linux "$@"; made="$made linux-x86_64.so"; }
[ ! -f work/win/out/libgame-exports.a ] || { one windows "$@"; made="$made windows-x86_64.dll"; }
[ -n "$made" ] || { echo "build the game first: there is no work/out/pbr-recomp and no work/win/out/libgame-exports.a in $R"; exit 1; }
[ "$OS" = Windows_NT ] && places=("$PLACES") || IFS=: read -ra places <<< "$PLACES"
for m in "${places[@]}"; do
    d="$m/$NAME"; mkdir -p "$d/code"; cp --remove-destination "$H/mod.ini" "$d/"
    for f in $made; do cp "$H/out/$f" "$d/code/$f.new"; mv -f "$d/code/$f.new" "$d/code/$f"; ls -la "$d/code/$f"; done
done
