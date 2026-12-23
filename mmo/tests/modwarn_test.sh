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
# This makes the two classes errors, and errors are all it reads. Nothing here
# builds an object; each file is compiled to /dev/null with the same command
# line the fused build would have used, taken from `make -n` rather than
# reconstructed, so it cannot drift from the real one -- less its -w. The first
# draft kept -w and added the two -Werror= beside it, and gcc 13 inhibits a
# warning under -w even when the same flag promotes it to an error, so every
# file passed whatever it called: the leave a landed save takes called the
# answer printer above its definition for a day, this gate said ok, and the
# NDK refused the APK (2026-09-05). The SDK headers' own warnings now print and
# are ignored; only an `error:` line naming the file counts.
set -u

MMO_ROOT=${1:-}
if [ -z "$MMO_ROOT" ]; then
    echo "usage: modwarn_test.sh <mmo-root> [<engine>]" >&2
    exit 1
fi

# The engine the fused build compiles against. With no engine checkout there is
# no compile line to borrow, which is a tree that cannot be checked here rather
# than a broken one, so it SKIPs like every other engine-backed suite. An engine
# that IS there and still yields no compile line fails below, as it always has.
ENGINE=${2:-$(cd "$MMO_ROOT/.." && pwd)/engine}
if [ ! -d "$ENGINE/include" ]; then
    echo "modwarn: SKIP (no engine checkout at $ENGINE)"
    exit 0
fi

# The compile line comes out of `make -n fused`, and that stops short on an
# engine whose ROM has never been built: the fused link reads symbols out of it.
# An unbuilt tree, not a broken one.
if [ ! -f "$ENGINE/build/rom/trainer_ai_script.o" ]; then
    echo "modwarn: SKIP (no ROM build under $ENGINE: make -C engine BUILD=build/rom rom)"
    exit 0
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

# The compile line the fused build uses names a GENERATED include directory: the
# engine's pc/modinclude.py writes the mod-patched headers there during a fused
# build, and pc_modfs.h -- which platrevamp_billboard.c and platrevamp_follow.c read
# their row structs out of -- exists nowhere else. On a tree that has never built
# fused, the directory is absent and those two files fail on "storage size of
# 'row' isn't known", which is not an implicit declaration and names the wrong
# culprit: it reads as two broken mod sources when the tree is simply unbuilt.
# Measured 2026-08-28 from a second checkout where this gate went red for
# exactly that reason. Say so instead, in the same shape as the line above.
# The header, not the directory, and not "the directory has something in it"
# either. `make -n` recreates modinclude on its way to printing the compile line
# -- empty on one machine here, holding pc_view.h, sound_system.h and
# .staged-list on another checkout measured the same day -- and on neither does
# it write pc_modfs.h. So both weaker tests pass on a tree that has generated
# nothing that matters. Name the header the failing files actually read.
modinc=$(printf '%s\n' "$template" | tr ' ' '\n' | grep -E '^-I.*/modinclude$' | head -1)
modinc=${modinc#-I}
if [ -n "$modinc" ] && [ ! -f "$modinc/pc_modfs.h" ]; then
    echo "modwarn: SKIP (no fused build: run \`make -C $MMO_ROOT fused\`, which" \
         "writes $modinc/pc_modfs.h)"
    exit 0
fi

# The substitution below is the whole test, and it is a text substitution: gcc
# under -w reports neither class however they are promoted, so a compile line
# that stopped carrying ` -w ` -- a flag reordered, -w landing last with no
# space after it -- leaves every source compiling quietly and passing. Read it
# once here rather than discovering it as 90 clean files.
case "$template" in
*' -w '*) ;;
*)
    echo "modwarn: the fused compile line no longer carries \` -w \` to remove:" >&2
    echo "modwarn:   $template" >&2
    echo "modwarn: (the promotion below would substitute nothing and every" >&2
    echo "modwarn:  source would pass whatever it called -- nothing was checked)" >&2
    exit 1 ;;
esac

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# The compiles are independent, so they run side by side: this was the longest
# test in the suite at ~7 minutes one file at a time. Two cores stay free for
# the machine and whatever runs beside it; MODWARN_JOBS overrides. Results are
# read back in source order, so the report is the same whatever finished first.
jobs=${MODWARN_JOBS:-$(( $(nproc 2>/dev/null || echo 3) - 2 ))}
[ "$jobs" -ge 1 ] 2>/dev/null || jobs=1

compile_one() {  # <index> <source>
    local base line
    base=$(basename "$2" .c)
    line=${template//$first_base/$base}
    # -w goes, or gcc keeps quiet under it; the two classes become errors.
    line=${line// -w / -Werror=implicit-function-declaration -Werror=implicit-int }
    eval "$line -o /dev/null" > "$work/$1.log" 2>&1
    echo $? > "$work/$1.rc"
}

i=0
for src in $srcs; do
    i=$((i + 1))
    while [ "$(jobs -rp | wc -l)" -ge "$jobs" ]; do wait -n; done
    compile_one "$i" "$src" &
done
wait

echo "the mod sources declare what they call:"
i=0
for src in $srcs; do
    i=$((i + 1))
    log="$work/$i.log"
    if [ "$(cat "$work/$i.rc" 2>/dev/null)" = 0 ]; then
        ok "$(basename "$src")"
        continue
    fi
    out=$(grep -E "$(basename "$src").*error:" "$log" | head -4)
    if [ -n "$out" ]; then
        bad "$(basename "$src")"
        printf '%s\n' "$out" | sed 's/^/       /'
    else
        # A compile that failed with no error line naming this file is not a mod
        # defect and it is not a pass either: it is a header, a toolchain or a
        # generated include, and reading only the grep's output made every one
        # of those look like a clean source.
        bad "$(basename "$src") did not compile at all"
        tail -4 "$log" | sed 's/^/       /'
    fi
done

if [ "$fail" -gt 0 ]; then
    echo "modwarn: $fail file(s) FAILED"
    exit 1
fi
echo "modwarn: all checks passed ($pass file(s))"
