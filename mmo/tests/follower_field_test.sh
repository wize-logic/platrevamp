#!/bin/sh
# follower_field_test.sh — a Pokemon walking behind the player, in a running field.
#
# `follower_test.c` checks the arithmetic and `billboard_test.sh` checks the
# renderer row. Neither of them puts one on a map. This does: it mints a save
# with a party, boots the field onto it, walks the player, and asks the
# rasterizer whether a second body appeared.
#
# WHY TWO RUNS. The lab applies its recipe at PC_LAB_AT and saves, and the party
# it gives is not live on the field of that same run -- the first headless drive
# of this reported "party holds 0" for eight hundred frames after `party 1 5 0`
# had demonstrably been applied. So a run mints and a second run plays, which is
# the shape every one of these needs and is worth stating once here.
#
# WHY THE PLAYER HAS TO WALK. A follower is seated on the player's own tile and
# MOVEMENT_TYPE_FOLLOW_PLAYER only moves it when the player moves, so a run that
# settles and stands still draws the follower's billboard exactly where the
# player's already is. The polygon diff then finds nothing and the whole feature
# looks broken while working perfectly. The input script walks south and back.
#
# What it measures, in order:
#
#   1. a party with nothing that can walk gets no follower, and says so -- the
#      silent version of this is indistinguishable from the tick never running,
#      which is the bug that cost the most time here.
#   2. a party with a Bulbasaur seats one, at the graphics id the generated
#      table resolves and the package planted.
#   3. it DRAWS: the rasterizer's own polygon list gains a 32x32 quad that the
#      same walk without a follower does not have.
#   4. the height rule bites: a Steelix is one of the 31 large ones and the
#      new-game bedroom is indoors, so it is refused BY NAME rather than drawn
#      through a wall.
#   5. it TALKS: an A press on the tile it is standing on runs a reaction out of
#      the carried condition table, and the line it prints is that reaction's
#      own -- checked against the package rather than against a number typed
#      here, so the interpreter and the table cannot drift apart quietly.
#   6. and an A press somewhere else is refused by name, so "the press never
#      arrived" and "the press arrived and the Pokemon was elsewhere" are not
#      the same silence.
#   7. and the bubble is DRAWN: the reaction names one of HeartGold's fourteen
#      emotes and a 32-wide quad the same drive did not have a moment earlier
#      appears above the follower. Two boots of one script, which is sound
#      because the run is deterministic; the poly list is the only place a
#      headless run can see the 3D layer at all.
#
# SKIPs without a fused build, a Platinum image, the settle replay, python3, or
# a filled follower package (PLATREVAMP_FOLLOWER_PKG) -- the last because this repo
# ships no cartridge bytes and the package is 3 MB of somebody's own image.
# `tools/portfollow.py --rom <hgss> --pkg <dir>` makes one.
#
# Usage: follower_field_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: follower_field_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: follower_field_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: follower_field_test.sh <mmo-root> <build-dir> <engine-dir>}

FUSED="$BUILD/fused/pokeplatinum"
ROM="${PC_ROM:-$ENGINE/build/rom/pokeplatinum.us.nds}"
SETTLE="$ENGINE/pc/replays/lab-settle.txt"
SRC4="${PLATREVAMP_GEN4_ROM:-$(CDPATH= cd -- "$ROOT/.." && pwd)/roms/pokesoulsilver.nds}"

# Bulbasaur is the first of the band; Steelix is one of the 31 that are 64x64.
BULBASAUR=1
STEELIX=208

if [ ! -x "$FUSED" ]; then
    echo "follower-field: SKIP (no fused build: run \`make -C mmo fused\`)"
    exit 0
fi
if [ ! -f "$ROM" ] || [ ! -f "$SETTLE" ]; then
    echo "follower-field: SKIP (no ROM or settle replay under $ENGINE)"
    exit 0
fi
if ! command -v python3 >/dev/null 2>&1; then
    echo "follower-field: SKIP (no python3)"
    exit 0
fi

fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM

ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fail=1; }

echo "a Pokemon walking behind the player:"

