#!/bin/sh
# mapformat_test.sh — MAPFORMATS.md against the trees and the cartridge it counted.
#
# MAPFORMATS.md is a page of numbers and nothing else in the tree produces them,
# so nothing else notices when they go stale. Half of them came out of two
# retail ROMs, which no checkout has and this cannot re-derive. The other half
# came out of the pokeplatinum and pokeheartgold trees, which are pinned
# submodules -- and those are exactly the numbers a submodule bump moves: a
# script command named, a struct field added, a header decompiled.
#
# So this re-derives the decomp half and requires the page to say it. A number
# that moves here means the page was measured against a tree that no longer
# exists, which is worse than no page at all: the whole point of it is that the
# next reader does not go and count again.
#
# The page's last section is the answer that came out of all of it -- no
# converter, and the two kinds that have no oracle refused by name rather than
# by not being recognised. Two things there are code and not prose, so they are
# checked as code: `tools/modport.sh` names `map` and `text` in its refusal, and
# handed a recipe line asking for one it exits non-zero having written nothing.
#
# The Gen 5 half of the page is the one part a machine here CAN re-derive, since
# the image is a file rather than a checkout: it reads the same numbers back out
# of a Black cartridge with the engine port's own reader, the way the page says
# it took them. It is the measurement that says walkability -- free across the
# two Gen 4 games -- is a guess between three bits in Gen 5, which is most of
# why the answer is what it is.
#
# SKIPs when either checkout is absent, like datacheck and world; the Gen 5 half
# SKIPs without a cartridge (PLATREVAMP_GEN5_ROM) or python3. The refusal checks
# never SKIP.
#
# Usage: mapformat_test.sh <mmo-root> [engine-dir]
set -eu

ROOT=${1:?usage: mapformat_test.sh <mmo-root> [engine-dir]}
REPO=$(CDPATH= cd -- "$ROOT/.." && pwd)
ENGINE=${2:-${ENGINE_DIR:-$HOME/decomp/pokeplatinum}}
SRC5="${PLATREVAMP_GEN5_ROM:-$ENGINE/../pokeblack/baserom.nds}"
PORTER="$ROOT/tools/modport.sh"

DOC="$ROOT/MAPFORMATS.md"
# The maintained checkouts when they are on this machine, the submodules when
# they are not; tools/decomp_dir.sh is the rule and the header line below says
# which tree each count came out of, because a count with no path is how one
# checkout's measurement became a claim about another.
PL=$("$ROOT/tools/decomp_dir.sh" pokeplatinum 2>/dev/null || echo "")
HG=$("$ROOT/tools/decomp_dir.sh" pokeheartgold 2>/dev/null || echo "")

PL_SCRCMD="$PL/include/data/scripts/scrcmd.h"
HG_SCRCMD="$HG/src/data/fieldmap/script_cmd_table.h"
PL_HEADERS="$PL/include/data/map_headers.h"
HG_HEADERS="$HG/src/data/map_headers.h"
PL_ATTRS="$PL/include/constants/field/map.h"
HG_ATTRS="$HG/include/terrain_attributes.h"
PL_MATRIX="$PL/include/constants/field/map_matrix.h"
HG_MATRIX="$HG/include/map_matrix.h"
PL_LAND="$PL/src/overlay005/land_data.c"

fail=0
echo "the map-format page, the trees it counted and the cartridge agree:"
echo "  (platinum $PL)"
echo "  (heartgold $HG)"

ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fail=$((fail + 1)); }

# The terrain verdict on that page was wrong once because it was measured
# against the frozen submodules while the repo read the maintained trees. The
# guard against that happening again is that the enums the new verdict rests on
# have to still be there, in the tree this run actually read.
check_enum() {
    if [ -f "$2" ] && grep -q "$3" "$2"; then
        ok "$1"
    else
        bad "$1 (looked in $2)"
    fi
}
check_enum "platinum still names its tile behaviours" \
    "$PL/include/constants/field/map_tile_behaviors.h" "enum TileBehavior"
check_enum "heartgold still names its tile behaviours" \
    "$HG/include/constants/metatile_behavior.h" "enum TILE_BEHAVIOR"
if grep -q "26 guesses about what a tile does" "$DOC" \
        && ! grep -q "That was true of the pinned submodules" "$DOC"; then
    bad "the page's terrain verdict still says a remap table has no oracle"
