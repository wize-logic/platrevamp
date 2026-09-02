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

    python3 mmo/tests/fold_probe.py <mmo-root>
"""

import struct
import sys

sys.path.insert(0, sys.argv[1] + "/tools")
import portscript
from pathlib import Path
tab = portscript.load_table(Path(sys.argv[1]) / "SCRCMD")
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
print("%s %s" % ("folded" if kept[0] else "refused", seen))
