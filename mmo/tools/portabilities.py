#!/usr/bin/env python3
"""portabilities.py -- fill a package with the 41 abilities a Gen 5 cartridge adds.

The server's ability table reached Black's 164 on 2026-08-30 and the client
stopped at Bad Dreams, 123, because an ability id is an index into three message
banks and every one of them ends there:

    msgdata/pl_msg.narc member 610      124 entries -> 41 appended (names)
    msgdata/pl_msg.narc member 611      124 entries -> 41 appended (names, upper case)
    msgdata/pl_msg.narc member 612      124 entries -> 41 appended (descriptions)

Without this the ported species were carrying ability ids nothing could draw.
tools/portspecies.py has written a Gen 5 ability id into the personal entry it
synthesises since the species port landed, so every summary screen, box panel
and battle message that names one was reading past the end of a 124 entry bank
-- and the client's own display table said so out loud
(`mmo_display_ability_name`: "id has no name in the engine's 124 or the 31914
overlay"). Filling the banks is the whole of the fix on the ROM side; the
display table is grown out of the same cartridge by tools/gen5_tables.py.

WHAT THIS RESTS ON. The numbering is not assumed and the writer is not assumed.

  * GEN 5 APPENDED RATHER THAN RENUMBERING, and the 123 abilities both games
    name are the proof: every one of them is spelled identically in Black's
    name bank and in this game's, character for character. A shift of even one
    slot would break all 123 at once, so this is a stronger oracle than the
    handful of spot checks a table like this usually gets. gen5_tables.py holds
    the same range to the decomp's own constant names from the other side.
  * THE UPPER CASE BANK IS A RULE, and the rule is measured. This game keeps
    names twice, title case and upper, and over all 124 the upper bank is
    exactly the title one upper-cased. Black keeps the same pair, and the same
    holds over its 165. So the fill carries Black's own upper case bank and
    checks it against the rule rather than deriving one and hoping.
  * THE TEXT GOES THROUGH THE ENGINE'S OWN CHARMAP (tools/msgenc/charmap.txt),
    and the writer is proven by decoding this game's three banks and encoding
    them back byte for byte before a Gen 5 string is touched -- the same gate
    portmoves.py keeps over the move banks. The one character Gen 5 spells
    differently is the apostrophe, which this game writes typographically;
    portmoves.APOSTROPHE_FOLD is that fold and this shares it.
  * THE DESCRIPTION IS RE-WRAPPED to this game's box, two lines of 26, which is
    the widest and tallest of its own 124. Every one of the 41 fits; the count
    that does not is printed, and a description that cannot be wrapped at all
    stops the fill rather than being truncated into a lie.

This module is run by tools/portspecies.py as part of the one fill, because an
ability id and the species that carries it arrive together and a package holding
one without the other is not a package this tool wrote.
"""

import sys
from pathlib import Path

MMO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(MMO / "tools"))

import gen5_tables  # noqa: E402
import portmoves  # noqa: E402  (the charmap, the wrap and the apostrophe fold)
import portspecies  # noqa: E402  (the message bank reader and writer)

MESSAGE_NARC = "msgdata/pl_msg.narc"
# TEXT_BANK_ABILITY_NAMES, _UPPERCASE and _DESCRIPTIONS in the engine's own
# generated/text_banks.h.
BANK_NAMES, BANK_NAMES_UPPER, BANK_DESCRIPTIONS = 610, 611, 612
# Black's, in the same archive gen5_tables reads its species and move text from.
# 182 is beside gen5_tables.TEXT_ABILITY_NAMES; the other two were found by
# sweeping the archive for a member holding 165 entries and reading them.
TEXT_NAMES_BLACK = gen5_tables.TEXT_ABILITY_NAMES
TEXT_DESCRIPTIONS_BLACK = 183
TEXT_NAMES_UPPER_BLACK = 285

BANK_ENTRIES = 124
FIRST_SHARED, LAST_SHARED = 1, 123
FIRST_PORTED = 124
LAST_PORTED = gen5_tables.LAST_GEN5_ABILITY

# This game's own box, measured over its 124 descriptions: the longest line is 26
# characters and none of them needs a third line.
LINE_CHARS = 26
BOX_LINES = 2
# The longest name this game holds, so a Gen 5 one that would not fit in the
# space the summary screen gives it is refused rather than drawn over its border.
NAME_CHARS = 12


def die(msg):
    sys.stdout.flush()
    sys.stderr.write("portabilities: %s\n" % msg)
    raise SystemExit(1)


def black_abilities(rom):
    """Black's three ability banks, as lists indexed by ability id."""
    count = LAST_PORTED + 1
    return (gen5_tables.read_names(rom, TEXT_NAMES_BLACK, count, "ability names"),
            gen5_tables.read_names(rom, TEXT_NAMES_UPPER_BLACK, count,
                                   "ability names, upper case"),
            gen5_tables.read_names(rom, TEXT_DESCRIPTIONS_BLACK, count,
                                   "ability descriptions"))


