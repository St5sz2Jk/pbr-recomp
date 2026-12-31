#!/bin/bash
# run-windows.sh FILES...: starts the Windows program in Wine, off-screen, for tests on Linux; the picture is work/win/run/shot.ppm
# The settings are those of run.sh, as environment variables. No network, home hidden.
. "$(dirname "$0")/env.sh"
W=$R/work/win/run${RUN:+/$RUN}; mkdir -p "$W/user" "$W/cache" "$W/mods" "$R/work/win/prefix"
a=(); for f in "$@"; do case $f in @*) a+=("@Z:$DISC/${f#@}");; *) a+=("Z:$DISC/$f");; esac; done
o=(--dev-bind /dev/dri /dev/dri --ro-bind /sys /sys --ro-bind /opt /opt --chdir "$W" --setenv WINEPREFIX "$R/work/win/prefix" --setenv WINEDEBUG "${WINEDEBUG:--all}"
    --setenv DISC_FILES "Z:$DISC/files" --setenv MODS_DIR "Z:${MODS_DIR:-$W/mods}" --setenv SAVE_DIR "Z:$W/${SAVE_DIR:-test-saves}" --setenv SHOT 1)
for v in PICTURE FRAME EVERY FROM KEYS ANIM TURN TRACE RESOLUTION ASPECT FPS CLOCK SLOW REPORT TEAM0 TEAM1 STADIUM SOUND_FILE REAL_KEYS FPS_COUNTER ANTIALIASING RANDOM CHECK_FILES; do [ -n "${!v}" ] && o+=(--setenv $v "${!v}"); done
[ -n "$SAVE_DIR" ] || rm -rf "$W/test-saves"
box "${o[@]}" -- wine "$R/work/win/out/pbr-recomp.exe" "${a[@]}"
