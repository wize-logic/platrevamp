#!/bin/sh
# 3ds/tests/remap_ab.sh -- what a VRAM bank remap costs the tile cache.
#
# Boots a .3dsx under the new-game replay for a fixed wall clock and keeps the
# frame-time report. Two binaries through this give the A/B for 11.13; one
# gives the flip rate on its own.
#
#   3ds/tests/remap_ab.sh <file.3dsx> <seconds> <out-dir>
#
# A FIXED WALL CLOCK, NOT A FIXED FRAME COUNT, because the emulator cannot be
# told to stop at frame N and a slower build reaches fewer frames of the same
# replay in the same time. perf_report.py --compare is what lines two runs up
# again; it matches windows on their first frame.
set -eu

app=${1:?usage: remap_ab.sh <file.3dsx> <seconds> <out-dir>}
secs=${2:?}
out=${3:?}

card=$HOME/.local/share/azahar-emu/sdmc/3ds/pokeplatinum
mkdir -p "$card" "$out"

# The ship path: an absent present.txt and an absent bg.txt are both `gpu`,
# which is the one that expands tiles at all. BG=gpu6 (or soft, gpu2) writes
# that word instead -- 11.14's A/B is the same binary under two words.
rm -f "$card/present.txt" "$card/bg.txt" "$card/perf-report.txt"
# A save on the card puts CONTINUE on the title screen and the frame-addressed
# script then walks a different menu (11.18); the desktop reference runs with
# none. Moved aside into the output directory, never deleted.
for sv in "$card"/*.sav; do [ -e "$sv" ] && mv "$sv" "$out/$(basename "$sv").aside"; done
[ -n "${BG:-}" ] && echo "$BG" > "$card/bg.txt"
cp pc/replays/new-game.txt "$card/input.txt"

# hold:a gets past the diagnostic screen; the script on the card drives
# everything after that. Start at the end runs the teardown, which is what
# writes `closed 1` -- a report without it is missing its last window.
SPEED=${SPEED:-1000} \
INPUT="wait:3 hold:a:1 wait:$secs hold:m:1 wait:3" \
    3ds/tests/azahar_shot.sh "$app" "" "${WARMUP:-12}" >"$out/boot.log" 2>&1 \
    || echo "remap_ab: the emulator exited non-zero; the report is still read" >&2

rm -f "$card/input.txt"
if [ ! -s "$card/perf-report.txt" ]; then
    echo "remap_ab: no report at $card/perf-report.txt" >&2
    exit 1
fi
cp "$card/perf-report.txt" "$out/perf-report.txt"

sed -n 's/^\(frames\|windows\|window-frames\|closed\|bg-tiles\|bg-atlas-slots\|bg-drawn\|bg-quads\|bg-form\|bg-verts\|bg-form-frames\) /\1 /p' \
    "$out/perf-report.txt"
awk '$1=="w" {n++; r+=$NF} END {if (n) printf "remaps-per-window %.2f over %d window(s)\n", r/n, n}' \
    "$out/perf-report.txt"
