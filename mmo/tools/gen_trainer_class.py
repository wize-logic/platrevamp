#!/usr/bin/env python3
"""Generate mmo/data/TRAINER_CLASS: a HeartGold trainer class -> this game's.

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
oracle confirmed it. What it costs is in mmo/docs/MAPFORMATS.md.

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
HG_ENCOUNTER_BGM = "src/field_bgm.c"
# The two tables a class byte still indexes in HeartGold's assembly: what a
# class pays per level of its last monster (the battle overlay's
# sPrizeMoneyTbl, one row per class) and which theme its fight opens with
# (battle_intro_config.c: a class -> parameter list, then parameter -> sequence).
HG_PRIZES = "asm/overlay_12_battle_command.s"
HG_BATTLE_BGM = "src/battle_intro_config.c"

# APPENDED, not stood in for. A class this game has no drawing of used to
# fight as one of two plain classes, nameless and prizeless. Now the porter
# appends the class itself -- its five picture files, its printed name, its
# gender and its prize rate -- at the first id past this game's own, in the
# order the source numbers them, and the patched engine reads a class past
# its tables out of the package. Only a class the cartridge draws can be
# appended: HeartGold's picture archive holds 129 classes (645 members of
# five, measured 2026-08-21), and the constants past that are phone-book
# ids sharing the namespace.
HG_PICTURE_CLASSES = 129
PL_CLASS_COUNT = 105

# What a trainer of a class is HEARD as when their eyes meet yours, which is a
# different question from what they are DRAWN as and has to be asked
# separately. This game picks the track off the class byte too, so a carried
# trainer wearing a stand-in class is heard as the stand-in -- a Kanto
# scientist announced by whatever this game gives its own class 47.
#
# HeartGold's table has a column per region and one row uses it: a Scientist is
# Team Rocket's theme in Johto and the plain suspicious one in Kanto, because a
# Kanto scientist is not Rocket. Both are carried and the porter picks by the
# region the trainer stands in.
HG_ENCOUNTER_DEFAULT = "SEQ_GS_EYE_J_SHOUNEN"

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


def hg_encounter_bgm(tree: Path) -> dict[str, tuple[str, str]]:
    """Each class's eyes-meet track, by class constant, Johto then Kanto."""
    text = (tree / HG_ENCOUNTER_BGM).read_text()
    body = re.search(r"sTrainerEncounterMusicParam\[\]\[3\]\s*=\s*\{(.*?)\n\};",
                     text, re.S)
    if body is None:
        die("no sTrainerEncounterMusicParam[][3] in %s"
            % (tree / HG_ENCOUNTER_BGM))
    out = {}
    for cls, johto, kanto in re.findall(
            r"\{\s*(TRAINERCLASS_\w+)\s*,\s*(\w+)\s*,\s*(\w+)\s*\}",
            body.group(1)):
        out[cls] = (johto, kanto)
    if not out:
        die("no rows in sTrainerEncounterMusicParam[][3]")
    return out


def hgb_of(hgb: dict[str, tuple[str, str]], name: str) -> tuple[str, str]:
    """A class with no row of its own is heard as the table's own default."""
    return hgb.get("TRAINERCLASS_" + name,
                   (HG_ENCOUNTER_DEFAULT, HG_ENCOUNTER_DEFAULT))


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


def hg_prizes(tree: Path) -> dict[str, int]:
    """What a class pays per level of its last monster, by class constant."""
    text = (tree / HG_PRIZES).read_text()
    body = text.split("sPrizeMoneyTbl:", 1)
    if len(body) < 2:
        die("no sPrizeMoneyTbl in %s" % (tree / HG_PRIZES))
    out = {}
    for m in re.finditer(r"\.short\s+TRAINERCLASS_(\w+),\s*(\d+)", body[1]):
        out[m.group(1)] = int(m.group(2))
        if len(out) > 400:
            break
    if not out:
        die("sPrizeMoneyTbl in %s names no class" % (tree / HG_PRIZES))
    return out


