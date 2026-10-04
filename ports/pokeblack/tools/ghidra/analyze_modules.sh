#!/usr/bin/env bash
# Run Ghidra over the module images and write out what it decided about each.
#
#   tools/ghidra/analyze_modules.sh [module ...]
#
# With no arguments it does all of them, which takes a while. GHIDRA points at
# the install; MODULES and LAYOUTS override the input and output directories.

set -euo pipefail

GHIDRA="${GHIDRA:-$HOME/.local/opt/ghidra_12.0.4_PUBLIC}"
BASE="${BASE:-build/black.us/base}"
MODULES="${MODULES:-$BASE/modules}"
LAYOUTS="${LAYOUTS:-$BASE/layouts}"
PROJECT="${PROJECT:-$BASE/ghidra}"
SCRIPTS="$(cd "$(dirname "$0")" && pwd)"

if [[ ! -x "$GHIDRA/support/analyzeHeadless" ]]; then
    echo "no Ghidra at $GHIDRA -- set GHIDRA" >&2
    exit 1
fi

mkdir -p "$LAYOUTS" "$PROJECT"

names=("$@")
if [[ ${#names[@]} -eq 0 ]]; then
    mapfile -t names < <(python3 -c "
import json
for m in json.load(open('$BASE/modules.json')):
    print(m['name'])")
fi

for name in "${names[@]}"; do
    # A module that already has a layout is left alone, so an interrupted sweep
    # picks up where it stopped. FORCE=1 re-reads everything.
    [[ -s "$LAYOUTS/$name.layout" && "${FORCE:-0}" -ne 1 ]] && continue

    load=$(python3 -c "
import json
for m in json.load(open('$BASE/modules.json')):
    if m['name'] == '$name':
        print('0x%08X' % m['load'])
        break
else:
    raise SystemExit('unknown module $name')")

    # Analysis has hung on a module before -- minutes at no CPU -- so it is
    # time-boxed, and each module gets its own project rather than sharing one.
    # A module that runs out of time has no layout and stays bytes.
    echo "== $name at $load"
    mkdir -p "$PROJECT/$name"
    timeout "${GHIDRA_TIMEOUT:-600}" "$GHIDRA/support/analyzeHeadless" "$PROJECT/$name" black \
        -import "$MODULES/$name.bin" \
        -processor ARM:LE:32:v5t \
        -loader BinaryLoader -loader-baseAddr "$load" \
        -scriptPath "$SCRIPTS" \
        -preScript seed_disassembly.py \
        -postScript export_layout.py "$LAYOUTS/$name.layout" \
        -deleteProject 2>&1 |
        grep -E "seed_disassembly:|export_layout:|ERROR" || true
done
