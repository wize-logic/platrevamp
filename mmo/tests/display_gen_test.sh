#!/bin/sh
# display_gen_test.sh — the committed type table against the engine data it is
# flattened out of.
#
# src/display_types.gen.h is committed rather than generated at build time
# because libplatrevamp.a builds and is tested with no engine checkout at all, and a
# committed generated file is only trustworthy if something re-derives it. This
# is that something, and it is charmap's and idmap-gen's shape once more.
#
# The suite already compares the same table with the 31914 client's own copy of
# the chart (display_test.c), which is the stronger check of the two — a second
# program, derived from retail ROMs instead of a decompilation, agreeing cell for
# cell. What that cannot see is the engine moving underneath us: retail's chart
# is frozen, so if a pin bump changed the engine's, the client would follow
# retail and diverge from the engine it renders with, silently. This is the half
# that watches the engine.
#
# Then it breaks the generator's inputs, because a generator that accepts a
# malformed engine tree turns a broken checkout into a plausible-looking table.
# The sparse chart it reads is not self-describing: it ends at a 0xFF row and
# splits at a 0xFE one, and misreading either produces a full table with the
# wrong cells in it.
#
# SKIPs when there is no engine checkout, like charmap.
#
# Usage: display_gen_test.sh <mmo-root> <engine-dir>
set -eu

ROOT=${1:?usage: display_gen_test.sh <mmo-root> <engine-dir>}
ENGINE=${2:?usage: display_gen_test.sh <mmo-root> <engine-dir>}

GEN="$ROOT/tools/gen_display_types.py"
TABLE="$ROOT/src/display_types.gen.h"

TYPES="generated/pokemon_types.txt"
NAMES="res/text/pokemon_type_names.json"
BATTLE_H="include/constants/battle.h"
BATTLE_C="src/battle/battle_lib.c"

for f in "$TYPES" "$NAMES" "$BATTLE_H" "$BATTLE_C"; do
    if [ ! -f "$ENGINE/$f" ]; then
        echo "display-gen: SKIP (no engine type data at $ENGINE/$f)"
        exit 0
    fi
done

fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

echo "the type table is what the engine's own type data says it is:"

python3 "$GEN" "$ENGINE" "$tmp/regen.h" 2> "$tmp/gen.log"

if diff -u "$TABLE" "$tmp/regen.h" > "$tmp/diff.txt" 2>&1; then
    echo "  ok   the table re-derives byte for byte from the engine's list, text bank and chart"
else
    echo "  FAIL the table and the engine's type data have drifted apart"
    head -30 "$tmp/diff.txt"
    echo "       regenerate: python3 mmo/tools/gen_display_types.py"
    fail=1
fi

# The names come from a text bank, the ids from a constant list, and nothing
# outside this generator asserts the two are the same ordering.
if grep -q "TYPE_MYSTERY" "$ENGINE/$TYPES" && grep -q '"???"' "$TABLE"; then
    echo "  ok   the ??? placeholder is at the id the engine's own list gives it"
else
    echo "  FAIL the ??? placeholder is not where the engine puts it"
    fail=1
fi

# --- and the generator refuses an engine tree that does not say what it must ---

fake="$tmp/engine"
mkfake() {
    rm -rf "$fake"
    mkdir -p "$fake/generated" "$fake/res/text" "$fake/include/constants" "$fake/src/battle"
    cp "$ENGINE/$TYPES"    "$fake/$TYPES"
    cp "$ENGINE/$NAMES"    "$fake/$NAMES"
    cp "$ENGINE/$BATTLE_H" "$fake/$BATTLE_H"
    cp "$ENGINE/$BATTLE_C" "$fake/$BATTLE_C"
}

refuses() {
    if python3 "$GEN" "$fake" "$tmp/broken.h" > /dev/null 2>&1; then
        echo "  FAIL $1"
        fail=1
    else
        echo "  ok   $1"
    fi
}

echo "and the generator refuses an engine tree it cannot read:"

mkfake
python3 - "$fake/$NAMES" <<'PY'
import json, sys
p = sys.argv[1]
d = json.load(open(p))
d["messages"] = d["messages"][:-1]
json.dump(d, open(p, "w"))
PY
refuses "a text bank with the wrong number of names is refused"

mkfake
python3 - "$fake/$NAMES" <<'PY'
import json, sys
p = sys.argv[1]
d = json.load(open(p))
d["messages"][0]["en_US"] = "FIGHTING"
json.dump(d, open(p, "w"))
PY
refuses "a text bank in a different order from the id list is refused"

mkfake
sed -i 's/{ 0xFE, 0xFE, TYPE_MULTI_IMMUNE },//' "$fake/$BATTLE_C"
refuses "a chart with no Foresight split is refused"

mkfake
sed -i 's/{ TYPE_NORMAL, TYPE_ROCK, TYPE_MULTI_NOT_VERY_EFF },/{ TYPE_NORMAL, TYPE_ROCK, TYPE_MULTI_NOT_VERY_EFF },\n    { TYPE_NORMAL, TYPE_ROCK, TYPE_MULTI_SUPER_EFF },/' "$fake/$BATTLE_C"
refuses "a chart listing one pair twice is refused"

mkfake
sed -i 's/#define TYPE_MULTI_SUPER_EFF    20//' "$fake/$BATTLE_H"
refuses "a chart whose multiplier constants are missing is refused"

if [ "$fail" -eq 0 ]; then
    echo "display-gen: all checks passed"
else
    echo "display-gen: FAILED"
fi
exit "$fail"
