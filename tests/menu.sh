#!/bin/bash
# menu.sh [--accept]: from the title through the lesson about the pointer to the main menu, compared with work/reference
. "$(dirname "$0")/../tools/env.sh"; export RUN=test-menu; mkdir -p work/run/$RUN; mkdir -p work/reference; ref=work/reference/menu.ppm
rm -f work/run/menu/shot.ppm; RUN=menu FRAME=3760 KEYS="1900:A 2500:@200,300 2700:A 2900:A 3100:@320,145 3200:A 3400:A 3600:A" timeout 60 tools/run.sh shot > work/run/menu.txt 2>&1
[ -f work/run/menu/shot.ppm ] || { echo "CRASH  main menu"; exit 1; }
if [ "$1" = --accept ]; then mv work/run/menu/shot.ppm $ref; echo "saved  main menu"; exit; fi
[ -f $ref ] || { echo "no reference  main menu"; exit 1; }
d=$(magick compare -metric AE -fuzz 1% $ref work/run/menu/shot.ppm null: 2>&1 | cut -d' ' -f1)
[ "$d" = 0 ] && echo "ok  main menu" || { echo "$d pixels differ  main menu"; exit 1; }
