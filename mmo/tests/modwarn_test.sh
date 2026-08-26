#!/usr/bin/env bash
# modwarn_test.sh — the mod sources compile with no implicit declaration.
#
# The port compiles everything under mmo/mods/ with -w, which is right for the
# engine sources it is really aimed at and wrong for ours: it hides the one C99
# mistake that is fatal downstream. A call to a mod-local function written above
# its definition, with no prototype in scope, is an implicit int() here and a
# hard error on the NDK's clang -- so the fused build, the whole suite and a live
# headless drive can all be green and the Android build still refuses it. That
# happened on 2026-08-26 (1d53f32, fixed in 1709a03) and cost a release build.
#
# This puts the two warning classes back, and only those two, so the SDK headers
# the port also compiles under -w stay quiet. Nothing here builds an object; each
# file is compiled to /dev/null with the same command line the fused build would
# have used, taken from `make -n` rather than reconstructed, so it cannot drift
# from the real one.
set -u

MMO_ROOT=${1:-}
if [ -z "$MMO_ROOT" ]; then
    echo "usage: modwarn_test.sh <mmo-root>" >&2
    exit 1
fi

pass=0
fail=0
ok()   { echo "  ok   $1"; pass=$((pass + 1)); }
bad()  { echo "  FAIL $1"; fail=$((fail + 1)); }

srcs=$(find "$MMO_ROOT/mods" -name '*.c' | sort)
if [ -z "$srcs" ]; then
    echo "modwarn: no mod sources found under $MMO_ROOT/mods" >&2
    exit 1
fi

# One real compile line, for whichever mod source the build names first. Every
# mod object is compiled by the same rule, so substituting the path is exact.
first=$(printf '%s\n' "$srcs" | head -1)
first_base=$(basename "$first" .c)
template=$(make -C "$MMO_ROOT" -n fused 2>/dev/null |
    grep -oE "[^&|;]*${first_base}\.c" | grep -E '(^| )(ccache )?[a-z-]*gcc ' | head -1)

if [ -z "$template" ]; then
    echo "modwarn: could not read a compile line for $first_base.c out of \`make -n fused\`" >&2
    echo "modwarn: (an engine or ENGINE_DIR problem, not a mod one -- nothing was checked)" >&2
    exit 1
fi

echo "the mod sources declare what they call:"
for src in $srcs; do
    base=$(basename "$src" .c)
    line=${template//$first_base/$base}
    # Keep -w, then re-arm exactly the two classes that are fatal downstream.
    line=${line// -w / -w -Werror=implicit-function-declaration -Werror=implicit-int }
    out=$(eval "$line -o /dev/null" 2>&1 | grep -E "$(basename "$src")" | head -4)
    if [ -z "$out" ]; then
        ok "$(basename "$src")"
    else
        bad "$(basename "$src")"
        printf '%s\n' "$out" | sed 's/^/       /'
    fi
done

if [ "$fail" -gt 0 ]; then
    echo "modwarn: $fail file(s) FAILED"
    exit 1
fi
echo "modwarn: all checks passed ($pass file(s))"
