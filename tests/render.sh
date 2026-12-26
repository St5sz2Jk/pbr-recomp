#!/bin/bash
# render.sh [--accept]: draws the models of models.txt off-screen and compares them with work/reference.
# --accept makes the new pictures the reference. The pictures are game content, so they stay out of git.
. "$(dirname "$0")/../tools/env.sh"; export RUN=test-render; mkdir -p work/run/$RUN; mkdir -p work/reference work/render; fail=0
draw() { rm -f work/run/$RUN/shot.ppm; ANIM=$2 FRAME=$3 timeout 40 tools/run.sh shot "@$1" > work/run/$RUN/log.txt 2>&1; [ -f work/run/$RUN/shot.ppm ] && mv work/run/$RUN/shot.ppm "$4"; }
while read -r f anim frame name; do
    [[ $f = \#* || -z $f ]] && continue
    n=${f//\//_}_${anim}_$frame.ppm; ref=work/reference/$n; new=work/render/$n; rm -f "$new"
    if [ "$1" = --accept ]; then draw "$f" "$anim" "$frame" /dev/null; draw "$f" "$anim" "$frame" "$ref" && echo "saved  $name" || { echo "CRASH  $name"; fail=1; }; continue; fi
    [ -f "$ref" ] || { echo "no reference  $name"; fail=1; continue; }
    # the shaders of a new material are compiled in the background and can miss the first run, so try twice
    for try in 1 2; do
        draw "$f" "$anim" "$frame" "$new" || { r=CRASH; break; }
        d=$(magick compare -metric AE -fuzz 1% "$ref" "$new" null: 2>&1 | cut -d' ' -f1); r="$d pixels differ"; [ "$d" = 0 ] && { r=ok; break; }
    done
    [ "$r" = ok ] || fail=1; echo "$r  $name"
done < tests/models.txt
exit $fail
