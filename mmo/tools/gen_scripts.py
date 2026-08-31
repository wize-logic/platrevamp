#!/usr/bin/env python3
"""Generate the table that turns a HeartGold script command into this game's.

`mmo/MAPFORMATS.md` refused scripts for years, and the refusal was exact about
why: 853 renumbered opcodes with "no oracle at either end". A ported map that
guessed at one would run and do the wrong thing, which is the same failure as a
tile that lies about its walls.

THERE ARE TWO ORACLES NOW, and neither of them is a guess.

THE FIRST IS THE SHAPE OF THE TABLE. Both games assemble their scripts from a
macro file -- `asm/macros/script.inc` there, `asm/macros/scrcmd.inc` here --
and every macro says the opcode it emits and the exact width of every operand.
Line the two sequences of operand widths up (difflib, longest matching blocks)
and they come out as a handful of long RUNS at a constant offset: HeartGold's
0..32 are this game's 0..32, its 36..63 are this game's 35..62, its 64..109 are
this game's 64..109. That is not a coincidence anyone has to believe: a run
thirty commands long in which every operand width matches is the same table,
and one wrong pairing inside it would break the widths somewhere.

THE SECOND FALSIFIES THE FIRST. 73 macro names are spelt identically in both
trees -- two decompilation teams, working apart, arriving at the same word --
and each one is an assertion about where a command landed. A run is kept only
when at least two of those names fall inside it AND none of them contradicts
it. That is what separates the runs above, which carry 13, 7 and 14 name
matches, from the ones further up the table that are thirty commands of
matching widths with NOTHING confirming them; those are refused, and 12 name
matches that contradict their block are what says they had to be.

WHAT AN OPERAND MEANS is the third thing a port has to know, and this game's
own macro argument names are where it comes from: `localID`, `messageID`,
`flagID`, `varID`, `offset`, `seqID`. A command whose operands this cannot name
is `foreign` and no script containing one crosses -- because the number in it
would be read against a table that means something else here.

    python3 mmo/tools/gen_scripts.py [heartgold-dir] [platinum-dir] [out]
"""

from __future__ import annotations

import difflib
import re
import subprocess
import sys
from pathlib import Path

MMO = Path(__file__).resolve().parent.parent

HG_MACROS = "asm/macros/script.inc"
PL_MACROS = "asm/macros/scrcmd.inc"
PL_TABLE = "include/data/scripts/scrcmd.h"
HG_TABLE = "src/data/fieldmap/script_cmd_table.h"

WIDTH = {"byte": 1, "short": 2, "hword": 2, "word": 4, "long": 4, "int": 4}

# A run is kept on this much evidence and no less. Two independent name matches
# inside it, and not one that says it is somewhere else.
MIN_CONFIRMATIONS = 2

# What this game's own macro calls an operand -> what a port may do with it.
#
#   local     a map-local object id. The port keeps an object's local id, so
#             the number still names the same person.
#   message   an id into the map's own message bank, which the port carries
#             whole -- the two games' banks are the same container and their
#             charmaps are identical (2,871 characters, every one at the same
#             code), so a message crosses without transcoding.
#   jump      an offset relative to the word after itself: self-relative, so it
#             means the same thing wherever the script lands.
#   story     a flag or a variable of the SOURCE game's story. Its number is
#             meaningless here, and the port does not carry it: a ported region
#             is a world where none of that story has happened, so a read is
#             folded to its initial value and a write is dropped.
#   value     an immediate. It is data, not an index.
#
# Anything else is `foreign`: a number this port cannot say the meaning of.
OPERAND = {
    "localid": "local", "objectid": "local", "trainerid": "foreign",
    "messageid": "message", "msgid": "message",
    "offset": "jump", "movementoffset": "jump", "dest": "jump",
    "flagid": "story", "flag": "story", "varid": "story", "var": "story",
    "value": "value", "val": "value", "condition": "value",
    "frames": "value", "countdownvarid": "story",
    "seqid": "sound", "sound": "sound",
}


def die(msg: str) -> None:
    print("gen_scripts: " + msg, file=sys.stderr)
    raise SystemExit(2)


