#!/bin/bash
# save-patches.sh: writes the commits of branch pc in work/decomp to patches/decomp. Commit there first.
set -e; . "$(dirname "$0")/env.sh"
[ -z "$(git -C work/decomp status --porcelain)" ] || { echo 'work/decomp has changes that are not committed'; exit 1; }
rm -f patches/decomp/*.patch
git -C work/decomp format-patch -q -N --zero-commit --no-signature -o "$R/patches/decomp" "$DECOMP_COMMIT"..pc; ls patches/decomp
