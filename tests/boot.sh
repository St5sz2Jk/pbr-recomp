#!/bin/bash
# boot.sh [--accept]: starts the game off-screen, waits for the title screen and compares it with work/reference
. "$(dirname "$0")/../tools/env.sh"; export RUN=test-boot; mkdir -p work/run/$RUN; mkdir -p work/reference; ref=work/reference/title.ppm
rm -f work/run/$RUN/shot.ppm; FRAME=2000 timeout 60 tools/run.sh shot > work/run/$RUN/log.txt 2>&1
[ -f work/run/$RUN/shot.ppm ] || { echo "CRASH  title screen"; exit 1; }
if [ "$1" = --accept ]; then mv work/run/$RUN/shot.ppm $ref; echo "saved  title screen"; exit; fi
[ -f $ref ] || { echo "no reference  title screen"; exit 1; }
d=$(magick compare -metric AE -fuzz 1% $ref work/run/$RUN/shot.ppm null: 2>&1 | cut -d' ' -f1)
[ "$d" = 0 ] && echo "ok  title screen" || { echo "$d pixels differ  title screen"; exit 1; }