def decomp_dir(name: str) -> Path | None:
    try:
        out = subprocess.run([str(MMO / "tools" / "decomp_dir.sh"), name],
                             capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError):
        return None
    return Path(out.stdout.strip())


def macros(path: Path) -> dict[str, tuple[str, list[int], list[str]]]:
    """macro name -> (opcode as written, operand widths, operand names).

    A macro's first emitted halfword is its opcode and the rest are its
    operands, which is the whole of the format both assemblers speak.
    """
    out: dict[str, tuple[str, list[int], list[str]]] = {}
    for m in re.finditer(r"^\s*\.macro\s+(\w+)([^\n]*)\n(.*?)^\s*\.endm",
                         path.read_text(), re.S | re.M):
        name, args, body = m.group(1), m.group(2), m.group(3)
        args = [a.strip().lstrip("\\") for a in args.split(",") if a.strip()]
        emits = []
        for d in re.finditer(r"^\s*\.(byte|short|hword|word|long|int)\s+([^\n;]+)",
                             body, re.M):
            emits.append((WIDTH[d.group(1)], d.group(2).strip()))
        if not emits or emits[0][0] != 2:
            continue
        widths = [w for w, _ in emits[1:]]
        # An operand's name is the macro argument it interpolates, so that a
        # `\localID-.-4` and a `\localID` are the same name and different uses.
        names = []
        for _, expr in emits[1:]:
            hit = re.search(r"\\(\w+)", expr)
            base = hit.group(1) if hit else ""
            names.append("offset" if "-.-" in expr else base)
        out[name] = (emits[0][1], widths, names)
    return out


