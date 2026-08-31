#!/usr/bin/env python3
"""Carry HeartGold's trainers into this game's own trainer archives.

A ported route trainer needs NO PORTED SCRIPT. Both games address a trainer
the same way -- the object event's script id is `3000 + trainer - 1` for a
single battle and `5000 + trainer - 1` for a double, and both games' own
constants say those two numbers (`_std_npc_trainer` / `_std_npc_trainer_2`
there, `SCRIPT_ID_OFFSET_SINGLE_BATTLES` / `_DOUBLE_BATTLES` here) -- and this
game's own common script `Battles_Trainer` does the whole encounter off that
id: the approach, the intro line, the battle, the defeated flag, the line
afterwards. So what crosses is the trainer's DATA, and what changes is the
number that names it.

WHAT CROSSES, AND THE FOUR THINGS THAT SAY IT MAY:

    trdata   the header: which of the four party shapes, the class, the party
             size, four held items, the AI mask, the battle type. TWENTY BYTES
             IN BOTH GAMES, field for field: both trees' own accessors walk the
             same ten fields in the same order (`TrainerAttr` there,
             `TrainerDataParam` here), and this game's own build file says its
             `trainerType` is "internally called trainerType for compatibility
             reasons" where it means the class. Measured over every member of
             both: byte 0 is 0..3 on both sides, byte 2 is 0 in all 1,666, and
             the battle type is 0 or 2 on both. One byte is rewritten -- the
             class -- because the two games' class lists are different lists.

    trpoke   the party. Carried VERBATIM. For all twenty-two combinations of
             party shape and party size that either game uses, the member is
             the same number of bytes in both -- 8/16/24/32/40/48, 16/32/48/
             64/80/96, 12/20/32, 20/36/56/72/92/108 -- so there is nothing to
             reinterpret. Species, moves and items are Gen 4's shared numbering
             and the carried set reaches 463, 458 and 281 against ceilings of
             493, 467 and 467.

    trmsg    what a trainer says. `trtblofs` is one u16 per trainer, a byte
             offset into the single member of `trtbl`; `trtbl` is (trainer,
             message type) in four bytes each, and the record's own ordinal is
             the string's index in the message bank. Both games read it with
             the same six lines. The message TYPES are the same numbers with
             the same meanings too -- 0 intro, 1 defeat, 2 afterwards, 3..10
             the double-battle set.

    names    one string per trainer in a bank of its own: msg_0729 there,
             bank 618 here.

WHAT IT COSTS. A trainer whose class this game has no drawing of keeps its
trainer and loses its class -- see mmo/TRAINER_CLASS, and mmo/MAPFORMATS.md for
what that looks like on the screen.
"""

from __future__ import annotations

import re
import struct
import sys
from pathlib import Path

# HeartGold's own, by the paths its filesystem.mk gives them.
SRC_TRDATA = "a/0/5/5"
SRC_TRPOKE = "a/0/5/6"
SRC_TRTBL = "a/0/5/7"
SRC_TRTBLOFS = "a/1/3/1"
SRC_MSG = "a/0/2/7"
SRC_MSG_NAMES = 729          # msg_0729, one string per trainer
SRC_MSG_LINES = 728          # msg_0728, one string per message record

DST_TRDATA = "poketool/trainer/trdata.narc"
DST_TRPOKE = "poketool/trainer/trpoke.narc"
DST_TRTBL = "poketool/trmsg/trtbl.narc"
DST_TRTBLOFS = "poketool/trmsg/trtblofs.narc"
DST_MSG = "msgdata/pl_msg.narc"
DST_MSG_NAMES = 618          # TEXT_BANK_NPC_TRAINER_NAMES
DST_MSG_LINES = 617          # TEXT_BANK_NPC_TRAINER_MESSAGES

# What this game's built image holds. An appended trainer starts here, the same
# rule the map archives follow, and the same reason: pc_modfs refuses a hole.
PL_TRAINER_COUNT = 928

# The two numbers both games use to turn an object event's script id into a
# trainer, and the first trainer index both count from.
SCRIPT_ID_SINGLE = 3000
SCRIPT_ID_DOUBLE = 5000
FIRST_TRAINER = 1

