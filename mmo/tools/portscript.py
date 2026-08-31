#!/usr/bin/env python3
"""Turn a HeartGold map's field scripts into scripts this game runs.

`mmo/SCRCMD` says which command is which. This says what a port may do with
one, and the answer is not a byte-for-byte remap.

WHY NOT A REMAP. A ported region is a world where HeartGold's story has not
happened: no badges, no rival, no Team Rocket, and no flag or variable of that
story carried across -- their numbers mean something else in this game's own
save, and writing one would corrupt it. But nearly every person in Johto is
behind a branch on exactly those numbers:

    LockAll / FacePlayer
    CompareVarToValue VAR_x, 1
    GoToIf  ne, +13
    NPCMsg  9
    WaitButton / CloseMsg / ReleaseAll / End

A remap would have to carry VAR_x. A port does not have to: it KNOWS what
VAR_x reads, because nothing in this world has ever set it. So this FOLDS the
story instead of carrying it -- every read of a flag or a variable answers with
its initial value, every write is dropped, and every branch that follows is
decided here rather than at run time. What comes out is the straight line the
game would have run on a fresh save: the line that person says before anything
has happened, which is the only line a world with no story has any business
showing.

The comparison that decides a branch is the same table in both games, byte for
byte -- `sConditionTable[6][3]`, lt/eq/gt/le/ge/ne against a result of 0, 1 or
2 -- decompiled twice, apart, identically. That is the oracle for the folding.

WHAT COMES OUT is a script archive of this game's own: the same number of
entries, so an object event's script id still names the same person's script,
each one a straight line of commands `mmo/SCRCMD` paired and the movement data
it points at carried behind them. An entry this cannot fold whole is emitted as
a bare `End`, which is what that person already does today.

WHAT REFUSES AN ENTRY, each of them counted rather than guessed past:

    a command mmo/SCRCMD does not pair            -- no oracle for it
    a command with a `foreign` operand             -- a number we cannot name
    a `story` command that is neither a read this  -- an effect we cannot fold
      knows how to fold nor a write it may drop
    a `sound` command that also does something else -- the sound alone is
                                                       dropped, not the rest
    a jump backwards, or any pc visited twice      -- a loop, and folding one
                                                      does not terminate
    a trace longer than the step cap
"""

from __future__ import annotations

import re
import struct
from pathlib import Path

SCRIPT_TABLE_END = 0xFD13
MOVEMENT_END = 254
MOVEMENT_RECORD = 4          # a u16 action and a u16 count, in both games

# How far a fold may run before it is called a loop. The longest Johto script
# that folds is far under this; the cap is what makes a mistake finite.
STEP_CAP = 512

# THE STORY, FOLDED. A world this port makes has never run HeartGold's story,
# so every variable in it is zero and every flag is clear -- and the two
# commands that ask are the two that decide almost every branch in Johto.
#
# `comparisonResult` is 0 for less, 1 for equal, 2 for greater in both games
# (`Compare`), and a flag check writes the flag itself, so a clear flag is 0.
# Each row is by NAME, because a table regenerated after an opcode moved should
# stop this rather than fold the wrong command.
def _compare(a: int, b: int) -> int:
    return 0 if a < b else (1 if a == b else 2)


STORY_READ = {
    # name: (operands) -> the comparison result it leaves behind
    "CompareVarToValue": lambda ops: _compare(0, ops[1]),
    "CompareVarToVar": lambda ops: _compare(0, 0),
    "CheckFlag": lambda ops: 0,
    "CheckTrainerFlag": lambda ops: 0,
}

# Writes to a story nothing reads. Dropping them is the same statement as
# folding the reads: the story is frozen where it started.
STORY_WRITE = {
    "SetFlag", "ClearFlag", "SetTrainerFlag", "ClearTrainerFlag",
    "AddVar", "SubVar", "SetVar", "CopyVar", "SetOrCopyVar",
    "SetVarFromValue", "SetVarFromVar",
}

# LEFT BEHIND, for the same reason a story write is dropped: the number in it
# is an index into an archive numbered by the game it came from, and this port
# carries no mapping for it. A command whose operands are ALL sound ids or
# immediates is presentation and nothing else -- the beep before a line of
# dialogue, which is what 958 of Johto's 1,673 scripts open with -- so dropping
# it costs the beep and keeps the person. A command with any other operand is
# refused rather than dropped, because dropping one of those would change what
# the script does rather than how it sounds.
DROPPABLE = {"sound", "value"}