def hg_battle_bgm(tree: Path) -> dict[str, str]:
    """The theme a class's fight opens with, by class constant.

    Two tables: `sTrainerBattleIntroParams` maps a class to a parameter and
    `sBattleIntroEffectsAndMusic` maps the parameter to an intro effect and a
    sequence. A class in neither plays the plain trainer theme, which the
    caller writes as `-`.
    """
    text = (tree / HG_BATTLE_BGM).read_text()
    m1 = re.search(r"sTrainerBattleIntroParams\[\d*\]\s*=\s*\{(.*?)\n\};", text, re.S)
    m2 = re.search(r"sBattleIntroEffectsAndMusic\[\d*\]\s*=\s*\{(.*?)\n\};", text, re.S)
    if m1 is None or m2 is None:
        die("the class and parameter tables moved in %s" % (tree / HG_BATTLE_BGM))
    param_of = {c: int(n) for c, n in
                re.findall(r"\{\s*TRAINERCLASS_(\w+)\s*,\s*(\d+)\s*\}",
                           m1.group(1))}
    seqs = re.findall(r"\{\s*(?:0x[0-9A-Fa-f]+|\d+)\s*,\s*(SEQ_\w+)\s*\}",
                      m2.group(1))
    out = {}
    for cls, n in param_of.items():
        if n < len(seqs):
            out[cls] = seqs[n]
    if not out:
        die("the class table in %s names no class" % (tree / HG_BATTLE_BGM))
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
    out_path = Path(argv[0]) if argv else MMO / "data" / "TRAINER_CLASS"
    hg = decomp_dir("pokeheartgold")
    pl = (MMO.parent / "engine")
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

    hgb = hg_encounter_bgm(hg)
    hgp = hg_prizes(hg)
    hgv = hg_battle_bgm(hg)
    if len(plc) != PL_CLASS_COUNT:
        die("this game has %d classes and the appended ids start at %d; "
            "one of the two moved" % (len(plc), PL_CLASS_COUNT))

    def extras(name: str) -> tuple[str, int, str]:
        gender = hgg.get(name, "MALE")
        if gender == "DOUBLE":
            gender = "MALE"
        return (gender[0], hgp.get(name, 0), hgv.get(name, "-"))

    rows, refused = [], {}
    appended = 0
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
            rows.append((i, j, "paired", hgn[i], name, plc[j])
                        + hgb_of(hgb, name) + extras(name))
            continue
        if i < HG_PICTURE_CLASSES and i in hgn:
            j = PL_CLASS_COUNT + appended
            appended += 1
            rows.append((i, j, "appended", hgn[i], name, "-")
                        + hgb_of(hgb, name) + extras(name))
            continue
        gender = hgg.get(name, "MALE")
        if gender == "DOUBLE":
            gender = "MALE"
        j = FALLBACK[gender]
        rows.append((i, j, "fallback", hgn.get(i, "-"), name, plc[j])
                    + hgb_of(hgb, name) + extras(name))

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
        "# An `appended` row is a class this game has no drawing of, carried",
        "# whole: tools/porttrainers.py appends its five picture files, its",
        "# printed name, its gender and its prize rate at the id in the second",
        "# column -- %d and up, in the source's own order -- and the patched"
        % PL_CLASS_COUNT,
        "# engine reads a class past its tables out of the package. Sage,",
        "# Firebreather, Team Rocket, every gym leader: a Johto class is",
        "# drawn and named as its own.",
        "#",
        "# A `fallback` row is a class the cartridge draws no picture of (the",
        "# constants past %d are phone-book ids sharing the namespace); its"
        % HG_PICTURE_CLASSES,
        "# trainers fight as %d or %d by the HeartGold class's own gender,"
        % (FALLBACK["MALE"], FALLBACK["FEMALE"]),
        "# the two classes no trainer of this game's uses.",
        "#",
        "# %d classes: %d paired, %d appended, %d fallback."
        % (len(rows), paired, appended, len(rows) - paired - appended),
        "#",
        "# The two tracks are what HeartGold plays when a trainer of that",
        "# class sees you, in Johto and in Kanto. This game chooses that off",
        "# the class byte as well, so without them a carried trainer is heard",
        "# as whatever stand-in they are drawn as. Then the class's gender",
        "# (M/F), what it pays per level of its last monster, and the theme",
        "# its fight opens with (`-` is the plain trainer theme; the gym",
        "# leader one is region-specific and the porter takes the header's).",
        "#",
        "# Rows: hg <class> <this game's> <how> <heartgold> <this game's>"
        " <johto track> <kanto track> <gender> <prize> <battle>  # printed name",
        "",
    ]
    for i, j, how, shown, hn, pn, jseq, kseq, gender, prize, battle in rows:
        text.append("hg %4d %4d  %-8s  %-26s %-26s %-22s %-22s %s %3d %-24s  # %s"
                    % (i, j, how, hn, pn, jseq, kseq, gender, prize, battle,
                       shown))
    out_path.write_text("\n".join(text) + "\n")
    print("gen_trainer_class: %d rows -> %s (%d paired, %d appended, %d "
          "fallback)" % (len(rows), out_path, paired, appended,
                         len(rows) - paired - appended))
    for i in sorted(refused):
        if any(r[0] == i and r[2] == "fallback" for r in rows):
            print("  %3d %-24s %s" % (i, hgc[i], refused[i]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