TRDATA_RECORD = 20
TRDATA_CLASS = 1             # the byte this rewrites
TRTBL_RECORD = 4

CLASS_ROW = re.compile(r"^hg\s+(\d+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)")


def die(msg: str) -> None:
    print("porttrainers: " + msg, file=sys.stderr)
    raise SystemExit(2)


def load_classes(path: Path) -> dict[int, tuple[int, str, str]]:
    """mmo/TRAINER_CLASS: HeartGold class -> (this game's, how, its name)."""
    if not path.is_file():
        die("no %s; run tools/gen_trainer_class.py" % path)
    out: dict[int, tuple[int, str, str]] = {}
    for line in path.read_text().splitlines():
        m = CLASS_ROW.match(line)
        if m:
            out[int(m.group(1))] = (int(m.group(2)), m.group(3), m.group(4))
    if not out:
        die("%s has no rows; regenerate it" % path)
    return out


def trainer_of_script(script: int) -> int | None:
    """The trainer an object event's script id names, or None if it names none.

    The same arithmetic in both games, from both games' own source.
    """
    if SCRIPT_ID_SINGLE <= script < SCRIPT_ID_DOUBLE:
        return script - SCRIPT_ID_SINGLE + FIRST_TRAINER
    if SCRIPT_ID_DOUBLE <= script < SCRIPT_ID_DOUBLE + 2000:
        return script - SCRIPT_ID_DOUBLE + FIRST_TRAINER
    return None


def script_of_trainer(script: int, trainer: int) -> int:
    """The same object event's script id, naming a trainer of this game's.

    Which of the two ranges it lands in is the SOURCE script's, because that is
    what says whether the object is the first or the second half of a double
    battle -- the battle type comes off `trdata` and is carried, but the seat
    does not.
    """
    base = SCRIPT_ID_SINGLE if script < SCRIPT_ID_DOUBLE else SCRIPT_ID_DOUBLE
    return base + trainer - FIRST_TRAINER


def offsets_of(ofs_member: bytes, trainer: int) -> int | None:
    """`trtblofs`: where a trainer's message records begin, or None.

    HeartGold's own table is two bytes short of its own trainer count -- 735
    entries for 738 trainers -- so the last three have no offset at all. That
    is a trainer with nothing to say, not an error.
    """
    at = trainer * 2
    if at + 2 > len(ofs_member):
        return None
    return struct.unpack_from("<H", ofs_member, at)[0]


