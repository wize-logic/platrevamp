#!/bin/sh
# inproc_view_test.sh — the frame handoff inside one process.
#
# A desktop release runs the window on a thread of the game's own process, and
# there the S-times frames skip the page: the game composes into one of three
# slots and the window takes the newest (the pc_view.c patch, "the handoff
# inside one process"). The one way a triple buffer fails is a slot written
# while the other side holds it, which on screen is a picture torn between two
# frames that no screenshot reproduces.
#
# PC_VIEW_INPROC_CHECK stands a reader thread up in the bare game: it claims
# the channel, holds each frame a few milliseconds the way an upload would,
# and checks the frame is still the one the game published into that slot.
# This boots the new-game replay at --hd3d 2 and 16:9 with it on, and reads
# the verdict the game prints at exit.
#
# SKIPs without a fused build, the ROM or the replay.
#
# Usage: inproc_view_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: inproc_view_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: inproc_view_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: inproc_view_test.sh <mmo-root> <build-dir> <engine-dir>}

FUSED="$BUILD/fused/pokeplatinum"
ROM="$ENGINE/build/rom/pokeplatinum.us.nds"
REPLAY="$ENGINE/pc/replays/new-game.txt"

echo "the frame handoff inside one process:"
for f in "$FUSED" "$ROM" "$REPLAY"; do
    if [ ! -f "$f" ]; then
        echo "  SKIP no $f"
        exit 0
    fi
done

CHAN="platrevamp-inproc-$$"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/platrevamp-inproc-XXXXXX")
trap 'rm -rf "$TMP"; rm -f "/dev/shm/$CHAN" "/dev/shm/$CHAN.hud"' EXIT INT TERM

rc=0
PC_ROM="$ROM" PC_SAVE=none PC_PACE=0 PC_VIEW="$CHAN" \
PC_HD3D=2 PC_HD3D_DYNAMIC=0 PC_ASPECT=16:9 \
PC_INPUT="$REPLAY" PC_FRAMES=1500 PC_VIEW_INPROC_CHECK=1 \
    timeout -k 5 300 "$FUSED" >"$TMP/run.log" 2>&1 </dev/null || rc=$?

fails=0
ok()  { printf '  ok   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fails=$((fails + 1)); }

if [ "$rc" -ne 0 ]; then
    bad "the game exited $rc"
    tail -n 20 "$TMP/run.log" | sed 's/^/       /'
fi

line=$(sed -n 's/^pc-view: inproc check: //p' "$TMP/run.log" | tail -n 1)
if [ -z "$line" ]; then
    bad "the game printed no verdict"
    tail -n 20 "$TMP/run.log" | sed 's/^/       /'
else
    taken=$(printf '%s\n' "$line" | sed -n 's/^\([0-9]*\) frames taken.*/\1/p')
    torn=$(printf '%s\n' "$line" | sed -n 's/.*, \([0-9]*\) changed while held$/\1/p')
    echo "  $line"
    if [ "${taken:-0}" -ge 50 ]; then
        ok "the window's side took $taken S-times frames out of the slots"
    else
        bad "only ${taken:-0} frames came through the handoff (want 50 or more)"
    fi
    if [ "${torn:-1}" -eq 0 ]; then
        ok "no slot changed while the window's side held it"
    else
        bad "$torn holds saw their slot rewritten -- a torn picture"
    fi
fi

if [ "$fails" -gt 0 ]; then
    echo "inproc_view: $fails check(s) FAILED"
    exit 1
fi
echo "inproc_view: all checks passed"
