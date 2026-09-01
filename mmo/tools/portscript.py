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

# The movement actions inside a carried block. The two games NUMBER the
# shared set identically -- every name mmo/MOVEACT pairs lands on itself --
# and HeartGold appends its own past this game's end (MAX_MOVEMENT_ACTION,
# generated/movement_actions.h). An appended action would be read against a
# table 154 long and assert in the draw, so it plays as a delay of the same
# beat instead: the nurse's bow becomes a pause, and the scene lives.
MOVE_MAX_PL = 154
MOVE_DELAY = 63              # MOVEMENT_ACTION_DELAY_8

# Nothing demotes any more: the draw itself clamps an anim group a cooked
# billboard cannot wear to standing (ov5_021EB1A0.c.patch), so a native
# sprite bows and gives while a cooked one stands through the beat.
MOVE_DEMOTE: set = set()


def _move_pairs() -> dict[int, int]:
    out: dict[int, int] = {}
    path = Path(__file__).resolve().parent.parent / "MOVEACT"
    if path.is_file():
        for line in path.read_text().splitlines():
            m = re.match(r"^mv\s+(\d+)\s+(\d+)\s", line)
            if m:
                out[int(m.group(1))] = int(m.group(2))
    return out


_MOVES = _move_pairs()


def port_movement(blk: bytes, player: bool = False) -> bytes:
    out = bytearray()
    for off in range(0, len(blk), MOVEMENT_RECORD):
        act, count = struct.unpack_from("<HH", blk, off)
        if act != MOVEMENT_END:
            act = _MOVES.get(act, act if act < MOVE_MAX_PL else MOVE_DELAY)
            if act in MOVE_DEMOTE and not player:
                act = MOVE_DELAY
        out += struct.pack("<HH", act, count)
    return bytes(out)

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


STORY_READ = {"CompareVarToValue", "CompareVarToVar", "CheckFlag",
              "CheckTrainerFlag"}

# THE SPECIAL VARIABLES ARE NOT THE STORY. Both games split the var space at
# 0x8000: below it the saved story, above it the engine's scratch slots --
# the same slots, at the same numbers, read by the same commands. A folded
# script may keep using them at runtime (an ApplyMovement whose object rides
# in 0x8007, a message picked through 0x8004), so their WRITES are emitted
# where this game has the same command, and the fold TRACKS the values it
# can see so a branch on one is a decision, not a zero. A special written by
# something the fold dropped is unknown and reads as zero, which is what
# every var read as before this existed.
VAR_SPECIAL = 0x8000

# dst-first var writes; all but SetOrCopyVar land on a real command here
# (its slot is Unused_02A there, so it is tracked and dropped).
VAR_WRITES = {"SetVar", "CopyVar", "AddVar", "SubVar", "SetOrCopyVar"}
VAR_WRITE_EMITS = {"SetVar", "CopyVar", "AddVar", "SubVar"}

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

# HeartGold's own commands a fold may WALK PAST, each read in that game's
# scrcmd sources before it earned its line. Two shapes and no third:
#
# ANSWERS, dropped the way a story read is folded: the command's whole effect
# is writing a runtime answer into a script variable, and this port's world
# answers every such question with zero already (`Compare` folds against 0).
# A visitor has no badges, no registered calls, an empty bag by these
# questions' lights -- which is the honest answer for a world whose story
# never ran. GetMenuChoice is the judgment call of the set: dropping it means
# a question a script asks is answered with its first choice, unasked.
ANSWERS = {
    "GetTrainerNum", "GetPlayerState", "GetTrcardStars", "GetPartyLeadAlive",
    "CheckBadge", "HasItem",
    "HasSpaceForItem", "GetWeekday", "GetPlayerFacing",
    "CheckRegisteredPhoneNumber", "GetItemPocket", "VermilionGymCanCheck",
    "GetPartyCount", "LoadPhoneDat",
    # Writes an object's movement type into a var and nothing else.
    "ScrCmd_574", "TrainerIsDoubleBattle", "GetPlayerCoords",
    # Field_GetTimeOfDay into a var; zero is morning, and the greeting the
    # morning line gets is as right as any for a clock this world reads
    # from the server.
    "ScrCmd_379",
    # Whether anything in the party carries Pokerus; the party is the
    # server's and the answer feeds one extra nurse line.
    "PartyHasPokerus",
}

