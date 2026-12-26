#!/bin/bash
# update-decomp.sh [REF]: moves our patches onto a newer decomp version (default core/all) and pins it.
# After a conflict: fix it in work/decomp, `git rebase --continue`, and run this again with the same REF.
set -e; . "$(dirname "$0")/env.sh"
git -C work/decomp fetch -q origin; new=$(git -C work/decomp rev-parse "origin/${1:-core/all}" 2>/dev/null || git -C work/decomp rev-parse "$1^{commit}")
[ "$(git -C work/decomp merge-base pc "$new")" = "$new" ] || git -C work/decomp rebase -q --onto "$new" "$DECOMP_COMMIT" pc
sed -i "s/^DECOMP_COMMIT=.*/DECOMP_COMMIT=$new/" pins.env
tools/save-patches.sh; echo "now on ${new:0:8}; next: tools/build.sh and tests/render.sh"