else
    ok "the page's terrain verdict names the trees it was measured against"
fi

# The page is prose and wraps where it likes, so match it as one line with runs
# of whitespace squeezed: a sentence that reflows is not a drift.
flat=$(tr '\n' ' ' < "$DOC" | tr -s ' ')

says() {
    case "$flat" in
    *"$1"*) ok "$2" ;;
    *)      bad "$2 (the page does not say \"$1\")" ;;
    esac
}

same() {
    if [ "$2" = "$3" ]; then ok "$1 is $3"
    else bad "$1: the page says $3, the checkout says $2"; fi
}

# --- the answer, and the two kinds it refuses by name ---
#
# A refusal that reads "not a kind this tool ports" is indistinguishable from a
# gap somebody could close by writing more code. These two are not gaps.
says "the answer is **no converter**" "the page answers the converter question"
says "refuses those two kinds **by name**" "the page says the refusal is by name"

if grep -q '^    map|text)' "$PORTER"; then
    ok "the porter driver refuses map and text as their own case"
else
    bad "tools/modport.sh no longer names map and text in its kind switch"
fi
if grep -q 'MAPFORMATS.md' "$PORTER"; then
    ok "and the refusal points at the measurement"
else
    bad "the refusal no longer cites MAPFORMATS.md"
fi

# The live half of that: a recipe line asking for a map is turned down. The
# driver identifies the image before it reads a line, so this needs a cartridge
# -- any cartridge whose code the line names.
echo "a recipe that asks for a map is turned down:"
if [ ! -f "$SRC5" ]; then
    echo "  SKIP (no cartridge at $SRC5; set PLATREVAMP_GEN5_ROM)"
elif ! command -v python3 > /dev/null 2>&1; then
    echo "  SKIP (no python3 to run the porter)"
else
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    mkdir -p "$tmp/pkg" "$tmp/out"
    printf 'id = "probe"\n' > "$tmp/pkg/mod.toml"
    printf 'IRBO  map  nimbasa  jubilife\n' > "$tmp/pkg/port.recipe"
    if sh "$PORTER" "$ENGINE" "$tmp/pkg" "$SRC5" "$tmp/out" \
            > "$tmp/log" 2>&1; then
        bad "a map line is refused"
    elif grep -q "refused rather than unported" "$tmp/log" \
            && [ -z "$(ls -A "$tmp/out")" ]; then
        ok "a map line is refused by name, writing nothing"
    else
        bad "a map line is refused by name, writing nothing"
        tail -3 "$tmp/log"
    fi
fi

# --- the Gen 5 numbers, re-derived out of the cartridge ---
echo "the Gen 5 half of the page is what the cartridge says:"
if [ ! -f "$SRC5" ]; then
    echo "  SKIP (no Gen 5 cartridge at $SRC5; set PLATREVAMP_GEN5_ROM)"
elif ! command -v python3 > /dev/null 2>&1; then
    echo "  SKIP (no python3 to run the reader)"
elif [ ! -f "$ENGINE/pc/modport.py" ]; then
    echo "  SKIP (no engine reader at $ENGINE/pc/modport.py)"