# The control flow this folds through. Everything else is a straight command.
GOTO, GOTO_IF, CALL, CALL_IF, RETURN, END = (
    "GoTo", "GoToIf", "Call", "CallIf", "Return", "End")

# `sConditionTable[6][3]`, from both games' scrcmd.c -- identical, and the
# reason a folded branch is a decision rather than a guess.
CONDITION = (
    (1, 0, 0),   # <
    (0, 1, 0),   # ==
    (0, 0, 1),   # >
    (1, 1, 0),   # <=
    (0, 1, 1),   # >=
    (1, 0, 1),   # !=
)

ROW = re.compile(
    r"^hg\s+(\d+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s*$")


class Command:
    __slots__ = ("hg", "pl", "classes", "hg_name", "pl_name", "widths")

    def __init__(self, hg, pl, classes, hg_name, pl_name, widths):
        self.hg = hg
        self.pl = pl
        self.classes = classes
        self.hg_name = hg_name
        self.pl_name = pl_name
        self.widths = widths


def load_table(path: Path) -> dict[int, Command]:
    """mmo/SCRCMD: every command a port may carry, and what its operands are.

    A row whose class is `foreign` is left out here rather than carried and
    checked later, so a script that reaches one stops with "no row" -- which
    is the same sentence as a command the alignment never paired, and true for
    the same reason: this port cannot say what the number in it means.
    """
    if not path.is_file():
        raise SystemExit("portscript: no %s; run tools/gen_scripts.py" % path)
    out: dict[int, Command] = {}
    for line in path.read_text().splitlines():
        m = ROW.match(line)
        if not m:
            continue
        hg, pl = int(m.group(1)), int(m.group(2))
        widths = [] if m.group(3) == "-" else [int(x) for x in m.group(3).split(",")]
        classes = [] if m.group(4) == "plain" else m.group(4).split(",")
        if "foreign" in classes or len(widths) != len(classes):
            continue
        out[hg] = Command(hg, pl, classes, m.group(5), m.group(6), widths)
    return out


def entry_offsets(member: bytes) -> tuple[list[int], int]:
    """Where each script in a member starts, and where the table ends.

    An entry is an s32 relative to the word after itself, and the table is
    closed by the halfword the engine tests for. Both games read it this way.
    """
    out: list[int] = []
    p = 0
    while p + 4 <= len(member):
        if struct.unpack_from("<H", member, p)[0] == SCRIPT_TABLE_END:
            return out, p + 2
        off = struct.unpack_from("<i", member, p)[0]
        p += 4
        out.append(p + off)
    return out, p


def movement_block(member: bytes, at: int) -> bytes | None:
    """One applymovement's data: (action, count) pairs up to the terminator."""
    p = at
    while p + MOVEMENT_RECORD <= len(member):
        action = struct.unpack_from("<H", member, p)[0]
        p += MOVEMENT_RECORD
        if action == MOVEMENT_END:
            return member[at:p]
    return None