# PRESENTATION, dropped the way a lone sound is: the command paints, poses or
# animates and changes nothing a later line reads. The avatar pose pair, the
# healing-machine and save-screen dressing, the touchscreen frame, the
# signpost box, a follower nudge, a hush of the music. Losing one costs the
# flourish and keeps the person.
PRESENTATION = {
    "SetAvatarBits", "UpdateAvatarState",
    "TouchscreenMenuHide", "TouchscreenMenuShow",
    "ShowSaveStats", "RestoreOverworld", "ScrCmd_436",
    "ScrCmd_599", "ScrCmd_609", "StopBGM", "FadeOutBGM",
    "ToggleFollowingPokemonMovement", "WaitFollowingPokemonMovement",
    "FollowingPokemonMovement", "MenuInit", "MenuItemAdd", "PlayCry",
    "EncounterMusic",
    # Reads a var and throws it away; the retail debugger's leftover.
    "DebugWatch",
}

# THE SIGNPOST FAMILY IS NOT A FLOURISH, and calling it one is why no sign in
# Johto or Kanto could be read: a signpost's window IS its content. Its five
# commands were on the list above until 2026-08-31, so every sign folded to
# the wait and the close with nothing ever drawn between them -- the player
# pressed A at a board and the game did nothing at all. They cross whole now:
# both games read the same operands into the same object, their four window
# styles are the same four, their five window commands are the same five
# (HeartGold's MAPSIGNCOMMAND_* against this game's SIGNPOST_CMD_*), and the
# var the input lands in is 0x800C in both.

# The control flow this folds through. Everything else is a straight command.
GOTO, GOTO_IF, CALL, CALL_IF, RETURN, END = (
    "GoTo", "GoToIf", "Call", "CallIf", "Return", "End")

# A call into the common script bank. The source game parks its shared
# routines -- the nurse, the mart, the movers every town borrows -- in one
# member and reaches them by id; this game does the same thing with the same
# opcode (CallCommonScript sits at CallStd's own slot, inside the confirmed
# 0..32 run). The port carries that member folded, so the call CROSSES: its id
# is rebased to where the package parks the bank, and the client's script
# loader routes the range back to it. `constants/std_script.h` says misc
# runs [2000, 2500); the porter passes how many entries actually exist.
CALL_STD = "CallStd"
STD_MISC_BASE = 2000
STD_PORT_BASE = 20000

# THE ONE QUESTION A FOLD MAY KEEP. HeartGold's GetMenuChoice IS the
# yes/no ask: its body shows the fixed two-button touch prompt
# (ov01_021F6ABC with 3, 3) and waits. There is no touch screen here, so
# it lowers to this game's own yes/no box, and the fold emits the one
# branch it cannot decide: the runtime compare, and a jump to the entry's
# return when the answer is no. The yes arm is the line the fold already
# walks (every folded question answers 0, and 0 is the yes button).
YESNO_MARK = "yesno-branch"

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
    r"^hg\s+(\d+)\s+(\d+|-)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s*$")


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
        hg = int(m.group(1))
        pl = None if m.group(2) == "-" else int(m.group(2))
        widths = [] if m.group(3) == "-" else [int(x) for x in m.group(3).split(",")]
        classes = [] if m.group(4) == "plain" else m.group(4).split(",")
        # Every row loads: the widths are what walking a script takes, and
        # the drop lists judge by NAME before any class is asked. Whether a
        # command may be EMITTED is decided in the fold -- a `foreign` class
        # or a `-` pairing refuses there, with the command named. A bare
        # `foreign` covers however many operands the widths say.
        if classes == ["foreign"] and len(widths) > 1:
            classes = ["foreign"] * len(widths)
        if len(widths) != len(classes) and classes:
            continue
        out[hg] = Command(hg, pl, classes, m.group(5), m.group(6), widths)
    return out


