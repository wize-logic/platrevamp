#!/usr/bin/env python3
"""ds_usage.py -- how much of the DS the game still calls, layer by layer.

    ds_usage.py [--root MMO] [--engine ENGINE]            print the table
    ds_usage.py ... --check     exit 1 if any DS count is above mmo/DS_USAGE
    ds_usage.py ... --update    record today's counts in mmo/DS_USAGE

Counts calls by function-name prefix in the C the game is built from:

    game  the decompilation's src/, less the files engine/own/replaced.txt lists
    ours  mods/platrevamp/src, engine/own/compat, and what our patches on src/
          add, less what they take away

A name engine/own/compat/display_calls.h answers reaches the DS from one place,
display.c, however many files call it: it counts once.

Comments and strings are skipped. A definition counts like a call, so read the
numbers as sizes. The rows marked "own" are the game's own functions: replacing
them is how the DS underneath goes (docs/OWN_ENGINE.md), but calling one more of
them is no new use of the DS, so --check leaves them alone.
"""
import argparse
import re
import sys
from pathlib import Path

DS, OWN = "DS", "own"
LAYERS = [
    (DS, "2D hardware", "GX_ GXS_ G2_ G2S_"),
    (DS, "2D library", "NNS_G2d"),
    (DS, "3D commands", "G3_ G3X_ G3B_ G3C_ G3S_"),
    (DS, "3D library", "NNS_G3d NNS_Gfd"),
    (DS, "Hardware registers", "reg_"),
    (DS, "Files", "FS_"),
    (DS, "Save chip", "CARD_"),
    (DS, "Memory copy and fill", "MI_ MIi_"),
    (DS, "System calls", "OS_ DC_ IC_ PXI_ SVC_ PM_ CTRDG"),
    (DS, "Input and clock", "PAD_ TP_ RTC_"),
    (DS, "Sound library", "NNS_Snd SND_ MIC_"),
    (DS, "Wireless and Wi-Fi", "WM_ WH_ DWC_ MB_ SOC_ NHTTP"),
    (DS, "Fixed-point maths", "FX_ MTX_ VEC_ CP_"),
    (OWN, "Windows and backgrounds", "Bg_ Window_"),
    (OWN, "Archives and graphics", "NARC_ Graphics_"),
    (OWN, "Heaps", "Heap_"),
    (OWN, "Sound", "Sound_"),
]
CODE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)


def pattern(prefixes):
    if prefixes == "reg_":
        return re.compile(r"\breg_[A-Z0-9]+_\w+")
    return re.compile(r"\b(?:%s)\w*\(" % "|".join(prefixes.split()))


PATTERNS = [pattern(p) for _, _, p in LAYERS]


ANSWERED = re.compile(r"^#define (\w+) own_\w+$", re.M)


def calls(text, answered=frozenset()):
    text = CODE.sub(" ", text)
    return [sum(m.rstrip("(") not in answered for m in p.findall(text)) for p in PATTERNS]


def patch_calls(text, answered):
    """A diff's calls: those on its added lines less those on its removed ones."""
    side = {"+": [], "-": []}
    for line in text.splitlines():
        if line[:1] in side and line[:3] not in ("+++", "---"):
            side[line[0]].append(line[1:])
    return [a - b for a, b in zip(calls("\n".join(side["+"]), answered), calls("\n".join(side["-"]), answered))]


def count(root, engine):
    """One (files, game calls, our calls) a layer, then the files calling any DS layer."""
    src = engine / "src"
    listed = (engine / "own/replaced.txt").read_text().splitlines()
    replaced = {engine / f for f in (line.split("#")[0].strip() for line in listed) if f}
    mods = root / "mods/platrevamp"
    game = [p for p in src.rglob("*.c") if p not in replaced]
    ours = [*(mods / "src").glob("*.c"), *(engine / "own/compat").rglob("*.c")]

    header = engine / "own/compat/display_calls.h"
    answered = set(ANSWERED.findall(header.read_text())) if header.exists() else set()

    files = [0] * len(LAYERS)
    totals = {"game": [0] * len(LAYERS), "ours": [0] * len(LAYERS)}
    touching = 0
    for side, paths in (("game", game), ("ours", ours)):
        for path in paths:
            row = calls(path.read_text(errors="replace"), answered)
            if path.name == "display.c" and path.parent == header.parent:
                row = [a + b for a, b in zip(row, calls(" ".join(n + "(" for n in sorted(answered))))]
            touching += any(n for n, (kind, _, _) in zip(row, LAYERS) if kind == DS)
            for i, n in enumerate(row):
                files[i] += n > 0
                totals[side][i] += n
    for path in (mods / "patches/src").rglob("*.patch"):
        for i, n in enumerate(patch_calls(path.read_text(errors="replace"), answered)):
            totals["ours"][i] += n
    return list(zip(files, totals["game"], totals["ours"])), touching


def recorded(path):
    rows = (line.rsplit(None, 1) for line in path.read_text().splitlines()
            if line and not line.startswith("#"))
    return {name.strip(): int(n) for name, n in rows}


def main():
    here = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--root", type=Path, default=here)
    ap.add_argument("--engine", type=Path, default=here.parent / "engine")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--update", action="store_true")
    args = ap.parse_args()
    ledger = args.root / "DS_USAGE"

    if not (args.engine / "src").is_dir():
        print("ds_usage: SKIP (no decompilation at %s/src)" % args.engine)
        return 0
    rows, touching = count(args.root, args.engine)
    now = {name: game + ours for (kind, name, _), (_, game, ours) in zip(LAYERS, rows) if kind == DS}

    if args.update:
        ledger.write_text(
            "# The most the game may call each DS layer, written by\n"
            "# `tools/ds_usage.py --update`. tests/ds_usage_test.sh fails above these.\n"
            + "".join("%-24s%d\n" % row for row in now.items()))
        print("ds_usage: wrote %s" % ledger)
        return 0

    if args.check:
        limit = recorded(ledger)
        up = [(k, limit.get(k, 0), n) for k, n in now.items() if n > limit.get(k, 0)]
        down = [(k, limit[k], n) for k, n in now.items() if n < limit.get(k, 0)]
        for name, was, n in up:
            print("  UP    %-24s%d -> %d" % (name, was, n))
        for name, was, n in down:
            print("  down  %-24s%d -> %d" % (name, was, n))
        if up:
            print("ds_usage: FAILED -- new code should call engine/own. If a newer decompilation\n"
                  "  brought these in, record them with tools/ds_usage.py --update.")
            return 1
        print("ds_usage: ok" + (" -- lower than recorded; keep it with --update" if down else ""))
        return 0

    print("%-26s%7s%8s%8s%8s" % ("", "files", "game", "ours", "total"))
    for (kind, name, _), (files, game, ours) in zip(LAYERS, rows):
        print("%-26s%7d%8d%8d%8d%s" % (name, files, game, ours, game + ours,
                                       "  own" if kind == OWN else ""))
    print("\n%d files call the DS directly; %d calls in all." % (touching, sum(now.values())))
    return 0


if __name__ == "__main__":
    sys.exit(main())
