#!/bin/sh
# limits_test.sh — ENGINE_LIMITS.md against the code it describes.
#
# ENGINE_LIMITS.md is what this project publishes about the engine's walls: which
# ones stand, which ones this build moved, and to what. Every other check in the
# suite watches the code; nothing watched the page, and it drifted — it published
# 154 stubbed symbols where the list holds 144 entries, named one of the two
# MapObjectMan_New sites, and pointed at a line number the engine had moved.
# None of that breaks a build, which is exactly why it survived.
#
# So this reads the numbers back out of the mod sources and requires the page to
# say them. It deliberately touches nothing outside this repository: the engine
# numbers the page quotes are context inside our patches (make patchcheck fails
# if one moves) or live in paths ENGINE_SURFACE hashes (make pincheck says so),
# and duplicating that here would turn a stranger's engine commit into a red
# `make test`.
#
# Usage: limits_test.sh <mmo-root>
set -eu

ROOT=${1:?usage: limits_test.sh <mmo-root>}

DOC="$ROOT/ENGINE_LIMITS.md"
CROWD="$ROOT/mods/platrevamp/src/platrevamp_crowd.c"
HEAP="$ROOT/mods/platrevamp/src/platrevamp_heap.c"
BOOT="$ROOT/mods/platrevamp/src/platrevamp_boot.c"
GLYPHS="$ROOT/src/charcode_glyphs.gen.h"

for f in "$DOC" "$CROWD" "$HEAP" "$BOOT" "$GLYPHS"; do
    if [ ! -f "$f" ]; then
        echo "limits: SKIP (no $f)"
        exit 0
    fi
done

fail=0
echo "the limits page and the code it describes agree:"

# The page is prose and wraps where it likes, so match against it as one line
# with runs of whitespace squeezed: a sentence that reflows is not a drift.
flat=$(tr '\n' ' ' < "$DOC" | tr -s ' ')

# The value of a #define, by name, from one of the mod sources.
defined() {
    sed -n "s/^#define $2[[:space:]]\{1,\}\(-\{0,1\}[0-9A-Fa-fx]\{1,\}\).*/\1/p" "$1" | head -1
}

# The page must contain this exact text, which was built from the code.
says() {
    if printf '%s\n' "$flat" | grep -Fq "$2"; then
        echo "  ok   $1"
    else
        echo "  FAIL $1"
        echo "       ENGINE_LIMITS.md does not say: $2"
        fail=1
    fi
}

objs=$(defined "$CROWD" PLATREVAMP_MAP_OBJECTS_DEFAULT)
texs=$(defined "$CROWD" PLATREVAMP_TEXTURE_SLOTS_DEFAULT)
anims=$(defined "$CROWD" PLATREVAMP_OVERWORLD_ANIMS_DEFAULT)
says "the three pool capacities are the ones platrevamp_crowd.c compiles" \
     "object table $objs, animation managers $anims, texture pool $texs"

# Printed the way a reader of the source would write them: the page quotes these
# as deltas, so a raise that is silently spent stays visible as a raise.
f1=$(printf '+0x%X' "$(defined "$HEAP" PLATREVAMP_HEAP_FIELD1_EXTRA_DEFAULT)")
f2=$(printf '+0x%X' "$(defined "$HEAP" PLATREVAMP_HEAP_FIELD2_EXTRA_DEFAULT)")
app=$(printf '+0x%X' "$(defined "$HEAP" PLATREVAMP_HEAP_APPLICATION_EXTRA_DEFAULT)")
says "the field-heap raises are the ones platrevamp_heap.c compiles" \
     "FIELD1 **$f1** and FIELD2 **$f2**"
says "the raises still come out of APPLICATION's own raise" \
     "**$app APPLICATION**"

reserve=$(defined "$BOOT" PLATREVAMP_MAP_OBJECT_RESERVE)
says "the cull refuses a spawn at the reserve platrevamp_boot.c compiles" \
     "has **$reserve** free slots or fewer"

rows=$(grep -c '^    {' "$GLYPHS")
says "the charcode table is the size the page publishes" "$rows rows"

if [ "$fail" -eq 0 ]; then
    echo "limits: all checks passed"
else
    echo "limits: FAILED"
fi
exit "$fail"