class Fold:
    """One entry, traced from its start with the story held at its start."""

    def __init__(self, member: bytes, table: dict[int, Command]):
        self.member = member
        self.table = table

    def run(self, start: int) -> tuple[list, str]:
        out: list = []
        stack: list[int] = []
        seen: set[int] = set()
        cmp_result = 0
        pc = start
        for _ in range(STEP_CAP):
            if pc in seen:
                return [], "a pc reached twice, so the fold does not terminate"
            seen.add(pc)
            if pc < 0 or pc + 2 > len(self.member):
                return [], "a jump outside the member"
            op = struct.unpack_from("<H", self.member, pc)[0]
            cmd = self.table.get(op)
            if cmd is None:
                return [], "command %d has no row in mmo/SCRCMD" % op
            p = pc + 2
            ops = []
            for w in cmd.widths:
                if p + w > len(self.member):
                    return [], "an operand past the end of the member"
                ops.append(int.from_bytes(self.member[p:p + w], "little"))
                p += w
            # A jump operand is relative to the word after itself, and this is
            # where "the word after itself" is.
            after = p

            if cmd.hg_name == END:
                out.append((cmd, ops, None))
                return out, ""
            if cmd.hg_name in STORY_READ:
                cmp_result = STORY_READ[cmd.hg_name](ops)
                pc = after
                continue
            if cmd.hg_name in STORY_WRITE:
                pc = after
                continue
            if "story" in cmd.classes:
                return [], ("%s touches the story and this knows neither how "
                            "to fold it nor that it may be dropped"
                            % cmd.hg_name)
            if "sound" in cmd.classes:
                if not set(cmd.classes) <= DROPPABLE:
                    return [], ("%s names a sound and does something else too"
                                % cmd.hg_name)
                pc = after
                continue
            if cmd.hg_name == GOTO:
                pc = after + _signed(ops[-1])
                continue
            if cmd.hg_name == CALL:
                stack.append(after)
                pc = after + _signed(ops[-1])
                continue
            if cmd.hg_name == RETURN:
                if not stack:
                    return [], "a return with nothing to return to"
                pc = stack.pop()
                continue
            if cmd.hg_name in (GOTO_IF, CALL_IF):
                cond = ops[0]
                if cond >= len(CONDITION):
                    return [], "condition %d is past the table" % cond
                if CONDITION[cond][cmp_result]:
                    if cmd.hg_name == CALL_IF:
                        stack.append(after)
                    pc = after + _signed(ops[-1])
                else:
                    pc = after
                continue
            # A straight command. Its jump operands are data pointers rather
            # than control flow -- an applymovement's block -- so the block is
            # carried and the pointer is remade at assembly.
            blocks = []
            for i, kind in enumerate(cmd.classes):
                if kind == "jump":
                    at = after + _signed(ops[i])
                    blk = movement_block(self.member, at)
                    if blk is None:
                        return [], "%s points at data with no end" % cmd.hg_name
                    blocks.append((i, blk))
            out.append((cmd, ops, blocks or None))
            pc = after
        return [], "longer than the %d-step cap" % STEP_CAP


def _signed(v: int) -> int:
    return v - 0x100000000 if v >= 0x80000000 else v


def assemble(traces: list[list | None]) -> bytes:
    """A script archive of this game's own: a table, the entries, the data.

    An entry that would not fold is a bare `End`, so an object event's script
    id still names its own entry and the person it belongs to does nothing --
    which is what every person in a ported map does today.
    """
    end_op = None
    for tr in traces:
        for cmd, _ops, _b in (tr or []):
            if cmd.hg_name == END:
                end_op = cmd.pl
    if end_op is None:
        end_op = 2                              # SCRCMD_END, in both games

    bodies: list[bytearray] = []
    fixups: list[list[tuple[int, bytes]]] = []
    for tr in traces:
        body = bytearray()
        fix: list[tuple[int, bytes]] = []
        if tr is None:
            body += struct.pack("<H", end_op)
        else:
            for cmd, ops, blocks in tr:
                body += struct.pack("<H", cmd.pl)
                blk = dict(blocks or [])
                for i, w in enumerate(cmd.widths):
                    if i in blk:
                        fix.append((len(body), blk[i]))
                        body += b"\0" * w
                    else:
                        body += ops[i].to_bytes(w, "little")
        bodies.append(body)
        fixups.append(fix)

    table = 4 * len(bodies) + 2
    at = table
    starts = []
    for b in bodies:
        starts.append(at)
        at += len(b)
    # The data every applymovement points at, once each, behind the code.
    data: dict[bytes, int] = {}
    for fix in fixups:
        for _, blk in fix:
            if blk not in data:
                data[blk] = at
                at += len(blk)

    out = bytearray()
    for i, s in enumerate(starts):
        # The offset is relative to the word AFTER this one.
        out += struct.pack("<i", s - (4 * (i + 1)))
    out += struct.pack("<H", SCRIPT_TABLE_END)
    for i, b in enumerate(bodies):
        base = starts[i]
        for at_in_body, blk in fixups[i]:
            # A data pointer is relative to the word after itself too.
            here = base + at_in_body
            struct.pack_into("<i", b, at_in_body, data[blk] - (here + 4))
        out += b
    for blk in data:
        out += blk
    return bytes(out)


def convert(member: bytes, table: dict[int, Command],
            stats: dict) -> tuple[bytes, list[bool]]:
    """One map's scripts, folded. Returns the member and which entries kept."""
    starts, _ = entry_offsets(member)
    traces: list[list | None] = []
    kept: list[bool] = []
    for s in starts:
        trace, why = Fold(member, table).run(s)
        if why:
            traces.append(None)
            kept.append(False)
            stats[why.split(" -- ")[0][:64]] = \
                stats.get(why.split(" -- ")[0][:64], 0) + 1
        else:
            traces.append(trace)
            kept.append(True)
    return assemble(traces), kept
