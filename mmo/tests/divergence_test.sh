#!/bin/sh
# divergence_test.sh — DIVERGENCE.md's anchors against the tree it can reach.
#
# origin: retail | divergence_test.sh — the anchor block it re-reads names the
# 31914 client's own classes in its retail column; see ORIGINS.md
#
# DIVERGENCE.md says where the retail client's answer follows from a decision
# this project did not make, and every row rests on a literal somebody read out
# of one of two trees: a symbol in this repository, or a string in a class of the
# decompiled 31914 client. The first kind rots silently — a symbol renamed here
# leaves a measured claim reading exactly as convincing over code that is gone.
#
# So this re-reads the `ours` half of that page's anchor block. It never SKIPs.
#
# It deliberately does not read the retail half. That tree is not part of this
# repository and nothing in the build may read from it, so a check over it would
# gate nothing on a clean checkout — the same call surfaces_test.sh made. What is
# checked instead is that both columns still parse and are still there, so the
# evidence cannot quietly go missing from the page.
#
# Usage: divergence_test.sh <mmo-root> [--self-test]
set -eu

ROOT=${1:?usage: divergence_test.sh <mmo-root> [--self-test]}
SELFTEST=${2:-}

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# check <doc> — every `ours` anchor on the page still exists, and the page still
# carries both columns.
check() {
    doc=$1
    fail=0

    if [ ! -f "$doc" ]; then
        echo "  FAIL no $doc"
        return 1
    fi

    # `ours <path> <literal>` and `retail <path> <literal>`, indented, at the end
    # of the page. Anything else on the line is not an anchor.
    anchors=$(sed -n 's/^    \(ours\|retail\)  *\([^ ][^ ]*\)  *\([^ ].*\)$/\1 \2 \3/p' "$doc")

    nours=$(printf '%s\n' "$anchors" | grep -c '^ours ' || true)
    nretail=$(printf '%s\n' "$anchors" | grep -c '^retail ' || true)

    # A page whose anchor block stopped parsing passes the loop below without
    # checking anything, so require it to have found roughly what it should.
    if [ "$nours" -lt 5 ] || [ "$nretail" -lt 5 ]; then
        echo "  FAIL the anchor block parsed as $nours ours / $nretail retail"
        echo "       that is too few; the block or the reader above is broken"
        return 1
    fi

    printf '%s\n' "$anchors" | grep '^ours ' | while read -r side path lit; do
        [ "$side" = ours ] || continue
        if [ ! -f "$ROOT/$path" ]; then
            echo "  FAIL $path is gone — DIVERGENCE.md still cites it"
        elif ! grep -Fq "$lit" "$ROOT/$path"; then
            echo "  FAIL $path no longer holds \`$lit\` — DIVERGENCE.md cites it"
        fi
    done > "$tmp/ours.out"

    if [ -s "$tmp/ours.out" ]; then
        cat "$tmp/ours.out"
        fail=1
    else
        echo "  ok   all $nours anchor(s) in this repository still exist"
        echo "  ok   the page still carries its $nretail citation(s) of the 31914 client"
    fi

    [ "$fail" -eq 0 ] || return 1
    return 0
}

echo "the divergence page still cites code that exists:"
check "$ROOT/DIVERGENCE.md" || { echo "divergence: FAILED"; exit 1; }

if [ "$SELFTEST" != "--self-test" ]; then
    echo "divergence: all checks passed"
    exit 0
fi

# The self-test: three ways of making the page untrue, each of which has to fail.
# It runs the same check over a copy, so what this catches is a checker that
# stopped checking rather than a page that is fine.
echo "and the check itself fails when the page stops being true:"
self=0
copy=$tmp/DIVERGENCE.md

# broken <label> <sed script> — the mutated page must not pass.
broken() {
    label=$1; script=$2
    sed "$script" "$ROOT/DIVERGENCE.md" > "$copy"
    if check "$copy" > "$tmp/log" 2>&1; then
        echo "  FAIL $label"
        echo "       the mutated page passed; the check is not checking"
        self=1
    else
        echo "  ok   $label"
    fi
}

broken "a row citing a file that does not exist is refused" \
    's|^    ours   src/sprite.c |    ours   src/no_such_file.c |'
broken "a row citing a symbol that is gone is refused" \
    's|mmo_sprite_locate|mmo_sprite_locate_renamed_away|'
broken "an anchor block that stopped parsing is refused" \
    's|^    ours   |    ours\t|'

[ "$self" -eq 0 ] || { echo "divergence self-test: FAILED"; exit 1; }
echo "divergence: all checks passed"
