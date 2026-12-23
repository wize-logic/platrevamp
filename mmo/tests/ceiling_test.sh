#!/bin/sh
# ceiling_test.sh — every ceiling this build raised above the engine's own, and
# what the build does when one is taken away again.
#
# The other fused-build checks defend a behaviour: a crowd stands on a map
# (crowd_test.sh), the field's memory holds across map changes (heap_test.sh), a
# sixteen-glyph name survives a round trip (name_test.sh). This one defends the
# raises themselves, and it exists because those checks turned out not to.
#
# Measured, one ceiling at a time, by booting with the environment variable that
# puts it back to the engine's own number: with the object table at 64, the
# animation list at 80, FIELD1 unraised, FIELD2 unraised — and with all four at
# once — a crowd of twelve still stands on the new-game map with nothing
# reported, and still walks Jubilife, Canalave and Oreburgh with all three
# loading clean and no pool running out. FIELD1 has 69 KB spare on the tightest
# of those maps with no raise at all. So no map this suite can drive is tight
# enough for a raise to be load-bearing, every existing check passes with every
# raise removed, and a behavioural check for these is not available here.
# Whether the raises are needed by a real crowd on the busiest maps is a live
# session's question — 14.1.
#
# SUPERSEDED FOR THE CROWD, 2026-10-02: they are load-bearing past twelve. A
# sweep of the forty busiest maps with 24 and 48 synthetic players crashed at
# the engine's 160 system tasks and asserted at 80 objects and 88 animation
# managers; at 160, 200 and 512 tasks sixty-four stood on all forty clean
# (mods/platrevamp/src/platrevamp_crowd.c has the table). The paragraph above stays
# true of a crowd of twelve.
#
# What is available is the value the engine was actually built with, said by the
# code that builds it, plus the wall itself:
#
#   1. each field heap names the size the engine asked for beside the size it was
#      created at, printed from inside the engine's own Heap_Create site — so a
#      lowered default changes the number and a patch that stops applying loses
#      the line entirely, which is the silent failure 6.7.8 is about;
#   2. a heap this build does NOT raise is created at the engine's size, so the
#      hook is not quietly adding room everywhere;
#   3. the object table is read back through MapObjectMan_GetMaxObjects, the
#      engine's own accessor over the table it built — 64 here would mean our
#      number never reached it -- and the animation list and the main loop's
#      system tasks are what the field and the system asked for;
#   4. a starved field heap stops the process on the heap trap rather than
#      corrupting: FIELD1 and FIELD2 each shrunk past what a map load needs, and
#      each must say "a heap is full" and abort. This is the one trap in
#      platrevamp_crowd.c that nothing else in the suite has ever fired — the
#      texture check in crowd_test.sh accepts whichever of the three catches it.
#
# Not covered here and covered elsewhere: the crowd number itself is
# crowd_test.sh (sixty-four requested, sixty-four live — the glue refuses past
# PLATREVAMP_ENTITY_NETID_CEIL, so lowering it fails there), the name width is
# name_test.sh, and APPLICATION's raise and its clamp are heap_test.sh.
#
# SKIPs when there is no fused build or no ROM to boot, which is every machine
# that has not run `make fused`. Three boots, about eight seconds each.
#
# Usage: ceiling_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: ceiling_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: ceiling_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: ceiling_test.sh <mmo-root> <build-dir> <engine-dir>}

FUSED="$BUILD/fused/pokeplatinum"
ROM="${PC_ROM:-$ENGINE/build/rom/pokeplatinum.us.nds}"
SETTLE="$ENGINE/pc/replays/lab-settle.txt"

# The inventory. Each is the default in mods/platrevamp/src/, and lowering one there
# without lowering it here is what this check is for.
FIELD1_EXTRA=$((0x1E000))
FIELD2_EXTRA=$((0x4000))
MAP_OBJECTS=160
OVERWORLD_ANIMS=200
MAIN_TASKS=512

if [ ! -x "$FUSED" ]; then
    echo "ceiling: SKIP (no fused build: run \`make -C mmo fused\`)"
    exit 0
fi
if [ ! -f "$ROM" ] || [ ! -f "$SETTLE" ]; then
    echo "ceiling: SKIP (no ROM or input script under $ENGINE)"
    exit 0
fi

fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fail=1; }

printf 'name CEILING\n' > "$tmp/min.lab"

# boot TAG [VAR=VALUE ...] — one lab run into the field with a crowd on it.
# Echoes the exit status; the caller reads "$tmp/TAG.log". Each boot gets its own
# save: a second boot onto an existing one takes a different path into the field.
boot() {
    _tag=$1; shift
    env "$@" \
        PLATREVAMP_HEAP_REPORT=1 PLATREVAMP_FAKE_CROWD=12 \
        PC_ROM="$ROM" PC_SAVE="$tmp/$_tag.sav" PC_LAB="$tmp/min.lab" \
        PC_LAB_AT=1800 PC_FRAMES=2600 PC_PACE=0 PC_INPUT="$SETTLE" \
        "$FUSED" > "$tmp/$_tag.log" 2>&1 && echo 0 || echo $?
}