def messages_of(tbl: bytes, ofs: bytes, trainer: int) -> list[tuple[int, int]]:
    """(message type, its index in the bank) for one trainer, in table order.

    Walked exactly as both games walk it: from the trainer's own offset, four
    bytes at a time, stopping at the end of the table or at the first record
    that belongs to somebody else.
    """
    out = []
    at = offsets_of(ofs, trainer)
    if at is None:
        return out
    while at + TRTBL_RECORD <= len(tbl):
        who, kind = struct.unpack_from("<HH", tbl, at)
        if who != trainer:
            break
        out.append((kind, at // TRTBL_RECORD))
        at += TRTBL_RECORD
    return out


class Carried:
    """What a run carried, and everything the caller has to write."""

    def __init__(self) -> None:
        self.ids: dict[int, int] = {}          # HeartGold trainer -> this game's
        self.members: list[tuple[str, int, bytes]] = []
        self.banks: dict[int, list[list[int]]] = {}   # bank -> its strings
        self.bank_seed: dict[int, int] = {}
        self.stats: dict[str, int] = {}

    def bump(self, key: str, n: int = 1) -> None:
        self.stats[key] = self.stats.get(key, 0) + n


def carry(src, dst, want: list[int], classes: dict[int, tuple[int, str, str]],
          decode_bank, first_id: int = PL_TRAINER_COUNT) -> Carried:
    """Every wanted trainer, appended to this game's archives from `first_id`.

    `src(path)` and `dst(path)` give an archive's members on each side and
    `decode_bank` turns a message bank into its strings; all three are passed
    in rather than imported, so this file opens no cartridge of its own and the
    porter's one open of each stays the only one.
    """
    out = Carried()

    s_data = src(SRC_TRDATA)
    s_poke = src(SRC_TRPOKE)
    s_tbl = src(SRC_TRTBL)[0]
    s_ofs = src(SRC_TRTBLOFS)[0]
    d_data = dst(DST_TRDATA)
    d_poke = dst(DST_TRPOKE)
    d_tbl = bytearray(dst(DST_TRTBL)[0])
    d_ofs = bytearray(dst(DST_TRTBLOFS)[0])

    if len(d_data) != first_id or len(d_poke) != first_id:
        die("this game holds %d trainer headers and %d parties; an append has "
            "to start at the count and they disagree"
            % (len(d_data), len(d_poke)))
    if len(d_ofs) != first_id * 2:
        die("this game's trtblofs is %d bytes for %d trainers; it has to be "
            "two per trainer" % (len(d_ofs), first_id))

    d_msg = dst(DST_MSG)
    raw_names = d_msg[DST_MSG_NAMES]
    raw_lines = d_msg[DST_MSG_LINES]
    names = decode_bank(raw_names)
    lines = decode_bank(raw_lines)
    out.bank_seed[DST_MSG_NAMES] = struct.unpack_from("<H", raw_names, 2)[0]
    out.bank_seed[DST_MSG_LINES] = struct.unpack_from("<H", raw_lines, 2)[0]
    if len(names) != first_id:
        die("this game's trainer-name bank holds %d strings for %d trainers"
            % (len(names), first_id))
    if len(lines) * TRTBL_RECORD != len(d_tbl):
        die("this game's trainer-message bank holds %d strings and its message "
            "table has %d records; a record's own ordinal IS its string, so "
            "the two are the same length or neither can be appended to"
            % (len(lines), len(d_tbl) // TRTBL_RECORD))

    s_msg = src(SRC_MSG)
    src_names = decode_bank(s_msg[SRC_MSG_NAMES])
    src_lines = decode_bank(s_msg[SRC_MSG_LINES])

    at = first_id
    for t in want:
        if not (0 < t < len(s_data)):
            out.bump("past the source's own trainers")
            continue
        header = bytearray(s_data[t])
        if len(header) != TRDATA_RECORD:
            die("HeartGold trainer %d is %d bytes, not %d"
                % (t, len(header), TRDATA_RECORD))
        row = classes.get(header[TRDATA_CLASS])
        if row is None:
            die("HeartGold class %d has no row in mmo/TRAINER_CLASS; "
                "regenerate it" % header[TRDATA_CLASS])
        header[TRDATA_CLASS] = row[0]
        out.bump("class " + row[1])

        out.members.append((DST_TRDATA, at, bytes(header)))
        out.members.append((DST_TRPOKE, at, s_poke[t]))
        out.ids[t] = at

        names.append(src_names[t] if t < len(src_names) else [0xFFFF])

        # The message records go behind every record this game already had, so
        # a trainer of this game's that has none still walks off the end of its
        # own run and finds nothing, exactly as it does today.
        mine = messages_of(s_tbl, s_ofs, t)
        d_ofs += struct.pack("<H", len(d_tbl))
        for kind, where in mine:
            if len(lines) * TRTBL_RECORD != len(d_tbl):
                die("the message table and its bank came apart at trainer %d "
                    "(%d records, %d strings)"
                    % (t, len(d_tbl) // TRTBL_RECORD, len(lines)))
            d_tbl += struct.pack("<HH", at, kind)
            lines.append(src_lines[where] if where < len(src_lines)
                         else [0xFFFF])
        out.bump("messages", len(mine))
        if not mine:
            out.bump("trainers with nothing to say")
        at += 1

    out.members.append((DST_TRTBL, 0, bytes(d_tbl)))
    out.members.append((DST_TRTBLOFS, 0, bytes(d_ofs)))
    out.banks[DST_MSG_NAMES] = names
    out.banks[DST_MSG_LINES] = lines
    out.bump("trainers", len(out.ids))
    return out