else
    probe=$(python3 - "$ENGINE" "$SRC5" <<'PYEOF'
import struct
import sys
from pathlib import Path

sys.path.insert(0, sys.argv[1] + "/pc")
from modport import NitroRom          # the port's reader; never write one here

rom = NitroRom(Path(sys.argv[2]))
print("code=%s" % rom.code)

narcs = [n for n, (off, size) in rom.files.items()
         if size >= 16 and rom.data[off:off + 4] == b"NARC"]
print("narcs=%d" % len(narcs))

# Gen 4's land-data container: four u32 sizes and the sections after them.
containers = 0
for name in narcs:
    try:
        members = rom.narc_members(name)
    except SystemExit:
        continue
    if len(members) < 50:
        continue
    hits = 0
    for m in members:
        if len(m) < 0x10:
            continue
        a, b, c, d = struct.unpack_from("<4I", m, 0)
        if a + b + c + d + 0x10 == len(m):
            hits += 1
    if hits > len(members) // 2:
        containers += 1
print("gen4containers=%d" % containers)

members = rom.narc_members("a/0/0/8")
print("mapmembers=%d" % len(members))

models = grids = tiles = 0
bits = {0: 0, 15: 0, 16: 0, 23: 0}
for m in members:
    sec = struct.unpack_from("<4I", m, 4)
    if m[sec[0]:sec[0] + 4] == b"BMD0":
        models += 1
    if sec[2] - sec[1] != 8196:
        continue
    if struct.unpack_from("<HH", m, sec[1]) != (32, 32):
        continue
    grids += 1
    values = struct.unpack_from("<2048I", m, sec[1] + 4)
    tiles += 2048
    for bit in bits:
        mask = 1 << bit
        bits[bit] += sum(1 for v in values if v & mask)
print("models=%d" % models)
print("grids=%d" % grids)
print("tiles=%d" % tiles)
for bit in sorted(bits):
    print("bit%d=%.1f" % (bit, 100.0 * bits[bit] / tiles))
PYEOF
) || probe=""

    field() { echo "$probe" | sed -n "s/^$1=//p"; }

    if [ -z "$probe" ]; then
        bad "the Gen 5 cartridge reads through the port's own reader"
    else
        same "the cartridge's game code" "$(field code)" "IRBO"
        same "Black's NARC count" "$(field narcs)" "237"
        same "archives holding Platinum's land-data container" \
             "$(field gen4containers)" "0"
        says "**Black has none**" "the page says no archive holds it"
        same "members in a/0/0/8" "$(field mapmembers)" "649"
        same "members whose first section is a model" "$(field models)" "649"
        same "members with a readable 32x32 grid" "$(field grids)" "384"
        same "tiles counted over them" "$(field tiles)" "786432"

        # The whole point of the section: Gen 4's collision bit is dead here,
        # and three others are live at a plausible density with nothing to
        # choose between them.
        same "Gen 4's collision bit, in Black" "$(field bit15)" "0.0"
        same "Black tiles with bit 0 set" "$(field bit0)" "41.3"
        same "Black tiles with bit 16 set" "$(field bit16)" "47.2"
        same "Black tiles with bit 23 set" "$(field bit23)" "52.4"
    fi
fi


for f in "$DOC" "$PL_SCRCMD" "$HG_SCRCMD" "$PL_HEADERS" "$HG_HEADERS" \
         "$PL_ATTRS" "$HG_ATTRS" "$PL_MATRIX" "$HG_MATRIX" "$PL_LAND"; do
    if [ ! -f "$f" ]; then
        echo "mapformat: SKIP (no $f -- the decomp half only)"
        if [ "$fail" -eq 0 ]; then
            echo "mapformat: all checks passed (decomp half skipped)"
        else
            echo "mapformat: $fail check(s) FAILED"
        fi
        exit "$fail"
    fi
done

# --- terrain attributes: the four-byte step that starts the whole comparison ---
pl_off=$(awk '/define TERRAIN_ATTRIBUTES_OFFSET/ { print $3 }' "$PL_ATTRS")
hg_off=$(awk '/define TERRAIN_ATTRIBUTES_OFFSET/ { print $3 }' "$HG_ATTRS")
same "Platinum's terrain-attribute offset" "$pl_off" "0x10"
same "HeartGold's terrain-attribute offset" "$hg_off" "0x14"
pl_sz=$(awk '/define TERRAIN_ATTRIBUTES_SIZE/ { print $3 }' "$PL_ATTRS")
hg_sz=$(awk '/define TERRAIN_ATTRIBUTES_SIZE/ { print $3 }' "$HG_ATTRS")
same "Platinum's terrain-attribute block" "$pl_sz" "0x800"
same "HeartGold's terrain-attribute block" "$hg_sz" "0x800"
says "0x800 bytes, 32 × 32 \`u16\`" "the page still calls the block 32 by 32"

# The behaviour/collision split the page calls free is Platinum's own.
grep -q 'define TERRAIN_ATTRIBUTES_COLLISION_SHIFT *15' "$PL_ATTRS" \
    && ok "the collision bit is still 15" \
    || bad "Platinum moved TERRAIN_ATTRIBUTES_COLLISION_SHIFT off 15"
