#!/usr/bin/env python3
"""Generate mmo/TRAINER_CLASS: a HeartGold trainer class -> this game's.

A trainer's class is a byte in their `trdata` record and this game indexes
three 105-entry tables with it -- the gender the party generator uses, the
prize multiplier, and the class name a battle announces. HeartGold's classes
run to 124 and are its own list, so a carried class byte reads past the end of
all three. Something has to say which class is which.

TWO ORACLES, and a pair is written down only when both agree:

    the constant     `TRAINERCLASS_` in HeartGold's own
                     include/constants/trainer_class.h, `TRAINER_CLASS_` in
                     this game's generated/trainer_classes.h. Compared after
                     the spelling each tree happens to use is normalised --
                     `_M`/`_F` to `_MALE`/`_FEMALE`, a `PKMN_` prefix dropped,
                     and the `_GS` that marks a Gold/Silver drawing of a class
                     the game already has.
    the shipped text the name the game prints. HeartGold's is msg_0730, index
                     by class; this game's is res/text/trainer_class_names.json,
                     the source of bank 619. Neither is derived from the other
                     and neither is derived from the constants.

The constants alone would pair HeartGold's RIVAL with this game's, whose text
reads "Pokemon Trainer" against Johto's "Rival"; the text alone cannot tell
eleven classes apart, because eleven of this game's print the same generic
line. Together they leave 72 pairs and refuse the rest, which is the answer
either one alone gets wrong.

WHAT A REFUSED CLASS BECOMES. Sixteen of Johto's classes are Johto's -- Sage,
Firebreather, Team Rocket, Boarder -- and this game has no drawing of any of
them. Their trainers still have to fight, so the row is written down as a
FALLBACK rather than left out: this game's DP_PLAYER_MALE_2 or _FEMALE_2 by the
HeartGold class's own gender, the two classes no trainer of this game's uses,
whose picture is a plain trainer and whose printed name is the generic one. It
is tagged `fallback` and never `paired`, because a person chose it and no
oracle confirmed it. What it costs is in mmo/MAPFORMATS.md.

Run from the repo root and commit the emitted table; a fill reads the committed
copy and never needs a decompilation.

    python3 mmo/tools/gen_trainer_class.py [out]
"""

from __future__ import annotations

import json
import re
import subprocess
import sys
from pathlib import Path

MMO = Path(__file__).resolve().parent.parent

HG_CONSTANTS = "include/constants/trainer_class.h"
HG_NAMES = "files/msgdata/msg/msg_0730.gmm"
HG_GENDERS = "src/trainer_data.c"

PL_CONSTANTS = ("build/rom/generated/trainer_classes.h",
                "build/pc/geninclude/generated/trainer_classes.h",
                "generated/trainer_classes.h")
PL_NAMES = "res/text/trainer_class_names.json"

# The two classes of this game's that no trainer of this game's uses. Measured
# 2026-08-30 over all 928 trdata members: 1, 103 and 104 are unused, and 1 is
# the female player. Both print the generic "Pokemon Trainer".
FALLBACK = {"MALE": 103, "FEMALE": 104}


def die(msg: str) -> None:
    print("gen_trainer_class: " + msg, file=sys.stderr)
    raise SystemExit(2)


def decomp_dir(name: str) -> Path:
    try:
        out = subprocess.run([str(MMO / "tools" / "decomp_dir.sh"), name],
                             capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError):
        die("no checkout of %s; tools/decomp_dir.sh says where it looks" % name)
    return Path(out.stdout.strip())


def normalise(name: str) -> str:
    """One spelling of a class, out of the two trees' habits.

    `_GS` marks a Gold/Silver drawing of a class this game already has -- a
    Bird Keeper is a Bird Keeper -- so it is dropped, and the shipped text
    still has to agree before the pair is kept.
    """
    for prefix in ("PKMN_", "POKEMON_"):
        if name.startswith(prefix):
            name = name[len(prefix):]
    if name.endswith("_GS"):
        name = name[:-3]
    name = re.sub(r"_M$", "_MALE", name)
    name = re.sub(r"_F$", "_FEMALE", name)
    return name


def hg_classes(tree: Path) -> dict[int, str]:
    text = (tree / HG_CONSTANTS).read_text()
    out = {int(m.group(2)): m.group(1) for m in
           re.finditer(r"#define\s+TRAINERCLASS_(\w+)\s+(\d+)", text)}
    if not out:
        die("no TRAINERCLASS_ constants in %s" % (tree / HG_CONSTANTS))
    return out


def hg_names(tree: Path) -> dict[int, str]:
    text = (tree / HG_NAMES).read_text(encoding="utf-8")
    out = {}
    for m in re.finditer(r'<row id="[^"]*" index="(\d+)">.*?'
                         r'<language name="English">(.*?)</language>',
                         text, re.S):
        out[int(m.group(1))] = m.group(2).strip()
    if not out:
        die("no rows in %s" % (tree / HG_NAMES))
    return out


def hg_genders(tree: Path) -> dict[str, str]:
    """The class -> gender table HeartGold's own party generator reads."""
    text = (tree / HG_GENDERS).read_text()
    m = re.search(r"static const u8 sTrainerGenders\[\] = \{(.*?)\n\};",
                  text, re.S)
    if m is None:
        die("no sTrainerGenders[] in %s" % (tree / HG_GENDERS))
    out = {}
    for row in re.finditer(r"TRAINER_(MALE|FEMALE|DOUBLE),\s*//\s*"
                           r"TRAINERCLASS_(\w+)", m.group(1)):
        out[row.group(2)] = row.group(1)
    if not out:
        die("sTrainerGenders[] in %s names no class in its comments"
            % (tree / HG_GENDERS))
    return out


