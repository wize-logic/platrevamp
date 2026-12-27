#!/bin/sh
# own_frames_test.sh — our 2D renderer draws the game's own screens.
#
# Plays five scenes, and rebuilds each frame's layers, 3D view included, as an
# engine/own scene. Drawn by own_render, every pixel has to be what the DS
# renderer drew, to within its rounding, rows with settings of their own too.
#
# Then draws the same scenes from what the game asked engine/own for, without
# looking at the DS at all: a difference is something the game set and nobody
# told the scene (engine/own/compat/display.c).
#
# SKIPs without a fused build or the ROM.
#
# Usage: own_frames_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: own_frames_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: own_frames_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: own_frames_test.sh <mmo-root> <build-dir> <engine-dir>}

if [ ! -x "$BUILD/fused/pokeplatinum" ] || [ ! -f "$ENGINE/build/rom/pokeplatinum.us.nds" ]; then
    echo "own_frames: SKIP (no fused build or ROM)"
    exit 0
fi
if python3 "$ROOT/tools/ref_frames.py" own --engine "$ENGINE" \
        --binary "$BUILD/fused/pokeplatinum"; then
    echo "own_frames: all checks passed"
else
    echo "own_frames: FAILED"
    exit 1
fi
