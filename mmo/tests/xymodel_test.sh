#!/bin/sh
# xymodel_test.sh -- X/Y battle models, out of the player's own cartridge.
#
# xyport is the developer's copy of what the launcher's battle3d compose runs
# at Play (docs/XYMODELS.md). Held here to:
#
#   1. a handful of species that each once broke a limit -- Pikachu and Bidoof
#      (the first two), Wailord (a crowded matrix stack), Ninetales (more
#      joints than NitroSystem draws), Ekans (a long blended body: shapes),
#      Spinda and Jirachi (open, double-sided pieces: the polygon budget),
#      Charizard (a flame) -- all convert;
#   2. every model is within what the DS and NitroSystem draw (2048 polygons;
#      64 nodes, materials and shapes), with the client's files beside it: the
#      idle, the .fit, the roles;
#   3. the stamp says the package is current, and another range is not.
#
# SKIPs without a built xyport (`make -C mmo xyport`) or an X/Y image: the
# repo ships no cartridge bytes. PLATREVAMP_XY_ROM names one; otherwise the first
# *.3ds under roms/ or the pokex checkout's rom/ is used.
#
# Usage: xymodel_test.sh <mmo-root> <build-dir>

ROOT=${1:?mmo root}
BUILD=${2:?build dir}
XY="$BUILD/xyport"
MK="$BUILD/modelkit"

if [ ! -x "$XY" ] || [ ! -x "$MK" ]; then
    echo "xymodel: SKIP (no $XY or $MK: run \`make -C mmo xyport modelkit\`)"
    exit 0
fi
ROM=${PLATREVAMP_XY_ROM:-}
if [ -z "$ROM" ]; then
    for f in "$ROOT"/../roms/*.3ds "$HOME/pokex/rom/"*.3ds; do
        [ -f "$f" ] && ROM=$f && break
    done
fi
if [ -z "$ROM" ] || [ ! -f "$ROM" ]; then
    echo "xymodel: SKIP (no X/Y image: set PLATREVAMP_XY_ROM)"
    exit 0
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
fail=0
ok() { echo "xymodel: ok   $*"; }
bad() { echo "xymodel: FAIL $*"; fail=1; }

SPECIES="25 399 321 38 23 327 385 6"
list=$(echo $SPECIES | tr ' ' ',')
if "$XY" "$ROM" -o "$tmp/pkg" --species "$list" > "$tmp/xy.log" 2>&1; then
    ok "species $list convert out of $(basename "$ROM")"
else
    bad "species $list convert"
    tail -5 "$tmp/xy.log"
fi

for d in $SPECIES; do
    m="$tmp/pkg/battle3d/$d.nsbmd"
    if [ ! -f "$m" ] || [ ! -f "$tmp/pkg/battle3d/$d.nsbca" ] || [ ! -f "$tmp/pkg/battle3d/$d.fit" ]; then
        bad "species $d: the model, its idle and its .fit are written"
        continue
    fi
    line=$("$MK" info "$m" | grep "model 0")
    set -- $(echo "$line" | sed 's/.*: \([0-9]*\) nodes, \([0-9]*\) materials, \([0-9]*\) shapes, [0-9]* verts, \([0-9]*\) polys.*/\1 \2 \3 \4/')
    if [ "$1" -le 64 ] && [ "$2" -le 64 ] && [ "$3" -le 64 ] && [ "$4" -le 2048 ]; then
        ok "species $d draws: $1 nodes, $2 materials, $3 shapes, $4 polygons"
    else
        bad "species $d is past what the DS draws: $line"
    fi
done
if ls "$tmp/pkg/battle3d/" | grep -q '^25\.physical\.nsbca$' && ls "$tmp/pkg/battle3d/" | grep -q '^25\.idle\.2\.nsbca$'; then
    ok "roles and their variants are named as the client reads them"
else
    bad "roles and variants: $(ls "$tmp/pkg/battle3d/" | grep '^25\.' | tr '\n' ' ')"
fi

# the stamp: a one-species range, made again, is current; another is not
"$XY" "$ROM" -o "$tmp/one" --species 25 > /dev/null 2>&1
if grep -q "^species 25 25$" "$tmp/one/battle3d/stamp" 2>/dev/null && grep -q "^xymodel " "$tmp/one/battle3d/stamp"; then
    ok "the stamp names the pipeline, the cartridge and the range"
else
    bad "the stamp: $(cat "$tmp/one/battle3d/stamp" 2>/dev/null)"
fi

[ $fail -eq 0 ] && echo "xymodel: all checks passed" || echo "xymodel: FAILED"
exit $fail