def pl_classes(tree: Path) -> dict[int, str]:
    for rel in PL_CONSTANTS:
        if (tree / rel).is_file():
            text = (tree / rel).read_text()
            break
    else:
        die("no generated/trainer_classes.h under %s (an engine build writes "
            "it; this table is committed so a fill never needs one)" % tree)
    out: dict[int, str] = {}
    for m in re.finditer(r"TRAINER_CLASS_(\w+)\s*=\s*(\d+),", text):
        out.setdefault(int(m.group(2)), m.group(1))
    if not out:
        die("no TRAINER_CLASS_ constants in %s" % tree)
    return out


def pl_names(tree: Path) -> list[str]:
    d = json.loads((tree / PL_NAMES).read_text(encoding="utf-8"))
    return [m["en_US"].strip() for m in d["messages"]]


def main(argv: list[str]) -> int:
    out_path = Path(argv[0]) if argv else MMO / "TRAINER_CLASS"
    hg = decomp_dir("pokeheartgold")
    pl = decomp_dir("pokeplatinum")
    print("gen_trainer_class: heartgold %s" % hg)
    print("gen_trainer_class: platinum  %s" % pl)

    hgc, hgn, hgg = hg_classes(hg), hg_names(hg), hg_genders(hg)
    plc, pln = pl_classes(pl), pl_names(pl)
    if len(pln) != len(plc):
        die("this game has %d classes and %d printed names; the two have to be "
            "the same list" % (len(plc), len(pln)))

    by_norm: dict[str, int] = {}
    for i, name in sorted(plc.items()):
        by_norm.setdefault(normalise(name), i)

    rows, refused = [], {}
    for i in sorted(hgc):
        name = hgc[i]
        j = by_norm.get(normalise(name))
        if j is None:
            refused[i] = "no class of this game's is spelt like it"
        elif i not in hgn:
            refused[i] = "HeartGold prints no name for it"
        elif hgn[i] != pln[j]:
            refused[i] = ("the constants agree and the printed names do not "
                          "(%r against %r)" % (hgn[i], pln[j]))
        else:
            rows.append((i, j, "paired", hgn[i], name, plc[j]))
            continue
        gender = hgg.get(name, "MALE")
        if gender == "DOUBLE":
            gender = "MALE"
        j = FALLBACK[gender]
        rows.append((i, j, "fallback", hgn.get(i, "-"), name, plc[j]))

    paired = sum(1 for r in rows if r[2] == "paired")
    text = [
        "# TRAINER_CLASS -- GENERATED by tools/gen_trainer_class.py;"
        " DO NOT EDIT.",
        "#",
        "# A HeartGold trainer class -> this game's. tools/porttrainers.py",
        "# reads it, and a ported trainer's `trdata` carries the number in",
        "# the second column rather than its own.",
        "#",
        "# WHY A TABLE AT ALL. This game indexes three 105-entry tables by the",
        "# class byte -- the gender its party generator uses, the prize",
        "# multiplier, and the name a battle prints. HeartGold's classes run",
        "# to %d, so a carried byte reads past the end of all three."
        % max(hgc),
        "#",
        "# TWO ORACLES. A `paired` row is one both agree on: the two trees'",
        "# own constants, normalised for the spelling each happens to use,",
        "# AND the name each game actually prints (HeartGold's msg_0730 by",
        "# class, this game's bank 619). Neither is derived from the other.",
        "# The constants alone pair Johto's Rival with Sinnoh's, whose text",
        "# reads %r; the text alone cannot tell apart the eleven classes of"
        % pln[63],
        "# this game's that print the same generic line.",
        "#",
        "# A `fallback` row is one a person chose because no oracle could.",
        "# Sixteen of Johto's classes are Johto's -- Sage, Firebreather, Team",
        "# Rocket, Boarder -- and this game has no drawing of any of them.",
        "# Their trainers still fight, as %d or %d by the HeartGold class's"
        % (FALLBACK["MALE"], FALLBACK["FEMALE"]),
        "# own gender: the two classes no trainer of this game's uses, whose",
        "# picture is a plain trainer and whose printed name is the generic",
        "# one. What that costs is in mmo/MAPFORMATS.md.",
        "#",
        "# %d classes: %d paired, %d fallback." % (len(rows), paired,
                                                   len(rows) - paired),
        "#",
        "# Rows: hg <class> <this game's> <how> <heartgold> <this game's>"
        "  # printed name",
        "",
    ]
    for i, j, how, shown, hn, pn in rows:
        text.append("hg %4d %4d  %-8s  %-26s %-26s  # %s"
                    % (i, j, how, hn, pn, shown))
    out_path.write_text("\n".join(text) + "\n")
    print("gen_trainer_class: %d rows -> %s (%d paired, %d fallback)"
          % (len(rows), out_path, paired, len(rows) - paired))
    for i in sorted(refused):
        if any(r[0] == i and r[2] == "fallback" for r in rows):
            print("  %3d %-24s %s" % (i, hgc[i], refused[i]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