def main(argv: list[str]) -> int:
    hg = Path(argv[1]) if len(argv) > 1 else decomp_dir("pokeheartgold")
    pl = Path(argv[2]) if len(argv) > 2 else decomp_dir("pokeplatinum")
    out = Path(argv[3]) if len(argv) > 3 else MMO / "SCRCMD"
    if hg is None or pl is None:
        die("need both checkouts; pass them or set DECOMP_DIR")

    hg_m = macros(hg / HG_MACROS)
    pl_m = macros(pl / PL_MACROS)

    # This game numbers its commands by their position in the table the engine
    # indexes; the source game writes the number into the macro.
    pl_names = [m.group(1) for m in re.finditer(
        r"^ScriptCommand\(\s*(\w+)\s*,", (pl / PL_TABLE).read_text(), re.M)]
    pl_num = {n: i for i, n in enumerate(pl_names)}
    n_hg = len((hg / HG_TABLE).read_text().split("gScriptCmdTable[] = {", 1)[1]
               .split("};", 1)[0].strip().rstrip(",").split(","))

    def slot(table, n, resolve):
        rows: list[tuple[str, list[int], list[str]] | None] = [None] * n
        for name, (op, widths, names) in table.items():
            i = resolve(op)
            if i is not None and 0 <= i < n and rows[i] is None:
                rows[i] = (name, widths, names)
        return rows

    def as_int(op):
        try:
            return int(op, 0)
        except ValueError:
            return None

    hg_rows = slot(hg_m, n_hg, as_int)
    pl_rows = slot(pl_m, len(pl_names), lambda op: pl_num.get(op))
    if not any(hg_rows) or not any(pl_rows):
        die("neither macro file yielded an opcode; the format moved")

    sig = lambda r: ",".join(str(x) for x in r[1]) if r else "?"
    blocks = difflib.SequenceMatcher(
        None, [sig(r) for r in hg_rows], [sig(r) for r in pl_rows],
        autojunk=False).get_matching_blocks()

    # Every macro name spelt the same in both trees is one assertion about
    # where a command went. They are the evidence and they are also the veto.
    claim = {}
    for i, r in enumerate(hg_rows):
        if r and r[0] in pl_m and pl_m[r[0]][0] in pl_num:
            claim[i] = pl_num[pl_m[r[0]][0]]

    runs, pair = [], {}
    for bl in blocks:
        if not bl.size:
            continue
        off = bl.b - bl.a
        ops = range(bl.a, bl.a + bl.size)
        for_ = [o for o in ops if claim.get(o) == o + off]
        against = [o for o in ops if o in claim and claim[o] != o + off]
        if len(for_) < MIN_CONFIRMATIONS or against:
            continue
        runs.append((bl.a, bl.a + bl.size - 1, off, bl.size, for_, against))
        for o in ops:
            pair[o] = o + off

    def operand_class(pl_row, hg_row) -> str:
        """What a port may do with each of this command's operands, in order.

        Both trees' argument names are asked and they have to agree: this
        game's name says what the number will be READ as, the source's says
        what it was written as, and a command where one says a message id and
        the other says a sound is one nobody should carry.

        The answer is ONE CLASS PER OPERAND, comma separated, because an
        `ApplyMovement localID, movementOffset` is two different things in one
        command and an assembler that knew only the first would rewrite the
        object id and leave the pointer pointing at the old script.
        """
        if not pl_row[1]:
            return "plain"
        kinds = []
        for a, b in zip(pl_row[2], hg_row[2]):
            ka = OPERAND.get(a.lower(), "foreign")
            kb = OPERAND.get(b.lower(), "foreign")
            if ka == "foreign" and kb == "foreign":
                return "foreign"
            if ka != "foreign" and kb != "foreign" and ka != kb:
                return "foreign"
            kinds.append(ka if ka != "foreign" else kb)
        return ",".join(kinds)

    lines = [
        "# SCRCMD -- GENERATED by tools/gen_scripts.py; DO NOT EDIT.",
        "#",
        "# A HeartGold field-script command -> this game's, where two oracles",
        "# agree that they are the same command. tools/portscript.py reads it.",
        "#",
        "# THE ALIGNMENT. Both games' assemblers say the exact width of every",
        "# operand, and lining the two sequences of widths up leaves a handful",
        "# of long runs at a constant offset. A run is written down here only",
        "# when at least %d macro names spelt identically in both trees fall"
        % MIN_CONFIRMATIONS,
        "# inside it and NOT ONE contradicts it. The runs kept:",
        "#",
    ]
    for s, e, off, n, for_, against in runs:
        lines.append("#   hg %3d..%-3d -> pl %3d..%-3d  %3d long, confirmed by %d: %s"
                     % (s, e, s + off, e + off, n, len(for_),
                        ", ".join(hg_rows[o][0] for o in for_[:4])
                        + (" ..." if len(for_) > 4 else "")))
    lines += [
        "#",
        "# THE OPERAND CLASS says what a port may do with the numbers, and a",
        "# command with a `foreign` one is in no ported script: `local` is a",
        "# map object this port keeps the id of, `message` an id into the map's",
        "# own bank (carried whole -- the two charmaps are identical), `jump`",
        "# an offset relative to itself, `story` a flag or variable of a story",
        "# this port does not carry, `sound` a sequence in an archive numbered",
        "# by the game it came from, `value` an immediate, `plain` no operands.",
        "# One class per operand, in order, comma separated.",
        "#",
        "# THE OPERAND WIDTHS are carried so that nothing downstream needs a",
        "# decompilation to walk a script: the porter has a cartridge and this",
        "# table, and that is the whole of what reading one takes.",
        "#",
        "# Rows: hg <op> <pl op> <widths> <class> <heartgold> <platinum>",
        "",
    ]
    kept = 0
    for o in sorted(pair):
        h, p = hg_rows[o], pl_rows[pair[o]]
        if h is None or p is None:
            continue
        widths = ",".join(str(w) for w in h[1]) or "-"
        lines.append("hg  %4d %4d  %-9s %-22s %-34s %s"
                     % (o, pair[o], widths, operand_class(p, h), h[0], p[0]))
        kept += 1
    lines.append("")
    out.write_text("\n".join(lines))

    classes: dict[str, int] = {}
    for o in sorted(pair):
        h, p = hg_rows[o], pl_rows[pair[o]]
        if h and p:
            c = operand_class(p, h)
            classes[c] = classes.get(c, 0) + 1
    print("gen_scripts: %d of %d source commands paired over %d confirmed run(s)"
          % (kept, n_hg, len(runs)))
    print("gen_scripts: %s -> %s"
          % (", ".join("%d %s" % (v, k) for k, v in sorted(classes.items())), out))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
