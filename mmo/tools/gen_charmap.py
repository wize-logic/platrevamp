#!/usr/bin/env python3
"""Regenerate src/charcode_glyphs.gen.h from the engine's own character map.

The engine's charcode is not Unicode: it is an index into the font NARC, and the
authority on which index means which character is tools/msgenc/charmap.txt in
the engine tree -- the same file the game's own text is encoded with. Hand-copying
rows out of it is how a bridge ends up mapping 94 of the 229 characters the ROM
font can actually draw, which is what it was doing before this script existed.

So the table is generated and committed, and tests/charmap_test.sh re-derives it
to catch either side drifting. It is committed rather than generated at build
time because libplatrevamp.a builds and tests with no engine checkout at all.

Only the half-width band 0x0100..0x0208 is emitted. Below it are 255 full-width
Japanese kana and above it 2396 hangul and kanji: the font has glyphs for the
kana (numGlyphs is 509, measured), but they are full-width in a UI laid out in
half-width cells, and nothing this client sends or receives is in those scripts.
Rows that the contiguous ranges in charcode.c already cover -- the digits, the
two alphabets and the space -- are skipped, as are the {COMMAND} rows, which are
text-engine control codes and not characters at all.

    gen_charmap.py --engine <engine-dir> [--out <path>]

With no --out the header goes to stdout, which is what the check diffs.
"""

import argparse
import os
import re
import sys

BAND_LO = 0x0100
BAND_HI = 0x0208

# Covered by the contiguous ranges in charcode.c: '0'-'9', 'A'-'Z', 'a'-'z' at
# 0x0121, 0x012B and 0x0145, and the half-width space.
COVERED = set(range(0x0121, 0x015F)) | {0x01DE}

HEADER = """\
/* charcode_glyphs.gen.h -- generated; do not edit.
 *
 * Every half-width character the ROM font can draw that is not a digit, a
 * letter or the space, as a Unicode code point and the engine charcode that
 * draws it. Generated from the engine's tools/msgenc/charmap.txt by
 * mmo/tools/gen_charmap.py; mmo/tests/charmap_test.sh re-derives it and fails
 * if this file and that one have drifted apart.
 */
"""


def read_charmap(path):
    rows = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.split("//", 1)[0].rstrip("\n")
            if "=" not in line:
                continue
            key, value = line.split("=", 1)
            key = key.strip()
            if not re.fullmatch(r"[0-9A-Fa-f]{4}", key):
                continue
            rows[int(key, 16)] = value
    return rows


def emit(rows):
    out = [HEADER]
    for code in sorted(rows):
        if not (BAND_LO <= code <= BAND_HI) or code in COVERED:
            continue
        value = rows[code]
        # {COMMAND} rows are control codes; escape rows are more than one
        # character. Neither is a glyph a name can carry.
        if len(value) != 1:
            continue
        cp = ord(value)
        out.append("    { 0x%04X, 0x%04X }, /* %s */\n" % (cp, code, value))
    return "".join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--out")
    args = ap.parse_args()

    path = os.path.join(args.engine, "tools", "msgenc", "charmap.txt")
    if not os.path.isfile(path):
        sys.exit("gen_charmap.py: no character map at %s" % path)

    text = emit(read_charmap(path))
    if args.out:
        with open(args.out, "w", encoding="utf-8") as f:
            f.write(text)
    else:
        sys.stdout.write(text)


if __name__ == "__main__":
    main()
