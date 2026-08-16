#!/bin/sh
# origin_test.sh — every region carried in from someone else's program says so
# where it lives, and the ledger and the sources agree about it.
#
# Two programs this project does not own have had code carried out of them: the
# pokeplatinum PC port and the decompiled PokeMMO 31914 client. That is allowed
# for exactly as long as the regions stay identifiable, so ORIGINS.md is the
# ledger and this is what stops it drifting: each region carries an
# `origin: <class> | <anchor>` marker, each marker has a ledger row, each row
# names an anchor that still exists, and nothing that mentions the retail client
# is left undeclared.
#
# Usage: origin_test.sh <mmo-root> [--self-test]
set -u

ROOT="${1:-$(dirname "$0")/..}"
LEDGER="$ROOT/ORIGINS.md"
fails=0

ok()   { echo "  ok   $1"; }
bad()  { echo "  FAIL $1"; fails=$((fails + 1)); }

CLASSES="retail engine"

# What names the retail client and nothing else does. Deliberately not the
# engine's path tokens: those hit thirty-eight files, four of them real.
RETAIL_TOKENS='PokeMMO\|pokemmo\|POKEMMO\|31914\|32710\|32763'

echo "carried-in regions are declared and consistent:"

[ -f "$LEDGER" ] || { bad "ORIGINS.md is missing"; echo "origin: 1 check(s) FAILED"; exit 1; }

tmp="${TMPDIR:-/tmp}/origin.$$"
rows="$tmp.rows"
marks="$tmp.marks"
prefixes="$tmp.prefixes"
trap 'rm -f "$tmp".*' EXIT INT TERM

# The ledger's region rows: | file | anchor | origin | what |, under "## The
# regions" only, so the class table above it is not mistaken for one.
awk -F'|' '
    /^## The regions/            { in_regions = 1; next }
    /^## /                       { in_regions = 0 }
    in_regions && /^\| *[A-Za-z]/ {
        gsub(/^ +| +$/, "", $2); gsub(/^ +| +$/, "", $3); gsub(/^ +| +$/, "", $4);
        if ($2 == "file") next;
        print $2 "\t" $3 "\t" $4
    }' "$LEDGER" | sort > "$rows"

# The path-prefix rows, which are declared but carry no marker.
awk -F'|' '
    /^## Declared without/       { in_pre = 1; next }
    /^## /                       { in_pre = 0 }
    in_pre && /^\| *[A-Za-z]/ {
        gsub(/^ +| +$/, "", $2); gsub(/^ +| +$/, "", $3); gsub(/^ +| +$/, "", $4);
        if ($2 == "path") next;
        print $2 "\t" $3 "\t" $4
    }' "$LEDGER" | sort > "$prefixes"

# The markers in the tree. Anchor is the first word after the class.
( cd "$ROOT" && grep -rl 'origin: ' . \
      --exclude-dir=build --exclude=ORIGINS.md --exclude=origin_test.sh 2>/dev/null ) \
  | sed 's|^\./||' | sort | while read -r f; do
    ( cd "$ROOT" && grep -h 'origin: ' "$f" ) | awk -v f="$f" '{
        i = index($0, "origin: ");
        rest = substr($0, i + 8);
        j = index(rest, "|");
        if (j == 0) { print f "\tBADMARK\tBADMARK"; next }
        cls = substr(rest, 1, j - 1);
        gsub(/^ +| +$/, "", cls);
        split(substr(rest, j + 1), a, " ");
        anchor = a[1];
        for (k = 1; k <= 2 && anchor == ""; k++) anchor = a[k + 1];
        print f "\t" anchor "\t" cls
    }'
done | sort > "$marks"

nrows=$(wc -l < "$rows")
nmarks=$(wc -l < "$marks")
[ "$nrows" -gt 0 ] && ok "the ledger lists $nrows carried region(s)" \
                   || bad "the ledger lists no regions"
[ "$nmarks" -gt 0 ] && ok "the sources carry $nmarks origin marker(s)" \
                    || bad "no origin markers found in the sources"

if diff_out=$(diff "$rows" "$marks" 2>&1); then
    ok "every marker has a ledger row and every row has a marker"
else
    bad "the ledger and the markers disagree:"
    echo "$diff_out" | sed 's/^/       /'
fi

# Each row's class must be one of the declared ones, and its anchor must still
# exist in the file somewhere other than on the marker line itself — unless the
# anchor is the file, which is how a whole page names itself.
before=$fails
while IFS="$(printf '\t')" read -r file anchor class; do
    known=0
    for c in $CLASSES; do [ "$c" = "$class" ] && known=1; done
    [ "$known" = 1 ] || bad "$file: unknown origin class '$class'"
    if [ ! -f "$ROOT/$file" ]; then
        bad "$file: listed in the ledger but missing from the tree"
        continue
    fi
    [ "$anchor" = "$(basename "$file")" ] && continue
    if grep -F "$anchor" "$ROOT/$file" | grep -vF 'origin: ' | grep -qF "$anchor"; then
        :
    else
        bad "$file: anchor '$anchor' appears only in its own marker"
    fi