# The package. Reuse one if the caller has it; otherwise fill a throwaway from
# the player's own Gen 4 cartridge, which is what the porter is for.
PKG="${PLATREVAMP_FOLLOWER_PKG:-}"
if [ -z "$PKG" ]; then
    if [ ! -f "$SRC4" ]; then
        echo "follower-field: SKIP (no follower package and no Gen 4 cartridge"
        echo "                at $SRC4; set PLATREVAMP_FOLLOWER_PKG or PLATREVAMP_GEN4_ROM)"
        exit 0
    fi
    if ! python3 "$ROOT/tools/portfollow.py" --rom "$SRC4" \
            --pkg "$tmp/mods/followers" > "$tmp/fill.log" 2>&1; then
        bad "the follower package fills"
        tail -2 "$tmp/fill.log" | sed 's/^/       /'
        exit 1
    fi
    PKG="$tmp/mods/followers"
    ok "filled a follower package ($(sed -n '1s/portfollow: //p' "$tmp/fill.log"))"
fi
MODS_DIR=$(dirname "$PKG")
MODS_ID=$(basename "$PKG")

# Settle, then walk south and back, so the follower steps off the player's tile.
# The added frames start above the settle script's last, which pc-input refuses
# to let decrease.
cp "$SETTLE" "$tmp/walk.txt"
printf '1560 keys DOWN\n1800 keys none\n1860 keys UP\n2100 keys none\n' \
    >> "$tmp/walk.txt"

mint() {
    _w=$1
    printf 'name SHORT\n%s\n' "$2" > "$tmp/$_w.lab"
    env PLATREVAMP_ASSERT=warn PLATREVAMP_HUD=0 PLATREVAMP_LOCAL_SCRIPTS=0 \
        PC_MODS_DIR="$MODS_DIR" PC_MODS="$MODS_ID" \
        PC_ROM="$ROM" PC_SAVE="$tmp/$_w.sav" PC_LAB="$tmp/$_w.lab" \
        PC_LAB_AT=1800 PC_FRAMES=1800 PC_PACE=0 PC_INPUT="$SETTLE" \
        "$FUSED" > "$tmp/$_w.mint.log" 2>&1
}

play() {
    _w=$1
    env PLATREVAMP_ASSERT=warn PLATREVAMP_HUD=0 PLATREVAMP_LABELS=0 \
        PLATREVAMP_LOCAL_SCRIPTS=0 \
        PC_MODS_DIR="$MODS_DIR" PC_MODS="$MODS_ID" \
        PC_ROM="$ROM" PC_SAVE="$tmp/$_w.sav" \
        PC_FRAMES=2200 PC_PACE=0 PC_INPUT="$tmp/walk.txt" \
        PC_DUMP_POLYS=2199-2199 PC_DUMP_POLYS_FILE="$tmp/$_w.polys" \
        "$FUSED" > "$tmp/$_w.log" 2>&1
}

for w in none bulb steel; do
    case $w in
    none)  recipe="# nobody" ;;
    bulb)  recipe="party $BULBASAUR 5 0" ;;
    steel) recipe="party $STEELIX 40 0" ;;
    esac
    rc=0
    mint "$w" "$recipe" || rc=$?
    if [ "$rc" -ne 0 ]; then
        bad "the lab mints a save for '$w' (exit $rc)"
        tail -2 "$tmp/$w.mint.log" | sed 's/^/       /'
        exit 1
    fi
    rc=0
    play "$w" || rc=$?
    if [ "$rc" -ne 0 ]; then
        bad "the field runs with '$w' (exit $rc)"
        tail -2 "$tmp/$w.log" | sed 's/^/       /'
        exit 1
    fi
done

# --- 1. nobody to walk, said out loud --------------------------------------
if grep -q 'no follower (party holds 0' "$tmp/none.log"; then
    ok "an empty party is refused, and the refusal names the count"
else
    bad "an empty party is refused, and the refusal names the count"
    grep -h 'platrevamp: no follower' "$tmp/none.log" | head -1 | sed 's/^/       /'
fi

# --- 2. and a Bulbasaur is seated -------------------------------------------
seated=$(sed -n 's/^platrevamp: follower gfx \([0-9]*\) .*/\1/p' "$tmp/bulb.log" \
    | head -1)