def entry_offsets(member: bytes) -> tuple[list[int], int]:
    """Where each script in a member starts, and where the table ends.

    An entry is an s32 relative to the word after itself, and the table is
    closed by the halfword the engine tests for. Both games read it this way.

    A MEMBER WITH NO TERMINATOR IS NOT A SCRIPT TABLE. The source's script
    archive holds other small records besides map scripts -- 468 of its 965
    members have no terminator at all, most of them eight or twelve bytes --
    and reading those as a table invents an entry per four bytes, each one
    pointing wherever the bytes happen to say. That was 1,369 of the 5,290
    "entries" a whole-archive audit counted and every one of them a ghost:
    measured 2026-09-01, no map of either ported region names one of those
    members, no member carrying a terminator ever produces an out-of-range
    entry, and the 28 members that produce an in-range one without a
    terminator produce it by accident. So a table that runs to the end
    unterminated is reported as what it is: no scripts.
    """
    out: list[int] = []
    p = 0
    while p + 4 <= len(member):
        if struct.unpack_from("<H", member, p)[0] == SCRIPT_TABLE_END:
            return out, p + 2
        off = struct.unpack_from("<i", member, p)[0]
        p += 4
        out.append(p + off)
    return [], len(member)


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

    def __init__(self, member: bytes, table: dict[int, Command],
                 std_span: int = 0):
        self.member = member
        self.table = table
        self.std_span = std_span
        self.vars: dict[int, int] = {}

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
                if cmd.hg_name == "CompareVarToValue":
                    cmp_result = _compare(self._var(ops[0]), ops[1])
                elif cmd.hg_name == "CompareVarToVar":
                    cmp_result = _compare(self._var(ops[0]), self._var(ops[1]))
                else:
                    cmp_result = 0
                pc = after
                continue
            if cmd.hg_name in STORY_WRITE:
                if cmd.hg_name in VAR_WRITES and ops[0] >= VAR_SPECIAL:
                    self._write(cmd.hg_name, ops)
                    if cmd.hg_name in VAR_WRITE_EMITS:
                        out.append((cmd, ops, None))
                pc = after
                continue
            # The machine beat crosses whole: both games' commands read one
            # ball-count var, and this game's spawns the tray animation --
            # balls, chime and all -- against whichever machine prop the
            # equivalence hook vouches for. The count comes from the
            # emitted party count right before it; on a machine the room
            # does not have, the task never starts and the script walks on.
            if cmd.hg_name == "PokeCenAnim":
                play = Command(-1, 571, ["value"], "PokeCenAnim",
                               "PlayPokecenterHealingAnimation", [2])
                out.append((play, [ops[0]], None))
                pc = after
                continue
            if cmd.hg_name == "PartyCountNotEgg":
                count = Command(-1, 375, ["value"], "PartyCountNotEgg",
                                "GetPartyCount", [2])
                out.append((count, [ops[0]], None))
                self.vars.pop(ops[0], None)
                pc = after
                continue
            if cmd.hg_name == "GetMenuChoice":
                ask = Command(-1, 62, ["value"], "GetMenuChoice",
                              "ShowYesNoMenu", [2])
                mark = Command(-1, -1, [], YESNO_MARK, "", [])
                out.append((ask, [ops[0]], None))
                out.append((mark, [ops[0]], None))
                self.vars.pop(ops[0], None)
                pc = after
                continue
            # The drop lists judge by name and outrank the pairing: a runtime
            # answer stays dropped even where both games have the command,
            # because the world this fold makes answers every question with
            # zero and an emitted read would disagree with a folded branch.
            # A special the dropped command mentioned is unknown from here.
            if cmd.hg_name in ANSWERS or cmd.hg_name in PRESENTATION:
                for v in ops:
                    if v >= VAR_SPECIAL:
                        self.vars.pop(v, None)
                pc = after
                continue
            if cmd.pl is None:
                return [], ("%s is HeartGold's own and not on a drop list"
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
            if cmd.hg_name == CALL_STD:
                sid = ops[0]
                if not (STD_MISC_BASE <= sid < STD_MISC_BASE + self.std_span):
                    return [], ("CallStd %d reaches a std bank this port "
                                "does not carry" % sid)
                out.append((cmd, [STD_PORT_BASE + (sid - STD_MISC_BASE)], None))
                pc = after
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
            # A `story` or `foreign` operand may still cross by VALUE: a
            # number at or above 0x8000 is a special var slot, the same slot
            # in both games, and the command reads or writes it at runtime.
            # Below that the number is a saved story's, and stays refused.
            for i, kind in enumerate(cmd.classes):
                if kind in ("story", "foreign"):
                    if ops[i] < VAR_SPECIAL:
                        return [], ("%s carries a number this port cannot "
                                    "name" % cmd.hg_name)
                    self.vars.pop(ops[i], None)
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
                    blocks.append((i, port_movement(blk, ops[0] == 255)))
            out.append((cmd, ops, blocks or None))
            pc = after
        return [], "longer than the %d-step cap" % STEP_CAP


    def _var(self, vid: int) -> int:
        if vid >= VAR_SPECIAL:
            return self.vars.get(vid, 0)
        return 0

    def _write(self, name: str, ops: list) -> None:
        dst, src_op = ops[0], ops[1]
        if name == "SetVar":
            self.vars[dst] = src_op & 0xFFFF
        elif name in ("CopyVar", "SetOrCopyVar"):
            if name == "SetOrCopyVar" and src_op < VAR_SPECIAL:
                self.vars[dst] = src_op & 0xFFFF
            elif src_op >= VAR_SPECIAL and src_op in self.vars:
                self.vars[dst] = self.vars[src_op]
            elif src_op < VAR_SPECIAL:
                self.vars[dst] = 0
            else:
                self.vars.pop(dst, None)
        elif name in ("AddVar", "SubVar"):
            if dst in self.vars and src_op < VAR_SPECIAL:
                delta = src_op if name == "AddVar" else -src_op
                self.vars[dst] = (self.vars[dst] + delta) & 0xFFFF
            else:
                self.vars.pop(dst, None)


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


# What a scene may end on with a message box up: the waits, the closes, the
# releases and the returns. The no-branch of a lowered question lands on the
# start of this suffix, and the open-box repair inserts just before it.
SAFE_TAIL = {"WaitButton", "CloseMsg", "HoldMsg", "ReleaseAll",
             "RestartCurrentScript", "End"}
MSG_PRINTS = {"NonNPCMsg", "NPCMsg", "NonNPCMsgVar", "NPCMsgVar", "ScrCmd_048"}


def _tail_start(trace: list) -> int:
    i = len(trace)
    while i > 0 and trace[i - 1][0].hg_name in SAFE_TAIL:
        i -= 1
    return i


def _close_open_box(trace: list, table: dict[int, Command],
                    common: bool = False,
                    open_calls: set | None = None) -> list:
    """A box nobody closes is a scene that ends mid-sentence and replays.

    HeartGold's marts print a greeting and hand the box to the mart UI to
    live under; with the mart refused, the fold's line ended with the text
    still up and no wait, and every press of A ran the whole scene again.
    Any trace whose line reaches its tail with a message open gets the
    close the 964 folded talkers always had: wait for the button, close.

    A COMMON entry is never repaired: its window is the CALLER's, and a
    close (or even a wait) on both sides double-frees or double-waits.
    Instead the caller is told which common calls end with the box open
    ([open_calls], entry indices), counts them as prints, and a trailing
    HoldMsg with no close behind it -- retail's hand-off to a mart UI
    this port refused -- becomes the wait-and-close it stood in for.
    """
    wait_cmd = table.get(50)
    close_cmd = table.get(53)
    if wait_cmd is None or close_cmd is None or common:
        return trace
    # A dangling HoldMsg first: retail holds the text for the mart UI to
    # live under, and with the mart refused the held box outlived the
    # scene and painted over the field. The last hold with no close
    # behind it becomes the wait-and-close it was standing in for.
    last_hold = None
    for i, (c, _o, _b) in enumerate(trace):
        if c.hg_name == "HoldMsg":
            last_hold = i
        elif c.hg_name == "CloseMsg":
            last_hold = None
    if last_hold is not None:
        trace = trace[:last_hold] + [(wait_cmd, [], None),
                                     (close_cmd, [], None)] \
            + trace[last_hold + 1:]
    open_ = False
    for c, ops, _b in trace:
        if c.hg_name in MSG_PRINTS:
            open_ = True
        elif c.pl == 20 and open_calls is not None \
                and (ops[0] - STD_PORT_BASE) in open_calls:
            open_ = True
        elif c.hg_name == "CloseMsg":
            open_ = False
    if not open_:
        return trace
    tail = _tail_start(trace)
    return trace[:tail] + [(wait_cmd, [], None), (close_cmd, [], None)] \
        + trace[tail:]


def _lower_yesno(trace: list, table: dict[int, Command]) -> list:
    """The runtime no-branch behind every kept question.

    A mark sits right after its ShowYesNoMenu. It becomes a compare of the
    answer against 1 and a jump to the first return (or the final End)
    behind it, so a no closes the box and ends the scene where a yes walks
    on down the line the fold chose.
    """
    if not any(c.hg_name == YESNO_MARK for c, _o, _b in trace):
        return trace
    cmp_cmd = next(c for c in table.values() if c.hg_name == "CompareVarToValue")
    br_cmd = next(c for c in table.values() if c.hg_name == "GoToIf")
    size = lambda c: 2 + sum(c.widths)
    out: list = []
    marks: list[tuple[int, int]] = []
    for c, ops, blocks in trace:
        if c.hg_name == YESNO_MARK:
            marks.append((len(out), ops[0]))
            out.append(None)
            out.append(None)
        else:
            out.append((c, ops, blocks))
    # Each mark's placeholder pair is a compare then a branch, so every
    # entry's byte offset is known before the jumps are written.
    offs: list[int] = []
    at = 0
    i = 0
    while i < len(out):
        offs.append(at)
        if out[i] is None:
            at += size(cmp_cmd)
            i += 1
            offs.append(at)
            at += size(br_cmd)
            i += 1
        else:
            at += size(out[i][0])
            i += 1
    # The no-branch lands where the scene lets go: the start of the trailing
    # waits, closes and releases, so a no still releases the field and still
    # closes the question's own box. An entry with no such tail ends at End.
    tail = len(out)
    while tail > 0 and out[tail - 1] is not None \
            and out[tail - 1][0].hg_name in SAFE_TAIL:
        tail -= 1
    for idx, var in marks:
        tgt = tail if tail > idx + 1 else len(out) - 1
        jump = offs[tgt] - (offs[idx + 1] + size(br_cmd))
        out[idx] = (cmp_cmd, [var, 1], None)
        # condition 1 is ==, sConditionTable in both games
        out[idx + 1] = (br_cmd, [1, jump & 0xFFFFFFFF], None)
    return out


def open_entries(traces: list) -> set:
    """Which folded entries end with a message box still open."""
    out: set = set()
    for i, tr in enumerate(traces):
        if not tr:
            continue
        open_ = False
        for c, _o, _b in tr:
            if c.hg_name in MSG_PRINTS:
                open_ = True
            elif c.hg_name in ("CloseMsg", "HoldMsg"):
                open_ = False
        if open_:
            out.add(i)
    return out


def convert(member: bytes, table: dict[int, Command],
            stats: dict, std_span: int = 0,
            common: bool = False,
            open_calls: set | None = None) -> tuple[bytes, list[bool], set]:
    """One map's scripts, folded: the member, which entries kept, and which
    end with their box open (a common bank's callers need to know)."""
    starts, _ = entry_offsets(member)
    traces: list[list | None] = []
    kept: list[bool] = []
    # A refused entry in the COMMON bank cannot be a bare End: its caller
    # waits for ReturnCommonScript, and an End that never returns is a
    # shopkeeper the player is stuck in front of forever.
    ret_cmd = table.get(21)
    end_cmd = table.get(2)
    for s in starts:
        trace, why = Fold(member, table, std_span).run(s)
        if why:
            if common and ret_cmd is not None and end_cmd is not None:
                traces.append([(ret_cmd, [], None), (end_cmd, [], None)])
            else:
                traces.append(None)
            kept.append(False)
            stats[why.split(" -- ")[0][:64]] = \
                stats.get(why.split(" -- ")[0][:64], 0) + 1
        else:
            traces.append(
                _lower_yesno(
                    _close_open_box(trace, table, common, open_calls), table))
            kept.append(True)
    return assemble(traces), kept, open_entries(traces)
