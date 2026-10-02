#!/usr/bin/env python3
"""Fold one script built here, so the claim under a ported one is checked.

`tools/portscript.py` says that a branch on a story a ported region does not
carry is decided at PORT time and the un-taken side never lands. That is the
whole difference between a person saying their first line and a person saying
the line they say after a badge nobody in this world has earned, and it rests
on two things a table cannot check: the comparison result a story read leaves
behind (a variable nothing has set reads zero) and the condition table that
turns it into a jump (identical in both games, byte for byte).

So this assembles the shape every talking person in Johto has -- compare a
variable with 1, jump when equal, one message either side -- and asks which
message came out. `mmo/tests/mapformat_test.sh` runs it.

The movement clamp rides the same footing. An ApplyMovement's block crosses
through mmo/data/MOVEACT, and the claim there is threefold: a paired action keeps
its number and its count, one of the source's eight leaps past the table
lands as this game's own jumps (portscript.MOVE_LOWER), and an action the
source's own 113-row table does not have refuses the entry rather than
playing whatever this game keeps at that number. Three one-command entries
ask each in turn, and the table is held to covering every row under the
source's count.

    python3 mmo/tests/fold_probe.py <mmo-root>
"""

import struct
import sys

sys.path.insert(0, sys.argv[1] + "/tools")
import portscript
from pathlib import Path
tab = portscript.load_table(Path(sys.argv[1]) / "data" / "SCRCMD")
by = {c.hg_name: c for c in tab.values()}
# One entry: compare a story variable with 1, jump when equal, and two
# messages -- the shape every talking person in Johto has.
tail_a = struct.pack("<HB", by["NPCMsg"].hg, 4) + struct.pack("<H", by["End"].hg)
tail_b = struct.pack("<HB", by["NPCMsg"].hg, 9) + struct.pack("<H", by["End"].hg)
code = (struct.pack("<HHH", by["CompareVarToValue"].hg, 0x4000, 1)
        + struct.pack("<HBi", by["GoToIf"].hg, 1, len(tail_a))
        + tail_a + tail_b)
member = struct.pack("<i", 2) + struct.pack("<H", 0xFD13) + code
out, kept, _open = portscript.convert(member, tab, {})
p = 4 + 2
seen = []
while p < len(out):
    op = struct.unpack_from("<H", out, p)[0]; p += 2
    if op == by["End"].pl: break
    if op == by["NPCMsg"].pl: seen.append(out[p]); p += 1
verdict = "%s %s" % ("folded" if kept[0] else "refused", seen)

am = by["ApplyMovement"]
end_rec = struct.pack("<HH", portscript.MOVEMENT_END, 0)


def fold_block(block: bytes):
    # ApplyMovement's data pointer is relative to the word after the command;
    # the block sits right behind the entry's End.
    code = (struct.pack("<HHi", am.hg, 1, 2) + struct.pack("<H", by["End"].hg)
            + block)
    member = struct.pack("<i", 2) + struct.pack("<H", 0xFD13) + code
    out, kept, _open = portscript.convert(member, tab, {})
    return out, kept[0]


faults = []
same_blk = struct.pack("<HH", 12, 2) + end_rec
out, ok = fold_block(same_blk)
if not (ok and out.find(same_blk) >= 0):
    faults.append("identity")
leap = struct.pack("<HH", 105, 1) + end_rec
want = b"".join(struct.pack("<HH", a, c)
                for a, c in portscript.MOVE_LOWER[105]) + end_rec
out, ok = fold_block(leap)
if not (ok and out.find(want) >= 0 and out.find(leap) < 0):
    faults.append("lowered")
out, ok = fold_block(struct.pack("<HH", portscript.MOVE_MAX_HG, 1) + end_rec)
if ok:
    faults.append("refused")
covered = set(portscript._MOVES) | set(portscript.MOVE_LOWER)
gap = sorted(set(range(portscript.MOVE_MAX_HG)) - covered)
if gap or any(a >= portscript.MOVE_MAX_HG for a in portscript._MOVES) \
        or any(b >= portscript.MOVE_MAX_PL for b in portscript._MOVES.values()) \
        or any(a >= portscript.MOVE_MAX_PL
               for rows in portscript.MOVE_LOWER.values() for a, _ in rows):
    faults.append("coverage %s" % gap)
print("%s moves %s" % (verdict, "ok" if not faults else "BAD " + ",".join(faults)))