want=$(sed -n 's/^#define MMO_FOLLOWER_GFX_BASE *\([0-9]*\).*/\1/p' \
    "$ROOT/src/follower_index.gen.h" | head -1)
if [ -n "$seated" ] && [ "$seated" = "$want" ]; then
    ok "a Bulbasaur is seated at the band's first graphics id ($seated)"
else
    bad "a Bulbasaur is seated at the band's first graphics id"
    echo "       seated '$seated', table says '$want'"
fi

# --- 3. and the rasterizer drew it ------------------------------------------
quad=$(python3 - "$tmp/none.polys" "$tmp/bulb.polys" <<'PY'
import re, sys

def rects(path):
    out = []
    for line in open(path):
        if not line.startswith('   '):
            continue
        vs = [t for t in line.split() if re.fullmatch(r'-?\d+,-?\d+', t)]
        if len(vs) != 4:
            continue
        pts = [tuple(map(int, v.split(','))) for v in vs]
        xs = sorted(set(p[0] for p in pts))
        ys = sorted(set(p[1] for p in pts))
        if len(xs) == 2 and len(ys) == 2:
            out.append((xs[0], ys[0], xs[1], ys[1]))
    return out

base = set(rects(sys.argv[1]))
new = [r for r in rects(sys.argv[2]) if r not in base]
print(max((r[2] - r[0] for r in new), default=0))
PY
)
if [ "$quad" = "32" ]; then
    ok "and the rasterizer drew a 32-wide body that the same walk without one did not"
else
    bad "and the rasterizer drew a 32-wide body (widest new quad: $quad)"
fi

# --- 3b. it is there while the door is still opening ------------------------
#
# A Platinum map change is a FieldTask from end to end, and this file's tick
# only runs on a settled field -- so until 2026-09-08 the follower could not be
# created until the whole arrival was over, and then appeared underfoot at the
# player's final tile, invisible until their next step. HeartGold creates it in
# map SETUP instead, before the arrival animation, which is what makes it walk
# out of the door with you. The line says which of the two seated it.
#
# PC_SWEEP warps the port between maps, so this is real arrivals rather than a
# walk. What it holds: one follower per map and not one a frame (the arrival
# cannot ask `seated()` -- under a task the lookup finds nothing -- so a create
# driven by that lookup would add one every frame of the fade), and no engine
# assertion from adding an object mid-transition.
printf '3 0\n33 0\n45 0\n' > "$tmp/sweep.maps"
rm -f "$tmp/sweep.sav"
env PLATREVAMP_ASSERT=warn PLATREVAMP_HUD=0 PLATREVAMP_LOCAL_SCRIPTS=0 \
    PC_MODS_DIR="$MODS_DIR" PC_MODS="$MODS_ID" \
    PC_ROM="$ROM" PC_SAVE="$tmp/sweep.sav" PC_LAB="$tmp/bulb.lab" \
    PC_LAB_AT=1800 PC_FRAMES=40000 PC_PACE=0 PC_INPUT="$SETTLE" \
    PC_SWEEP="$tmp/sweep.maps" PC_SWEEP_OUT="$tmp/sweep.out" \
    "$FUSED" > "$tmp/sweep.log" 2>&1 || true
maps=$(grep -c ' clean ' "$tmp/sweep.out" 2>/dev/null || echo 0)
seats=$(grep -c 'platrevamp: follower gfx .* arriving' "$tmp/sweep.log" || true)
late=$(grep -c 'platrevamp: follower gfx .* on a settled map' "$tmp/sweep.log" || true)
asserts=$(grep -c 'assertion failed' "$tmp/sweep.log" || true)
if [ "$maps" -eq 3 ] && [ "$seats" -eq 4 ] && [ "$late" -eq 0 ]; then
    ok "a follower is seated while each of three arrivals is still running"
else
    bad "a follower is seated while each of three arrivals is still running"
    echo "       $maps map(s), $seats arriving, $late late" | sed 's/^/ /'
    grep -h 'platrevamp: follower gfx' "$tmp/sweep.log" | sed 's/^/       /'
fi
if [ "$asserts" -eq 0 ]; then
    ok "and adding one mid-transition asserts nothing"
else
    bad "and adding one mid-transition asserts nothing ($asserts assertion(s))"
