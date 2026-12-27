#!/bin/sh
# own_test.sh — our own engine (engine/own), without the game or a ROM.
#
# Builds engine/own/src with each engine/own/tests/*_test.c against its own
# headers and nothing else, warnings as errors, and runs it. Then holds that
# src/ and include/ name no game or Nitro header by a relative path either: the
# include path already hides them, and "../" is the one way around that.
#
# Usage: own_test.sh <engine-dir>
set -eu

OWN=${1:?usage: own_test.sh <engine-dir>}/own
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM

fail=0
for t in "$OWN"/tests/*_test.c; do
    n=$(basename "$t" .c)
    if ${CC:-cc} -std=gnu99 -Wall -Wextra -Werror -I"$OWN/include" -o "$tmp/$n" \
            "$t" "$OWN"/src/*.c -lm && "$tmp/$n"; then
        echo "  ok   $n"
    else
        echo "  FAIL $n"
        fail=1
    fi
done

if grep -nE '^[[:space:]]*#[[:space:]]*include[[:space:]]*["<]\.\.' -r "$OWN/src" "$OWN/include"; then
    echo "  FAIL src/ and include/ reach no header outside engine/own"
    fail=1
else
    echo "  ok   src/ and include/ reach no header outside engine/own"
fi

if [ "$fail" -eq 0 ]; then echo "own: all checks passed"; else echo "own: FAILED"; fi
exit "$fail"