grep -q 'define TERRAIN_ATTRIBUTES_TILE_BEHAVIOR_MASK *0xFF' "$PL_ATTRS" \
    && ok "the behaviour mask is still the low byte" \
    || bad "Platinum moved TERRAIN_ATTRIBUTES_TILE_BEHAVIOR_MASK off 0xFF"

# Neither tree names a value. The moment one does, the page's "no oracle" is
# wrong and the wall it describes has a door in it.
if grep -rqs 'TERRAIN_ATTR[A-Z_]*_[A-Z]' "$PL_ATTRS" "$HG_ATTRS" \
     --include='*.h' 2>/dev/null \
   && grep -rqs 'enum.*[Tt]errain.*[Bb]ehavior' "$PL/include" "$HG/include"; then
    bad "a terrain-behaviour enum now exists; the page says neither tree names one"
else
    ok "neither checkout names a terrain-behaviour value"
fi

# --- land data: the header order the page prints, read back out of the loader ---
order=$(sed -n '/LandDataHeader_Load(NARC/,/^}/p' "$PL_LAND" \
        | sed -n 's/.*landDataHeader->\([A-Za-z]*\)Size.*/\1/p' | tr '\n' ' ')
same "Platinum's land-data header order" \
     "$(echo $order)" "terrainAttributes mapProps mapModel bdhc"

# --- matrix: the one ceiling the page says is in the engine, not the data ---
pl_w=$(awk '/define MAP_MATRIX_MAX_WIDTH/ { print $3 }' "$PL_MATRIX")
hg_max=$(awk '/define MAP_MATRIX_MAX_SIZE/ { print $3 }' "$HG_MATRIX")
same "Platinum's matrix width cap" "$pl_w" "30"
same "HeartGold's matrix cell cap" "$hg_max" "799"
says "47 × 17 = 799 cells" "the page still names HeartGold's world matrix"

# --- script commands: the count that says there is no conversion ---
pl_cmds=$(grep -c '^ *ScriptCommand(' "$PL_SCRCMD")
hg_cmds=$(sed 's,//.*,,' "$HG_SCRCMD" | grep -c '^ *[A-Za-z_][A-Za-z0-9_]*, *$')
same "Platinum's script command count" "$pl_cmds" "840"
same "HeartGold's script command count" "$hg_cmds" "853"

# Same handler name at the same opcode, compared position for position.
sed -n 's/^ *ScriptCommand( *[A-Za-z0-9_]* *, *ScrCmd_\([A-Za-z0-9_]*\) *).*/\1/p' \
    "$PL_SCRCMD" | tr 'A-Z' 'a-z' > "${TMPDIR:-/tmp}/mapfmt.pl.$$"
sed 's,//.*,,' "$HG_SCRCMD" \
    | sed -n 's/^ *ScrCmd_\([A-Za-z0-9_]*\), *$/\1/p' | tr 'A-Z' 'a-z' \
    > "${TMPDIR:-/tmp}/mapfmt.hg.$$"
agree=$(paste "${TMPDIR:-/tmp}/mapfmt.pl.$$" "${TMPDIR:-/tmp}/mapfmt.hg.$$" \
        | awk -F'\t' '$1 != "" && $1 == $2' | wc -l | tr -d ' ')
rm -f "${TMPDIR:-/tmp}/mapfmt.pl.$$" "${TMPDIR:-/tmp}/mapfmt.hg.$$"
same "opcodes holding the same handler in both" "$agree" "26"

# --- map headers: the counts the table publishes ---
pl_maps=$(grep -c '^ *\[MAP_[A-Z0-9_]*\] *= *{' "$PL_HEADERS")
hg_maps=$(grep -c '^ *\[MAP_[A-Z0-9_]*\] *= *{' "$HG_HEADERS")
same "Platinum's map header count" "$pl_maps" "593"
same "HeartGold's map header count" "$hg_maps" "540"

# --- the one field at the same offset, which is the whole map-header claim ---
grep -q 'u16 eventsArchiveID;' "$PL/include/map_header.h" \
    && grep -q 'u16 eventsBank;' "$HG/include/map_header.h" \
    && ok "both map headers still carry an events bank" \
    || bad "a map header renamed its events bank; the 0x10 row is stale"

if [ "$fail" -eq 0 ]; then
    echo "mapformat: all checks passed"
else
    echo "mapformat: $fail check(s) FAILED"
fi
exit "$fail"