fi
# And it is put BEHIND the player rather than on them. That placement is ours
# and not the cartridge's -- HeartGold's own is the player's tile, which only
# looks right there because of arrival machinery this port has no equivalent
# for -- so what is held here is our rule: one tile back along the way they are
# facing, every time.
behind=$(grep -c 'follower gfx .* arriving, behind you' "$tmp/sweep.log" || true)
ontop=$(grep -c 'follower gfx .* on your tile' "$tmp/sweep.log" || true)
if [ "$behind" -eq 4 ] && [ "$ontop" -eq 0 ]; then
    ok "and every one of them is a tile behind the player, never on them"
else
    bad "and every one of them is a tile behind the player, never on them"
    echo "       $behind behind, $ontop on top" | sed 's/^/ /'
    grep -h 'platrevamp: follower gfx' "$tmp/sweep.log" | sed 's/^/       /'
fi
# The tile behind a player who just came through a door IS the door, so some of
# those land on scenery. It waits there unseen until their first step puts it on
# open ground, which is the emerge; what it must never be is drawn standing in a
# wall or inside the trainer.
hid=$(grep -c 'follower hidden until it has ground to stand on' "$tmp/sweep.log" || true)
shown=$(grep -c 'follower back on its feet' "$tmp/sweep.log" || true)
if [ "$hid" -gt 0 ] && [ "$shown" -gt 0 ]; then
    ok "one that lands on scenery waits unseen, and is drawn once it steps off"
else
    bad "one that lands on scenery waits unseen, and is drawn once it steps off"
    echo "       hidden $hid time(s), shown $shown time(s)" | sed 's/^/ /'
fi

# --- 4. the height rule -----------------------------------------------------
#
# A new game stands in the bedroom, which is indoors, and a Steelix is 64x64.
# The rule that refuses it is ours (mmo/DIVERGENCE.md) because Platinum's map
# headers carry no follow mode for HeartGold's to be ported into.
if grep -q 'no follower (too big for this map' "$tmp/steel.log"; then
    ok "a large follower is refused indoors, by name"
elif grep -q 'platrevamp: follower gfx' "$tmp/steel.log"; then
    bad "a large follower is refused indoors: it was seated instead"
else
    bad "a large follower is refused indoors, by name"
    grep -h 'platrevamp: no follower' "$tmp/steel.log" | head -1 | sed 's/^/       /'
fi

# --- 5 and 6. talking to it ------------------------------------------------
#
# The walk above ends with the player standing still and the follower on the
# tile behind. A SHORT tap of UP turns the player round without walking (a held
# one walks, and the follower does not block), and then A is a press at it. The
# press before the turn is the control: same button, wrong tile.
cp "$SETTLE" "$tmp/talk.txt"
printf '1560 keys DOWN\n1740 keys none\n1770 keys A\n1782 keys none\n1800 keys UP\n1804 keys none\n1900 keys A\n1912 keys none\n' \
    >> "$tmp/talk.txt"
env PLATREVAMP_ASSERT=warn PLATREVAMP_HUD=0 PLATREVAMP_LABELS=0 PLATREVAMP_LOCAL_SCRIPTS=0 \
    PLATREVAMP_INTERACT_REPORT=1 \
    PC_MODS_DIR="$MODS_DIR" PC_MODS="$MODS_ID" \
    PC_ROM="$ROM" PC_SAVE="$tmp/bulb.sav" \
    PC_FRAMES=2100 PC_PACE=0 PC_INPUT="$tmp/talk.txt" \
    "$FUSED" > "$tmp/talk.log" 2>&1 || true