done < "$rows"
[ "$fails" = "$before" ] && ok "every ledger row names a known class and a live anchor"

# A prefix row has to name something that is still there, with a reason.
before=$fails
while IFS="$(printf '\t')" read -r path class why; do
    known=0
    for c in $CLASSES; do [ "$c" = "$class" ] && known=1; done
    [ "$known" = 1 ] || bad "$path: unknown origin class '$class'"
    [ -n "$why" ] || bad "$path: declared without a marker and without a reason"
    [ -e "$ROOT/$path" ] || bad "$path: declared as a carried tree but no longer exists"
done < "$prefixes"
nprefix=$(wc -l < "$prefixes")
[ "$fails" = "$before" ] && ok "every path-prefix row names a live tree and says why"

# The sweep: anything naming the retail client is declared, covered by a prefix,
# or exempt. This is a floor and not a ceiling — src/game.c is a carried region
# that names no version string — but it is what catches a port landing untagged.
missing=""
for f in $(cd "$ROOT" && grep -rlI "$RETAIL_TOKENS" . \
             --exclude-dir=build 2>/dev/null | sed 's|^\./||' | sort); do
    cut -f1 "$rows" | grep -qxF "$f" && continue
    grep -qF "exempt: $f " "$LEDGER" && continue
    covered=0
    while IFS="$(printf '\t')" read -r path _ _; do
        case "$f" in "$path"*) covered=1 ;; esac
    done < "$prefixes"
    [ "$covered" = 1 ] && continue
    missing="$missing $f"
done
if [ -z "$missing" ]; then
    ok "every file naming the retail client is declared, covered or exempt"
else
    bad "undeclared file(s) naming the retail client:$missing"
fi

if [ "$fails" -gt 0 ]; then
    echo "origin: $fails check(s) FAILED"
    exit 1
fi
echo "origin: all checks passed ($nrows region(s), $nprefix tree(s))"

# ---------------------------------------------------------------------------
# The checker checked. A ledger that only ever passes is a ledger nobody has
# watched fail, so break a copy of the tree seven ways and require each one.
[ "${2:-}" = "--self-test" ] || exit 0

echo "and the check itself fails when the ledger stops being true:"
self="${TMPDIR:-/tmp}/origin-self.$$"
rm -rf "$self"; mkdir -p "$self"
trap 'rm -f "$tmp".*; rm -rf "$self"' EXIT INT TERM
( cd "$ROOT" && tar -cf - --exclude=./build . ) | ( cd "$self" && tar -xf - ) || {
    echo "  FAIL could not copy the tree to break it"; exit 1; }

sfails=0
expect() { # expect <what> <pass|fail>
    if "$0" "$self" >/dev/null 2>&1; then got=pass; else got=fail; fi
    if [ "$got" = "$2" ]; then ok "$1"
    else echo "  FAIL $1 (checker said $got)"; sfails=$((sfails + 1)); fi
}
restore() { rm -rf "$self"; mkdir -p "$self"
            ( cd "$ROOT" && tar -cf - --exclude=./build . ) | ( cd "$self" && tar -xf - ); }

expect "an untouched copy still passes" pass

sed -i 's/| retail | the whole page/| retail-ish | the whole page/' "$self/ORIGINS.md"
expect "a row naming a class that does not exist is refused" fail
restore

sed -i '/| src\/game.c | read_monster |/d' "$self/ORIGINS.md"
expect "a marker with no ledger row is named" fail
restore

awk '!(/origin: / && /read_monster/)' "$self/src/game.c" > "$self/game.c.new" \
    && mv "$self/game.c.new" "$self/src/game.c"
expect "a ledger row whose marker was deleted is named" fail
restore

sed -i 's/| read_monster | retail |/| read_monsters | retail |/' "$self/ORIGINS.md"
expect "a row whose anchor no longer exists is named" fail
restore

rm -f "$self/tests/retail_test.c"
expect "a declared region that left the tree is named" fail
restore

printf '/* a note about the 31914 client */\n' > "$self/src/undeclared_port.c"
expect "a new file naming the retail client and nothing else is named" fail
restore

awk '/^\| mods\/platrevamp\/patches\//{print "| mods/platrevamp/patches/ | engine |  |"; next} {print}' \
    "$self/ORIGINS.md" > "$self/ORIGINS.md.new" && mv "$self/ORIGINS.md.new" "$self/ORIGINS.md"
expect "a tree declared without a marker and without a reason is refused" fail
restore

if [ "$sfails" -gt 0 ]; then
    echo "origin self-test: $sfails check(s) FAILED"
    exit 1
fi
echo "origin self-test: all checks passed"
