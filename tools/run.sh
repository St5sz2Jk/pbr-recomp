#!/bin/bash
# run.sh shot|window|debug FILES... : shot = off-screen, saves work/run/shot.ppm; debug = off-screen in gdb with a backtrace
# No FILES: the game itself, from the unpacked disc in DISC/files
# FILES: textures, or models with @ in front; paths start at the disc folder. Settings: ANIM FRAME TURN TRACE TESTZ EVERY FROM KEYS (see src/pc/input.cpp)
. "$(dirname "$0")/env.sh"; M=$1; shift
W=work/run${RUN:+/$RUN}; mkdir -p "$W/user" "$W/cache" # RUN=name: a folder of its own, for runs at the same time
a=(); for f in "$@"; do case $f in @*) a+=("@$DISC/${f#@}");; *) a+=("$DISC/$f");; esac; done
o=(--dev-bind /dev/dri /dev/dri --ro-bind /sys /sys --chdir "$R/$W")
for v in VOLUME VOLUME_MUSIC VOLUME_EFFECTS VOLUME_CRIES VOLUME_ANNOUNCER VOLUME_CROWD DUMP_TEXTURES PICTURE SHARP_TEXT ASPECT SPEEDUP SPEEDUP_HOLD PAD_TEST KEY_LENGTH GPU_TIMES TEMPO MIX LATE FPS_FROM TEAM0 TEAM1 HOME_BUTTON PIPEWIRE_NODE SILENT FPS_COUNTER SOUND_AHEAD SDL_AUDIO_DEVICE_SAMPLE_FRAMES SCREEN_640 SDL_LOGGING RESOLUTION FPS ANTIALIASING SHARP_TEXTURES SHADOWS SOFT_EFFECTS SKIP REPORT FULLSCREEN VSYNC SOUND_FILE CLOCK SDL_AUDIO_DRIVER SLOW ANIM FRAME TURN TRACE TESTZ KEYS EVERY FROM REAL_KEYS; do [ -n "${!v:-}" ] && o+=(--setenv $v "${!v}"); done
mkdir -p mods; o+=(--setenv DISC_FILES "$DISC/files" --setenv MODS_DIR "${MODS_DIR:-$([ $M = window ] && echo "$R/mods" || echo "$R/$W/mods")}"); cmd=("$R/${OUT:-work/out}/pbr-recomp")
# Tests start without a save, unless SAVE_DIR names a folder in work/run
case $M in window) S=${SAVE_DIR:-saves};; *) S=${SAVE_DIR:-test-saves}; [ -n "${SAVE_DIR:-}" ] || rm -rf "$W/test-saves";; esac
o+=(--setenv SAVE_DIR "$R/$W/$S")
case $M in
    shot) o+=(--setenv SHOT 1);;
    debug) o+=(--setenv SHOT 1); cmd=(gdb -q -batch -ex 'set debuginfod enabled off' -ex run -ex bt --args "${cmd[@]}");;
    window) o+=(--setenv XDG_RUNTIME_DIR "$XDG_RUNTIME_DIR" --setenv WAYLAND_DISPLAY "$WAYLAND_DISPLAY" --ro-bind "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY")
        # game controllers: only the devices that this user may read. The sandbox gets no news from udev, so SDL looks by itself.
        o+=(--ro-bind-try /run/udev /run/udev --setenv SDL_JOYSTICK_DISABLE_UDEV 1 --setenv SDL_HIDAPI_UDEV 0); [ -d /dev/input ] && o+=(--dev-bind /dev/input /dev/input)
        for d in /dev/hidraw*; do [ -r "$d" ] && [ -w "$d" ] && o+=(--dev-bind "$d" "$d"); done
        for s in pipewire-0 pulse; do [ -e "$XDG_RUNTIME_DIR/$s" ] && o+=(--ro-bind "$XDG_RUNTIME_DIR/$s" "$XDG_RUNTIME_DIR/$s"); done;; # sound
    *) sed -n 2,4p "$0"; exit 2;;
esac
box "${o[@]}" -- "${cmd[@]}" "${a[@]}"