# "platrevamp: field heap FIELD1 -- engine 0xc4000, built 0xe2000 (+0x1e000)"
# -> the built size minus the size the engine asked for, in decimal.
heap_delta() {
    _line=$(grep -m1 "field heap $1 --" "$2" || true)
    [ -n "$_line" ] || { echo none; return; }
    _eng=$(echo "$_line" | sed 's/.*engine \(0x[0-9a-f]*\).*/\1/')
    _got=$(echo "$_line" | sed 's/.*built \(0x[0-9a-f]*\).*/\1/')
    echo $(( _got - _eng ))
}

echo "every ceiling this build raised is the size the engine was built with:"

rc=$(boot base)
if [ "$rc" -ne 0 ]; then
    bad "the field comes up with twelve remote players on it (exit $rc)"
    tail -3 "$tmp/base.log" | sed 's/^/       /'
    echo "ceiling: FAILED"
    exit 1
fi

got=$(heap_delta FIELD1 "$tmp/base.log")
if [ "$got" = "$FIELD1_EXTRA" ]; then
    ok "FIELD1 is created $FIELD1_EXTRA bytes above the size the engine asked for"
else
    bad "FIELD1 is created $FIELD1_EXTRA bytes above the engine's (it is $got)"
fi

got=$(heap_delta FIELD2 "$tmp/base.log")
if [ "$got" = "$FIELD2_EXTRA" ]; then
    ok "FIELD2 is created $FIELD2_EXTRA bytes above the size the engine asked for"
else
    bad "FIELD2 is created $FIELD2_EXTRA bytes above the engine's (it is $got)"
fi

# FIELD3 is in the hook's table and deliberately unraised. If this moves, the
# adjustment is being applied to heaps nobody measured.
got=$(heap_delta FIELD3 "$tmp/base.log")
if [ "$got" = "0" ]; then
    ok "FIELD3, which this build does not raise, is the engine's own size"
else
    bad "FIELD3, which this build does not raise, is the engine's own size (it is $got)"
fi

# The engine's own accessor over the table it built, not our capacity function.
pools=$(grep -m1 'platrevamp: pools --' "$tmp/base.log" || true)
built=$(echo "$pools" | sed -n 's/.*map objects \([0-9]*\) built.*/\1/p')
if [ "$built" = "$MAP_OBJECTS" ]; then
    ok "the map object table the engine built holds $MAP_OBJECTS, not its own 64"
else
    bad "the map object table the engine built holds $MAP_OBJECTS, not its own 64 (it holds ${built:-nothing it said})"
fi

anims=$(echo "$pools" | sed -n 's/.*anims \([0-9]*\) asked.*/\1/p')
if [ "$anims" = "$OVERWORLD_ANIMS" ]; then
    ok "the field asks for $OVERWORLD_ANIMS animation managers, not the engine's 80"
else
    bad "the field asks for $OVERWORLD_ANIMS animation managers, not the engine's 80 (it asks ${anims:-nothing it said})"
fi

tasks=$(echo "$pools" | sed -n 's/.*tasks \([0-9]*\) asked.*/\1/p')
if [ "$tasks" = "$MAIN_TASKS" ]; then
    ok "the main loop was built for $MAIN_TASKS system tasks, not the engine's 160"
else
    bad "the main loop was built for $MAIN_TASKS system tasks, not the engine's 160 (it says ${tasks:-nothing})"
fi

echo "a field heap with no room stops the run instead of corrupting:"

# Shrink each field heap past what the map load needs and check the trap in
# platrevamp_crowd.c is what ends the run. The amounts are measured: FIELD1 still
# loads the map at -0x20000 and segfaults after an engine assertion at -0x40000
# (which is the corruption the trap exists for, and PLATREVAMP_ASSERT=fatal stops
# it), so the starve has to be past where Heap_Alloc itself gives up. FIELD2
# still loads at -0x10000.
for h in "FIELD1 -0x80000" "FIELD2 -0x18000"; do
    heap=${h% *}
    by=${h#* }
    rc=$(boot "starve_$heap" "PLATREVAMP_HEAP_${heap}_EXTRA=$by")
    if [ "$rc" -ne 0 ] && grep -q '^platrevamp: a heap is full' "$tmp/starve_$heap.log"; then
        ok "$heap shrunk by $by stops on the heap trap (exit $rc)"
    else
        bad "$heap shrunk by $by stops on the heap trap (exit $rc)"
        tail -3 "$tmp/starve_$heap.log" | sed 's/^/       /'
    fi
done

[ "$fail" -eq 0 ] || { echo "ceiling: FAILED"; exit 1; }
echo "ceiling: all checks passed"