said=$(sed -n 's/^platrevamp: follower says reaction \([0-9]*\) .*/\1/p' "$tmp/talk.log" | head -1)
line=$(sed -n "s/^platrevamp: the follower's line \([0-9]*\)$/\1/p" "$tmp/talk.log" | head -1)
if [ -n "$said" ] && [ -n "$line" ]; then
    # The package's own header says where the reactions start; the reaction says
    # which line its first step prints. Read rather than assumed, so this fails
    # when the interpreter and the table disagree instead of when a constant
    # typed here goes stale.
    want=$(python3 -c '
import struct, sys
from pathlib import Path
narc = Path(sys.argv[1]) / ".cooked/narc/platrevamp/follow_talk.narc"
head = (narc / "0").read_bytes()
react_base = struct.unpack_from("<H", head, 14)[0]
row = (narc / str(react_base + int(sys.argv[2]) - 1)).read_bytes()
print(struct.unpack_from("<H", row, 2)[0] - 1)
' "$PKG" "$said")
    if [ "$line" = "$want" ]; then
        ok "an A press at it runs reaction $said and prints that reaction's own line ($line)"
    else
        bad "an A press at it prints the reaction's own line"
        echo "       reaction $said printed line $line, the table says $want"
    fi
else
    bad "an A press at it runs a reaction out of the carried table"
    grep -h "platrevamp: .*follower" "$tmp/talk.log" | tail -3 | sed 's/^/       /'
fi

if grep -q "not the tile faced" "$tmp/talk.log"; then
    ok "and an A press anywhere else is refused by name"
else
    bad "and an A press anywhere else is refused by name"
fi

# --- 7. the bubble ----------------------------------------------------------
#
# 1880 is after the walk and before the press; 1930 is while the emote is up
# (it is created two frames in, rises, then holds thirty). The same script both
# times, so everything that is not the bubble is identical.
#
# THE SECOND FRAME IS MEASURED, NOT REASONED ABOUT, and it moves when anything
# in front of the field changes how long the boot takes. Measured 2026-09-08 a
# frame at a time: the window is 1906..2010 on a boot that walks the port's own
# title, and 1952..2035 on one that goes through the offline character select,
# whose two fades cost about 45 frames. This boot is the former -- it does not
# set PLATREVAMP_OFFLINE, so it is not the front door's offline row. Measure the
# window again rather than nudging the number, because a bubble that stopped
# being drawn looks exactly the same here as one that moved; and keep PC_FRAMES
# above the later dump, since the run stops there and a dump past it never
# happens, which reads as no bubble either.
emote_at() {
    env PLATREVAMP_ASSERT=warn PLATREVAMP_HUD=0 PLATREVAMP_LABELS=0 \
        PLATREVAMP_LOCAL_SCRIPTS=0 \
        PC_MODS_DIR="$MODS_DIR" PC_MODS="$MODS_ID" \
        PC_ROM="$ROM" PC_SAVE="$tmp/bulb.sav" \
        PC_FRAMES=1950 PC_PACE=0 PC_INPUT="$tmp/talk.txt" \
        PC_DUMP_POLYS="$1-$1" PC_DUMP_POLYS_FILE="$2" \
        "$FUSED" > /dev/null 2>&1
}
emote_at 1880 "$tmp/before.polys" || true
emote_at 1930 "$tmp/during.polys" || true

bubble=$(python3 - "$tmp/before.polys" "$tmp/during.polys" <<'PYEOF'
import re, sys

def rects(path):
    out = []
    try:
        lines = open(path)
    except OSError:
        return out
    for line in lines:
        if not line.startswith('   '):
            continue
        vs = [t for t in line.split() if re.fullmatch(r'-?\d+,-?\d+', t)]
        if len(vs) != 4:
            continue
        pts = [tuple(map(int, v.split(','))) for v in vs]
        xs = sorted(set(p[0] for p in pts))
        ys = sorted(set(p[1] for p in pts))
        if len(xs) == 2 and len(ys) == 2:
            out.append((xs[0], ys[0], xs[1] - xs[0], ys[1] - ys[0]))
    return out

base = set(rects(sys.argv[1]))
new = [r for r in rects(sys.argv[2]) if r not in base]
print(max((r[2] for r in new), default=0))
PYEOF
)
if [ "$bubble" = "32" ]; then
    ok "and the emote bubble is drawn: a 32-wide quad the frame before had not"
else
    bad "and the emote bubble is drawn (widest new quad: $bubble)"
    grep -h "platrevamp: the follower's emote\|no emote" "$tmp/talk.log" | head -2 \
        | sed 's/^/       /'
fi

if [ "$fail" -eq 0 ]; then
    echo "follower-field: all checks passed"
else
    echo "follower-field: FAILED"
fi
exit "$fail"
