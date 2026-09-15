#!/bin/sh
# charmap_test.sh — the generated charcode table against the engine's own
# character map.
#
# src/charcode_glyphs.gen.h is every half-width character the ROM font can draw,
# generated from the engine's tools/msgenc/charmap.txt — the same file the
# game's text is encoded with. It is committed rather than generated at build
# time because libplatrevamp.a builds and is tested with no engine checkout at all,
# and a committed generated file is only trustworthy if something re-derives it.
#
# This is that something. It exists because the hand-written version of this
# table reached 31 of the 166 rows and nothing noticed: every character it
# missed converted to a visible '?', which is exactly what a name legitimately
# full of punctuation looks like. The whole accented Latin set was in the miss.
#
# SKIPs when there is no engine checkout, like abicheck.
#
# Usage: charmap_test.sh <mmo-root> <engine-dir>
set -eu

ROOT=${1:?usage: charmap_test.sh <mmo-root> <engine-dir>}
ENGINE=${2:?usage: charmap_test.sh <mmo-root> <engine-dir>}

CHARMAP="$ENGINE/tools/msgenc/charmap.txt"
TABLE="$ROOT/src/charcode_glyphs.gen.h"
FONT="$ENGINE/res/fonts/font_system.json"
WIDTHS="$ROOT/src/dexfont.gen.h"

if [ ! -f "$CHARMAP" ]; then
    echo "charmap: SKIP (no character map at $CHARMAP)"
    exit 0
fi

fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

echo "the charcode table is the engine's character map:"

python3 "$ROOT/tools/gen_charmap.py" --engine "$ENGINE" --out "$tmp/regen.h"

if diff -u "$TABLE" "$tmp/regen.h" > "$tmp/diff.txt" 2>&1; then
    rows=$(grep -c '^    {' "$TABLE")
    echo "  ok   all $rows rows re-derive from tools/msgenc/charmap.txt"
else
    echo "  FAIL the table and the character map have drifted apart"
    head -30 "$tmp/diff.txt"
    echo "       regenerate: python3 mmo/tools/gen_charmap.py --engine \$ENGINE_DIR \\"
    echo "                       --out mmo/src/charcode_glyphs.gen.h"
    fail=1
fi

# The accented Latin set is the reason this table exists: a European username is
# the first thing a server sends that the old table could not spell. Naming the
# range here means a regeneration that quietly loses it fails rather than passes
# with fewer rows.
missing=
for cp in 00C0 00C9 00D1 00DF 00E9 00F1 00FC 00FF 0152 0153 015E 015F; do
    grep -q "{ 0x$cp," "$TABLE" || missing="$missing U+$cp"
done
if [ -z "$missing" ]; then
    echo "  ok   the accented Latin set a European name needs is all present"
else
    echo "  FAIL the accented Latin set a European name needs is all present ($missing)"
    fail=1
fi

# And the glyph WIDTHS beside it, committed for the same reason and re-derived
# here for the same reason. A Pokedex entry is wrapped to a pixel width rather
# than a character count, the launcher composes that fill on a machine with no
# checkout, and tools/portdex.py measures the same text out of the checkout: the
# two agree only while this header and that font file do.
if [ ! -f "$FONT" ]; then
    echo "  SKIP the system font's glyph widths (no font at $FONT)"
elif [ ! -f "$WIDTHS" ]; then
    echo "  FAIL mmo/src/dexfont.gen.h is committed beside the tool that writes it"
    fail=1
else
    python3 "$ROOT/tools/gen_dexfont.py" "$ENGINE" "$tmp/dexfont.h" 2>/dev/null
    if diff -u "$WIDTHS" "$tmp/dexfont.h" > "$tmp/fontdiff.txt" 2>&1; then
        echo "  ok   the system font's glyph widths re-derive from res/fonts"
    else
        echo "  FAIL the glyph widths and the engine's font have drifted apart"
        head -12 "$tmp/fontdiff.txt"
        echo "       regenerate: python3 mmo/tools/gen_dexfont.py \$ENGINE_DIR \\"
        echo "                       mmo/src/dexfont.gen.h"
        fail=1
    fi
fi

if [ "$fail" -eq 0 ]; then
    echo "charmap: all checks passed"
else
    echo "charmap: FAILED"
fi
exit "$fail"
