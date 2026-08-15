#!/bin/sh
# provenance_test.sh — every fixture in the suite declares where its bytes came
# from, and the ledger and the sources agree about it.
#
# A test that passes says nothing about whether the bytes it pins are the
# protocol's or merely our server's. FIXTURES.md is where that is written down,
# and this checker is what stops it drifting: each fixture carries a
# `provenance: <class> | <anchor>` tag, each tag has a ledger row, each row
# names an anchor that still exists, and no source file carrying fixtures is
# left unclassified.
#
# Usage: provenance_test.sh <mmo-root>
set -u

ROOT="${1:-$(dirname "$0")/..}"
LEDGER="$ROOT/FIXTURES.md"
fails=0

ok()   { echo "  ok   $1"; }
bad()  { echo "  FAIL $1"; fails=$((fails + 1)); }

echo "fixture provenance is declared and consistent:"

[ -f "$LEDGER" ] || { bad "FIXTURES.md is missing"; echo "provenance: 1 check(s) FAILED"; exit 1; }

CLASSES="retail spec transport standard provisional"

tmp="${TMPDIR:-/tmp}/provenance.$$"
rows="$tmp.rows"
tags="$tmp.tags"
trap 'rm -f "$tmp".*' EXIT INT TERM

# The ledger's fixture rows: | file | anchor | class | evidence |
awk -F'|' '/^\| *(tests|traces|src)\// {
             gsub(/^ +| +$/, "", $2); gsub(/^ +| +$/, "", $3); gsub(/^ +| +$/, "", $4);
             print $2 "\t" $3 "\t" $4
           }' "$LEDGER" | sort > "$rows"

# The tags in the sources. Anchor is the first word after the class.
( cd "$ROOT" && grep -l 'provenance: ' tests/*.c traces/* 2>/dev/null ) | while read -r f; do
    ( cd "$ROOT" && grep -h 'provenance: ' "$f" ) | awk -v f="$f" '{
        i = index($0, "provenance: ");
        rest = substr($0, i + 12);
        j = index(rest, "|");
        if (j == 0) { print f "\tBADTAG\tBADTAG"; next }
        cls = substr(rest, 1, j - 1);
        gsub(/^ +| +$/, "", cls);
        split(substr(rest, j + 1), a, " ");
        anchor = a[1];
        for (k = 1; k <= 2 && anchor == ""; k++) anchor = a[k + 1];
        print f "\t" anchor "\t" cls
    }'
done | sort > "$tags"

nrows=$(wc -l < "$rows")
ntags=$(wc -l < "$tags")
[ "$nrows" -gt 0 ] && ok "the ledger lists $nrows fixture(s)" || bad "the ledger lists no fixtures"
[ "$ntags" -gt 0 ] && ok "the sources carry $ntags provenance tag(s)" || bad "no provenance tags found in the sources"

if diff_out=$(diff "$rows" "$tags" 2>&1); then
    ok "every tag has a ledger row and every row has a tag"
else
    bad "the ledger and the tags disagree:"
    echo "$diff_out" | sed 's/^/       /'
fi

# Each row's class must be one of the four, and its anchor must still exist in
# the file somewhere other than on the tag line itself — unless the anchor is
# the file itself, which is how a committed data asset names its own bytes.
before=$fails
while IFS="$(printf '\t')" read -r file anchor class; do
    known=0
    for c in $CLASSES; do [ "$c" = "$class" ] && known=1; done
    [ "$known" = 1 ] || bad "$file: unknown class '$class'"
    if [ ! -f "$ROOT/$file" ]; then
        bad "$file: listed in the ledger but missing from the tree"
        continue
    fi
    [ "$anchor" = "$(basename "$file")" ] && continue
    if grep -F "$anchor" "$ROOT/$file" | grep -vF 'provenance: ' | grep -qF "$anchor"; then
        :
    else
        bad "$file: anchor '$anchor' appears only in its own tag"
    fi
done < "$rows"
[ "$fails" = "$before" ] && ok "every ledger row names a known class and a live anchor"

# Nothing that could carry a fixture is left unclassified: a file is either in
# the table or explicitly exempt.
missing=""
for f in $(cd "$ROOT" && ls tests/*.c tests/*.sh traces/* src/*.gen.h 2>/dev/null); do
    if cut -f1 "$rows" | grep -qxF "$f"; then continue; fi
    if grep -qF "exempt: $f " "$LEDGER"; then continue; fi
    missing="$missing $f"
done
if [ -z "$missing" ]; then
    ok "every source file is either classified or listed as carrying no fixtures"
else
    bad "unclassified file(s):$missing"
fi

if [ "$fails" -gt 0 ]; then
    echo "provenance: $fails check(s) FAILED"
    exit 1
fi
echo "provenance: all checks passed"
