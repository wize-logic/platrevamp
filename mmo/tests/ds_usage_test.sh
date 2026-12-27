#!/bin/sh
# ds_usage_test.sh — the game may not come to call the DS more than it does.
#
# tools/ds_usage.py counts the calls into each DS layer, and mmo/DS_USAGE
# records the most each may have. The first half breaks a made-up tree in each
# way the tool has to notice, so a green second half means something. The second
# half holds the real tree to the record, and SKIPs without a decompilation.
#
# Usage: ds_usage_test.sh <mmo-root> <engine-dir>
set -eu

ROOT=${1:?usage: ds_usage_test.sh <mmo-root> <engine-dir>}
ENGINE=${2:?usage: ds_usage_test.sh <mmo-root> <engine-dir>}
TOOL="$ROOT/tools/ds_usage.py"

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM
fail=0

# want EXIT LABEL: the made-up tree's --check exits EXIT.
want() {
    rc=0
    python3 "$TOOL" --root "$tmp/mmo" --engine "$tmp/engine" --check >"$tmp/out" 2>&1 || rc=$?
    if [ "$rc" -eq "$1" ]; then
        echo "  ok   $2"
    else
        echo "  FAIL $2 (exit $rc)"
        sed 's/^/       /' "$tmp/out"
        fail=1
    fi
}

mods="$tmp/mmo/mods/platrevamp"
mkdir -p "$tmp/engine/src/deep" "$tmp/engine/own/compat" "$mods/src" "$mods/patches/src"
echo '# nothing yet' >"$tmp/engine/own/replaced.txt"
echo 'void a(void) { GX_DispOn(); OS_Halt(); }' >"$tmp/engine/src/deep/a.c"
echo 'void b(void) { Bg_New(); }' >"$mods/src/b.c"
python3 "$TOOL" --root "$tmp/mmo" --engine "$tmp/engine" --update >/dev/null

echo "a made-up tree:"
want 0 "an unchanged tree passes"
echo '/* GX_DispOff(); */ void c(void) { Bg_New(); log("GX_DispOff()"); }' >"$mods/src/c.c"
want 0 "comments, strings and the game's own functions are not DS calls"
echo 'void c(void) { GX_DispOff(); }' >"$mods/src/c.c"
want 1 "a new DS call in our own code fails"
rm "$mods/src/c.c"
printf -- '--- a/src/deep/a.c\n+++ b/src/deep/a.c\n@@ -1 +1,2 @@\n+    GX_DispOff();\n' \
    >"$mods/patches/src/a.c.patch"
want 1 "a new DS call in a patch fails"
rm "$mods/patches/src/a.c.patch"
echo 'void d(void) { NNS_SndMain(); }' >"$tmp/engine/src/d.c"
want 1 "a new DS call in the decompilation fails"
echo 'src/d.c' >>"$tmp/engine/own/replaced.txt"
want 0 "a file engine/own replaces is not counted"
echo 'void e(void) { GX_DispOn(); GX_DispOn(); GX_DispOn(); }' >"$tmp/engine/src/e.c"
want 1 "more calls to a DS name fail"
echo '#define GX_DispOn own_GX_DispOn' >"$tmp/engine/own/compat/display_calls.h"
want 0 "and not once engine/own answers that name"
rm "$tmp/engine/src/e.c"

echo "this tree:"
if python3 "$TOOL" --root "$ROOT" --engine "$ENGINE" --check >"$tmp/out"; then
    sed 's/^/  /' "$tmp/out"
else
    sed 's/^/  /' "$tmp/out"
    echo "  FAIL the game calls the DS more than mmo/DS_USAGE records"
    fail=1
fi

if [ "$fail" -eq 0 ]; then echo "ds_usage: all checks passed"; else echo "ds_usage: FAILED"; fi
exit "$fail"
