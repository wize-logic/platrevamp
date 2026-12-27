#!/bin/sh
# threads_test.sh — the picture does not depend on how many threads draw it.
#
# Boots a wild battle and a contest, whose opening wipes rewrite the display
# registers on every row, drawn on one thread and on eight, and compares every
# frame. Both used to differ there (docs/OWN_ENGINE.md, 0.10).
#
# SKIPs without a fused build or the ROM.
#
# Usage: threads_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: threads_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: threads_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: threads_test.sh <mmo-root> <build-dir> <engine-dir>}

if [ ! -x "$BUILD/fused/pokeplatinum" ] || [ ! -f "$ENGINE/build/rom/pokeplatinum.us.nds" ]; then
    echo "threads: SKIP (no fused build or ROM)"
    exit 0
fi
if python3 "$ROOT/tools/ref_frames.py" threads --engine "$ENGINE" \
        --binary "$BUILD/fused/pokeplatinum"; then
    echo "threads: all checks passed"
else
    echo "threads: FAILED"
    exit 1
fi