def description(text):
    """A Gen 5 description as this game's two lines, or None if it will not fit."""
    lines = portmoves.wrap(text, LINE_CHARS)
    if len(lines) > BOX_LINES:
        return None
    return "\n".join(lines)


def check(black_names, black_uppers, black_descs, plat, engine):
    """Prove the numbering on the shared range and the writer on this game's own
    banks. Returns (failures, lines)."""
    failures, lines = [], []
    msg = plat.narc_members(MESSAGE_NARC)
    encode, decode = portmoves.charmap(engine)

    banks = {}
    for bank in (BANK_NAMES, BANK_NAMES_UPPER, BANK_DESCRIPTIONS):
        seed, entries = portspecies.read_bank(msg[bank])
        if len(entries) != BANK_ENTRIES:
            failures.append("bank %d holds %d entries and this fill is built on %d"
                            % (bank, len(entries), BANK_ENTRIES))
            continue
        again, texts = [], []
        broken = False
        for codes in entries:
            text = portmoves.decode_text(codes, decode)
            if text is None:
                failures.append("bank %d has a code the charmap has no character for" % bank)
                broken = True
                break
            texts.append(text)
            again.append(portmoves.encode_text(text, encode, "bank %d" % bank))
        if broken:
            continue
        if portspecies.write_bank(seed, again) != msg[bank]:
            failures.append("bank %d does not come back byte for byte through the charmap"
                            % bank)
        banks[bank] = texts
    if len(banks) != 3:
        return failures, lines
    lines.append("text: the three ability banks decode and encode back byte for byte "
                 "through the engine's charmap")

    # Gen 5 appended rather than renumbering. All 123 shared names witness it.
    agree = 0
    for a in range(FIRST_SHARED, LAST_SHARED + 1):
        if black_names[a] == banks[BANK_NAMES][a]:
            agree += 1
        else:
            failures.append("ability %d is %r on the cartridge and %r here, so the two "
                            "numberings are not the same one"
                            % (a, black_names[a], banks[BANK_NAMES][a]))
    lines.append("abilities: all %d ids both games name are spelled identically, which is "
                 "the whole of the claim that Gen 5 appended rather than renumbered" % agree)

    # The upper case bank is this game's own names upper-cased, and Black's is too.
    for a in range(FIRST_SHARED, LAST_SHARED + 1):
        if banks[BANK_NAMES][a].upper() != banks[BANK_NAMES_UPPER][a]:
            failures.append("ability %d's upper case name is %r and not %r, so the bank is "
                            "not the rule this fill carries"
                            % (a, banks[BANK_NAMES_UPPER][a], banks[BANK_NAMES][a].upper()))
    for a in range(FIRST_SHARED, LAST_PORTED + 1):
        if black_uppers[a] != black_names[a].upper():
            failures.append("the cartridge spells ability %d %r in upper case and not %r"
                            % (a, black_uppers[a], black_names[a].upper()))

    # What the fill is about to write, held to the box and to the charmap.
    unwrappable = 0
    for a in range(FIRST_PORTED, LAST_PORTED + 1):
        if len(black_names[a]) > NAME_CHARS:
            failures.append("ability %d is %r, longer than any name this game holds"
                            % (a, black_names[a]))
        if description(black_descs[a]) is None:
            unwrappable += 1
            failures.append("ability %d's description does not fit %d lines of %d: %r"
                            % (a, BOX_LINES, LINE_CHARS, black_descs[a]))
        flat = black_descs[a].replace(portmoves.GEN5_NEWLINE, " ")
        for char in black_names[a] + black_uppers[a] + flat:
            if portmoves.APOSTROPHE_FOLD.get(char, char) not in encode:
                failures.append("ability %d uses %r, which the charmap has no row for"
                                % (a, char))
    if not unwrappable:
        lines.append("abilities: every one of the %d appended names, upper case names and "
                     "descriptions goes through the charmap and fits this game's box"
                     % (LAST_PORTED + 1 - FIRST_PORTED))
    return failures, lines


def fill(pkg, black_names, black_uppers, black_descs, plat, engine, write):
    msg = plat.narc_members(MESSAGE_NARC)
    encode, _decode = portmoves.charmap(engine)
    for bank in (BANK_NAMES, BANK_NAMES_UPPER, BANK_DESCRIPTIONS):
        seed, entries = portspecies.read_bank(msg[bank])
        for a in range(FIRST_PORTED, LAST_PORTED + 1):
            if bank == BANK_NAMES:
                text = black_names[a]
            elif bank == BANK_NAMES_UPPER:
                text = black_uppers[a]
            else:
                text = description(black_descs[a])
                if text is None:
                    die("ability %d's description does not fit this game's box; the "
                        "check that says so should have stopped this" % a)
            entries.append(portmoves.encode_text(text, encode, "ability %d" % a))
        write(pkg, MESSAGE_NARC, bank, portspecies.write_bank(seed, entries))
    count = LAST_PORTED + 1 - FIRST_PORTED
    return ["abilities: %d names, upper case names and descriptions, three banks of %d"
            % (count, BANK_ENTRIES + count)]
