#!/bin/sh
# (ETAPA 6/10) What the FORMULA prototype would cost in XIP: the same source, compiled by the pi32v2 toolchain with
# the firmware's own flags (-Oz), one non-inlined entry point, no firmware headers, no tables. The number is a size
# from a real object file of the target's compiler -- not a measurement on an FM-1.
#
#   sh tools/formula_size.sh
set -e
TC=${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}
CL=$TC/pi32v2/bin/clang
[ -x "$CL" ] || { echo "formula_size: no pi32v2 clang at $CL (set JIELI_TOOLCHAIN)"; exit 2; }
OUT=build/formula_size.o
"$CL" -target pi32v2 -Oz -ffunction-sections -fdata-sections -c prototypes/formula/size.c -o "$OUT"
SIZE=$(readelf -sW "$OUT" | awk '$4=="FUNC" && $8=="formula_render_pi32" {print $3}')
HELP=$(readelf -sW "$OUT" | awk '$4=="FUNC" && $8=="f32" {print $3}')
TOTAL=$((SIZE + HELP))
echo "formula_size: formula_render_pi32 $SIZE B + f32 $HELP B = $TOTAL B of XIP (pi32v2, -Oz)"
echo "$TOTAL" > build/formula_size.txt
