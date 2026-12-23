#!/bin/sh
# heap_test.sh — the field's memory, across map changes, with a crowd on it.
#
# The second check in the suite that runs the fused build, and for the same
# reason as crowd_test.sh: what it defends lives in the engine process and
# nothing that links libplatrevamp.a can see it.
#
# It exists because of a defect every other check passed straight through. A
# remote player is two allocations: a MapObject in the map's object table, which
# a map change throws away, and 192 bytes of HEAP_ID_FIELD2 for the PlayerAvatar
# itself, which it does not — FIELD2 outlives every map change. Forgetting an
# avatar used to mean dropping the pointer, so those 192 bytes stayed gone.
# Measured with twelve remote players, FIELD2's free space fell by exactly 2304
# bytes at every map change and never came back: about twenty-seven map changes
# short of a field that will not load, on a client whose whole point is that
# people walk between maps for hours. Nothing failed, nothing was reported, and
# with no crowd the number did not move at all.
#
# So the check is the number itself. One boot, a crowd of twelve, three map
# changes, and FIELD2's free space read after each one:
#
#   1. it is the same after every map change as after the first — the leak;
#   2. every deletion of a remote-band map object is matched by a freed avatar,
#      which is the mechanism rather than the symptom, and fails louder if the
#      hook stops being reached at all;
#   3. the field heaps are the raised ones and the arena still has room — the
#      APPLICATION raise (mods/platrevamp/src/platrevamp_heap.c) is taken from the
#      main arena's unused tail precisely so nothing already allocated loses
#      room, and a clamp that silently ate it would show up here.
#
# SKIPs when there is no fused build or no ROM to boot, which is every machine
# that has not run `make fused`.
#
# Usage: heap_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: heap_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: heap_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: heap_test.sh <mmo-root> <build-dir> <engine-dir>}

FUSED="$BUILD/fused/pokeplatinum"
ROM="${PC_ROM:-$ENGINE/build/rom/pokeplatinum.us.nds}"
SETTLE="$ENGINE/pc/replays/lab-settle.txt"

if [ ! -x "$FUSED" ]; then
    echo "heap: SKIP (no fused build: run \`make -C mmo fused\`)"
    exit 0
fi
if [ ! -f "$ROM" ] || [ ! -f "$SETTLE" ]; then
    echo "heap: SKIP (no ROM or input script under $ENGINE)"
    exit 0
fi

fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fail=1; }

printf 'name HEAP\n' > "$tmp/min.lab"

# Jubilife, Canalave and Oreburgh: three outdoor maps of quite different sizes,
# and Canalave is the tightest for FIELD1 of every map measured, so a raise that
# did not land shows here first. Warp 0 on each; the port resolves it through the
# destination's own warp table.
printf '3 0\n33 0\n45 0\n' > "$tmp/maps.txt"

echo "the field's memory holds across map changes:"

rc=0
env PLATREVAMP_HEAP_REPORT=1 PLATREVAMP_FAKE_CROWD=12 PLATREVAMP_ASSERT=warn \
    PC_ROM="$ROM" PC_SAVE="$tmp/min.sav" PC_LAB="$tmp/min.lab" \
    PC_LAB_AT=1800 PC_FRAMES=30000 PC_PACE=0 PC_INPUT="$SETTLE" \
    PC_SWEEP="$tmp/maps.txt" PC_SWEEP_OUT="$tmp/sweep.txt" \
    "$FUSED" > "$tmp/run.log" 2>&1 || rc=$?

if [ "$rc" -ne 0 ]; then
    bad "a crowd of twelve walks three maps (exit $rc)"
    sed -n '$p' "$tmp/run.log"
    exit 1
fi

# Every map the sweep was given loaded. A map that never settles is reported by
# the port and ends the sweep, so a short file is a failure and not a shrug.
maps=$(grep -c ' clean ' "$tmp/sweep.txt" 2>/dev/null || echo 0)
if [ "$maps" -eq 3 ]; then
    ok "three maps load with twelve remote players on them"
else
    bad "three maps load with twelve remote players on them ($maps did)"
fi

# The leak. Every "map settled" line carries FIELD2's free space; with the crowd
# freed properly there is exactly one distinct value among them.
grep 'heaps at map settled' "$tmp/run.log" \
    | sed 's/.*FIELD2 free \([0-9]*\).*/\1/' | sort -u > "$tmp/field2.txt"
distinct=$(wc -l < "$tmp/field2.txt")
if [ "$distinct" -eq 1 ]; then
    ok "FIELD2 free space is the same after every map change ($(cat "$tmp/field2.txt") bytes)"
else
    bad "FIELD2 free space is the same after every map change ($distinct values: $(tr '\n' ' ' < "$tmp/field2.txt"))"
fi

# The mechanism. The counters are cumulative, so the last line is the whole run;
# they must be equal AND non-zero — equal-at-zero would mean the delete hook is
# never reached, which is what the leak looked like before it was fixed.
last=$(grep 'platrevamp: avatars --' "$tmp/run.log" | tail -1)
deletes=$(echo "$last" | sed 's/.*-- \([0-9]*\) remote deletes.*/\1/')
freed=$(echo "$last" | sed 's/.*deletes, \([0-9]*\) freed.*/\1/')
if [ -n "$deletes" ] && [ "$deletes" -gt 0 ] && [ "$deletes" = "$freed" ]; then
    ok "every remote map object deleted took its avatar with it ($deletes)"
else
    bad "every remote map object deleted took its avatar with it ($deletes deleted, $freed freed)"
fi

# The raise, and that it came from the arena rather than from anything already
# allocated: the init line prints what was asked for and what the arena had left
# afterwards. A clamp would have made the two disagree.
init=$(grep 'platrevamp: heaps at init' "$tmp/run.log" | tail -1)
if echo "$init" | grep -q 'APPLICATION +0x23000' \
   && ! grep -q 'the arena has' "$tmp/run.log"; then
    ok "APPLICATION is raised by the full amount, out of the arena's spare"
else
    bad "APPLICATION is raised by the full amount, out of the arena's spare ($init)"
fi

if [ "$fail" -eq 0 ]; then
    echo "heap: all checks passed"
else
    echo "heap: FAILED"
fi
exit "$fail"
