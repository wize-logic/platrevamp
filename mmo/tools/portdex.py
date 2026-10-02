#!/usr/bin/env python3
"""Fill the Pokedex entry for the species Black adds.

Run by tools/portspecies.py as part of the same fill; --check is its own door.

WHAT A DEX ENTRY IS MADE OF, and where each piece comes from. Six things are
indexed by the species and every one of them stops at 493 in this game:

    application/zukanlist/zkn_data/zukan_data.narc member 0   494 heights  -> 652
    application/zukanlist/zkn_data/zukan_data.narc member 1   494 weights  -> 652
    msgdata/pl_msg.narc bank 709    494 height strings   -> 652
    msgdata/pl_msg.narc bank 707    494 weight strings   -> 652
    msgdata/pl_msg.narc bank 711    494 categories       -> 652
    msgdata/pl_msg.narc bank 706    494 dex entries      -> 652
    application/zukanlist/zkn_data/zukan_data.narc member 11  the national list

They are written at the ENGINE's species id, not the wire's: 494 and 495 are
this game's own eggs and stay empty, and Victini and Snivy are appended past
Genesect at 650 and 651, which is where every other table this client patches
puts them (mmo/include/species_port.h).

THE NUMBERS ARE ON BLACK'S PERSONAL ENTRY, at offset 36 and 38 of the 60-byte
row, in this game's own units. Nothing about that was assumed: rebuilding all
493 species both games hold out of the cartridge and holding them against this
game's own two members agrees on 492 of 493. The one that differs is Giratina,
and it differs for a reason that is written down rather than waved at: this game
keeps the Origin forme in zukan_data.narc and the Altered forme in a second
archive it swaps in (Pokedex_SetupGiratina), and Gen 5 has one Giratina row.
The same species is the same single exception in the height and weight STRINGS
below, measured separately, which is what makes it a structural difference
rather than a bad read.

THE STRINGS ARE THE CARTRIDGE'S OWN, RESTYLED RATHER THAN RECOMPUTED. Black
writes 2'04" and 15.2 lbs.; this game writes the same values with typographic
quotes and left-padded with thin spaces to a fixed field. So nothing here
converts metres to feet: it takes Black's string and changes only the
presentation, and the proof is that doing the same to Black's 493 shared
strings reproduces this game's own, again 492 of 493 with Giratina the
exception. A conversion WAS tried first and no single constant reproduces all
493, so carrying the cartridge's own rendering is both the smaller change and
the more accurate one.

THE CATEGORY CROSSES UNTOUCHED. All 493 shared species are spelled identically
in both games, which is as clean an oracle as this project gets.

THE ENTRY TEXT IS RE-WRAPPED TO 240 PIXELS, which is not a number anybody chose:
RenderDexEntry centres the string when it is narrower than 240 and pins it to
x=8 otherwise, so 240 is the width the screen draws. Measured in the engine's
own FONT_SYSTEM glyph widths rather than in characters, all 156 appended entries
fit the three lines this game's box has; measured in characters 72 of them
appeared not to, which is what sent this to the font table.
This game's own entries never exceed 209 px, so a ported one can be wider than
any native one, and re-wrapping the natives at 209 does not reproduce them:
their line breaks are editorial rather than a fill, so nothing here tries to
imitate them.

WHAT GEN 5 DOES NOT HAVE, and this file will not invent: a FOOTPRINT. Black has
no footprint archive at all, so a ported species draws the engine's own blank
one (mods/platrevamp/src/platrevamp_pokedex.c). The size comparison arrays are the
same absence: Gen 5 has no such screen.
"""
import argparse
import struct
import sys
from pathlib import Path

MMO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(MMO / "tools"))

import gen5_tables  # noqa: E402
import portmoves  # noqa: E402  (the charmap and the apostrophe fold)
import portspecies  # noqa: E402  (the message bank reader and writer)

ZUKAN_NARC = "application/zukanlist/zkn_data/zukan_data.narc"
MESSAGE_NARC = "msgdata/pl_msg.narc"

ZUKAN_HEIGHT, ZUKAN_WEIGHT = 0, 1
# NUMSTATFILES + PDSI_NATIONAL in pokedex_sort.c: the order the dex screen walks,
# a plain u16 list of species. PokedexFromNARC takes its length from the member's
# own size, so growing the member is the whole of growing the list. The 46 sort
# and filter lists after it (alphabetical, heaviest, the letter groups, the
# types, the body shapes) are NOT grown: they are views the player opts into and
# a ported species is simply absent from them.
ZUKAN_NATIONAL = 11
NATIONAL_ROWS = 493

# The 46 sort and filter lists after it, NUMSTATFILES + the PDSI index. Every
# one is rebuilt whole rather than appended to, because a sorted list with rows
# stuck on the end is not a sorted list; the oracle is that rebuilding each from
# this game's own 493 reproduces the member it ships byte for byte.
SORT_ALPHABETICAL = 13
SORT_HEAVIEST, SORT_LIGHTEST = 14, 15
SORT_TALLEST, SORT_SMALLEST = 16, 17
SORT_LETTER_FIRST = 18
LETTER_GROUPS = ("ABC", "DEF", "GHI", "JKL", "MNO", "PQR", "STU", "VWX", "YZ")
SORT_TYPE_FIRST = 27
# The seventeen the search screen offers, in its own order. It has no button for
# the unused ??? this game numbers 9, so every type from Fire up is one higher on
# the engine's side than it is here. Same shift gen5_tables measured from the
# other direction.
TYPE_LISTS = 17
TYPE_MYSTERY = 9
SORT_SHAPE_FIRST = 44
SHAPE_LISTS = 14
# A ported species has no body shape anywhere. It is not in Black's personal
# entry (no byte in the 60 reproduces this game's own partition, swept), and Gen
# 5 keeps no shape table this fill can read. The owner's call, 2026-09-14: give
# them the engine's default, which for a value that does not exist is 0, the
# first bucket the search screen offers. It is a default and is marked as one
# rather than dressed up as a fact.
SHAPE_DEFAULT = 0
PERSONAL_TYPE1_AT, PERSONAL_TYPE2_AT = 6, 7

# The size comparison screen's eight arrays, one short per species: where to put
# the trainer and the animal and how big to draw each, for a male and a female
# trainer. Gen 5 has no such screen and nothing states these, and they are NOT
# computable: none of the eight is a pure function of the height, because they
# frame a particular sprite rather than scale a number.
#
# So a ported species BORROWS the row of the species this game already draws at
# the nearest height, ties going to the lower id. That is grounded in the one
# fact there is and it is a borrow, said so here and in mmo/data/TABLES. Leaving them
# at zero was the alternative and it is worse than wrong: scale 0 draws nothing,
# on a screen the player can now reach.
COMPARISON_FIRST, COMPARISON_LISTS = 3, 8

# TEXT_BANK_SPECIES_{WEIGHT,HEIGHT,CATEGORY} and the two version entries, in the
# engine's own generated/text_banks.h.
BANK_WEIGHT, BANK_HEIGHT, BANK_CATEGORY = 707, 709, 711
# TEXT_BANK_SPECIES_POKEDEX_ENTRY_EN, and it is the EN one rather than the
# Diamond and Pearl banks beside it because that is the one the screen reads:
# PokedexText_DexEntry sends the default language to it, and ValidLanguage sends
# any species past this game's own run there whatever the language is. Filling
# 698 and 699 as well would be writing bytes nothing opens.
BANK_ENTRY = 706

# Black's, in the archive gen5_tables reads its species and move text from. All
# four were found by sweeping it for a member holding about 650 entries and
# reading them; the category's 493/493 agreement with this game is what proves
# the species indexing for the rest.
TEXT_HEIGHT_BLACK = 245
TEXT_WEIGHT_BLACK = 268
TEXT_CATEGORY_BLACK = 260
# Black's own entry text. White's sits beside it at 236 and is not carried: one
# bank is read and one cartridge is what the player brought.
TEXT_ENTRY_BLACK = 235

BANK_ENTRIES = 494          # what each of the four banks holds before a fill
ZUKAN_ROWS = 494            # and each of the two arrays
FIRST_SHARED, LAST_SHARED = 1, 493

PERSONAL_HEIGHT_AT = 36
PERSONAL_WEIGHT_AT = 38

# This game's own fields, measured over its 493: a height string is seven
# characters wide and a weight string eleven, both right-aligned with thin
# spaces. Giratina is the one species whose row this game splits across two
# archives and Gen 5 does not, so it is the one disagreement every check here
# expects.
THIN = "\u2009"   # the thin space this game pads a height or weight with
HEIGHT_FIELD, WEIGHT_FIELD = 7, 11
GIRATINA = 487

# RenderDexEntry: `(stringWidth < 240) ? 128 - stringWidth / 2 : 8`.
ENTRY_WIDTH_PX = 240
ENTRY_LINES = 3

# Black writes an apostrophe and a double quote as ASCII; this game draws the
# typographic pair, and its charmap has no row for the ASCII ones.
QUOTE_FOLD = {"'": "\u2019", '"': "\u201d"}


def die(msg):
    sys.stdout.flush()
    sys.stderr.write("portdex: %s\n" % msg)
    raise SystemExit(1)


def engine_ids():
    """Every engine id this fill writes, against the species it reads on Black.

    494 and 495 are this game's eggs and get nothing; Victini and Snivy are
    Black's 494 and 495 and live at 650 and 651 in here.
    """
    for species in range(496, gen5_tables.LAST_GEN5_SPECIES + 1):
        yield species, species
    yield 650, 494
    yield 651, 495


def national_order():
    """The ported species in NATIONAL order, as engine ids.

    Not the order engine_ids walks. The list the dex screen reads is the order
    the screen shows, and Victini and Snivy are national 494 and 495: they come
    straight after this game's own 493 and before Tepig, even though the ids
    they carry in here are past Genesect.
    """
    return [650, 651] + list(range(496, gen5_tables.LAST_GEN5_SPECIES + 1))


def glyph_widths(engine):
    import json

    path = Path(engine) / "res" / "fonts" / "font_system.json"
    if not path.is_file():
        die("no %s; the entry box is measured in that font's own widths" % path)
    return json.loads(path.read_text())["glyphWidths"]


def restyle(text, field):
    """Black's height or weight string as this game writes the same value."""
    core = "".join(QUOTE_FOLD.get(c, c) for c in text.strip())
    if len(core) > field:
        return None
    return THIN * (field - len(core)) + core


def fold(text):
    return "".join(QUOTE_FOLD.get(c, c) for c in text)


def wrap_px(text, widths, encode, cap):
    """Greedy fill to a pixel width, in the engine's own glyph table."""
    def px(s):
        return sum(widths[encode[c]] for c in s)

    out, line = [], ""
    for word in text.split():
        candidate = word if not line else line + " " + word
        if px(candidate) > cap and line:
            out.append(line)
            line = word
        else:
            line = candidate
    if line:
        out.append(line)
    return out


def entry_text(raw, widths, encode):
    """One Gen 5 dex entry as this game's three lines, or None if it will not fit."""
    flat = fold(raw).replace(portmoves.GEN5_NEWLINE, " ")
    lines = wrap_px(flat, widths, encode, ENTRY_WIDTH_PX)
    if len(lines) > ENTRY_LINES:
        return None
    return "\n".join(lines)


def black_dex(rom):
    """Everything Black states about a dex entry, by ITS OWN species id."""
    count = gen5_tables.LAST_GEN5_SPECIES + 1
    personal = rom.narc_members(gen5_tables.PERSONAL_NARC)
    if len(personal) < count:
        die("that cartridge's personal archive holds %d rows and this fill needs %d"
            % (len(personal), count))
    heights = [0] * count
    weights = [0] * count
    for species in range(1, count):
        row = personal[species]
        heights[species] = struct.unpack_from("<H", row, PERSONAL_HEIGHT_AT)[0]
        weights[species] = struct.unpack_from("<H", row, PERSONAL_WEIGHT_AT)[0]
    return {
        "height": heights,
        "weight": weights,
        "height_str": gen5_tables.read_names(rom, TEXT_HEIGHT_BLACK, count,
                                             "height strings"),
        "weight_str": gen5_tables.read_names(rom, TEXT_WEIGHT_BLACK, count,
                                             "weight strings"),
        "category": gen5_tables.read_names(rom, TEXT_CATEGORY_BLACK, count,
                                           "species categories"),
        "entry": gen5_tables.read_names(rom, TEXT_ENTRY_BLACK, count,
                                       "the cartridge's dex entries"),
    }


def species_facts(black, plat, engine):
    """Name, height, weight and the two types of every species in the list, by
    ENGINE id: this game's own out of its own archives, the ported ones out of
    the cartridge. 494 and 495 are the eggs and are absent.

    The facts the 46 sort and filter lists are built from, and the reason they
    are gathered in one place: the lists are rebuilt WHOLE, so the 493 have to
    come out of exactly the rows that produced the members this game ships.
    """
    encode, decode = portmoves.charmap(engine)
    msg = plat.narc_members(MESSAGE_NARC)
    pers = plat.narc_members("poketool/personal/pl_personal.narc")
    heights, weights = plat_arrays(plat)
    seed, entries = portspecies.read_bank(msg[portspecies.SPECIES_NAME_BANK])
    names = [portmoves.decode_text(c, decode) for c in entries]

    zk = plat.narc_members(ZUKAN_NARC)
    shape = {}
    for index in range(SHAPE_LISTS):
        blob = zk[SORT_SHAPE_FIRST + index]
        for species in struct.unpack("<%dH" % (len(blob) // 2), blob):
            shape.setdefault(species, index)

    out = {}
    for species in range(FIRST_SHARED, LAST_SHARED + 1):
        out[species] = {
            "name": names[species],
            "height": heights[species],
            "weight": weights[species],
            "types": (pers[species][PERSONAL_TYPE1_AT], pers[species][PERSONAL_TYPE2_AT]),
            "shape": shape.get(species, SHAPE_DEFAULT),
        }

    g5names = gen5_tables.read_names(black, gen5_tables.TEXT_SPECIES_NAMES,
                                     gen5_tables.LAST_GEN5_SPECIES + 1,
                                     "species names")
    g5pers = black.narc_members(gen5_tables.PERSONAL_NARC)
    for engine_id, species in engine_ids():
        row = g5pers[species]
        out[engine_id] = {
            # UPPERCASED, because that is what the fill writes into the name
            # bank (portspecies encode_name) and the sort key has to be the name
            # the screen will actually draw. Black spells them Accelgor; this
            # game spells every species ACCELGOR.
            "name": g5names[species].upper(),
            "height": struct.unpack_from("<H", row, PERSONAL_HEIGHT_AT)[0],
            "weight": struct.unpack_from("<H", row, PERSONAL_WEIGHT_AT)[0],
            "types": (gen5_tables.server_type(row[PERSONAL_TYPE1_AT]),
                      gen5_tables.server_type(row[PERSONAL_TYPE2_AT])),
            "shape": SHAPE_DEFAULT,
        }
    return out


def national_number(engine_id):
    """The number this species is shown under, which is what every list orders
    by. It is the engine id for all but the two that had to move: Victini and
    Snivy are national 494 and 495 and carry 650 and 651 in here."""
    if engine_id == 650:
        return 494
    if engine_id == 651:
        return 495
    return engine_id


def engine_type_of(list_index):
    """The engine's type number for the search screen's nth type button."""
    return list_index if list_index < TYPE_MYSTERY else list_index + 1


def sort_lists(facts, ids):
    """The 46 lists over `ids`, as {member: [species, ...]}.

    Every rule here was measured against this game's own members rather than
    assumed: a name sort on the DECODED text (the hyphen in HO-OH sorts before a
    letter, which it does not in charcode order), a stat sort with ties broken by
    species number, the letter groups filtered then sorted alphabetically, the
    type lists and shape lists in species order.
    """
    def by_name(pool):
        return sorted(pool, key=lambda s: (facts[s]["name"].encode("utf-8"),
                                           national_number(s)))

    lists = {}
    lists[SORT_ALPHABETICAL] = by_name(ids)
    lists[SORT_HEAVIEST] = sorted(
        ids, key=lambda s: (-facts[s]["weight"], national_number(s)))
    lists[SORT_LIGHTEST] = sorted(
        ids, key=lambda s: (facts[s]["weight"], national_number(s)))
    lists[SORT_TALLEST] = sorted(
        ids, key=lambda s: (-facts[s]["height"], national_number(s)))
    lists[SORT_SMALLEST] = sorted(
        ids, key=lambda s: (facts[s]["height"], national_number(s)))
    for index, group in enumerate(LETTER_GROUPS):
        lists[SORT_LETTER_FIRST + index] = by_name(
            [s for s in ids if facts[s]["name"][:1] in group])
    for index in range(TYPE_LISTS):
        want = engine_type_of(index)
        lists[SORT_TYPE_FIRST + index] = sorted(
            [s for s in ids if want in facts[s]["types"]], key=national_number)
    for index in range(SHAPE_LISTS):
        lists[SORT_SHAPE_FIRST + index] = sorted(
            [s for s in ids if facts[s]["shape"] == index], key=national_number)
    return lists


def plat_arrays(plat):
    zk = plat.narc_members(ZUKAN_NARC)
    if len(zk) <= ZUKAN_WEIGHT:
        die("your Platinum's Pokedex data archive has no member %d" % ZUKAN_WEIGHT)
    out = []
    for member in (ZUKAN_HEIGHT, ZUKAN_WEIGHT):
        blob = zk[member]
        if len(blob) != ZUKAN_ROWS * 4:
            die("your Platinum's Pokedex member %d is %d bytes and this fill is "
                "built on %d" % (member, len(blob), ZUKAN_ROWS * 4))
        out.append(list(struct.unpack("<%di" % ZUKAN_ROWS, blob)))
    return out


def plat_banks(plat, decode):
    msg = plat.narc_members(MESSAGE_NARC)
    banks = {}
    for bank in (BANK_WEIGHT, BANK_HEIGHT, BANK_CATEGORY, BANK_ENTRY):
        seed, entries = portspecies.read_bank(msg[bank])
        if len(entries) != BANK_ENTRIES:
            die("your Platinum's bank %d holds %d entries and this fill is built "
                "on %d" % (bank, len(entries), BANK_ENTRIES))
        banks[bank] = (seed, entries,
                       [portmoves.decode_text(c, decode) for c in entries])
    return msg, banks


def check(black, plat, engine, black_rom=None):
    """Prove the reading on the range both games hold. Returns (failures, lines)."""
    failures, lines = [], []
    encode, decode = portmoves.charmap(engine)
    widths = glyph_widths(engine)
    heights, weights = plat_arrays(plat)
    msg, banks = plat_banks(plat, decode)

    # The writer, on this game's own banks, unchanged.
    for bank in sorted(banks):
        seed, entries, texts = banks[bank]
        again = [portmoves.encode_text(t, encode, "bank %d" % bank) for t in texts]
        if portspecies.write_bank(seed, again) != msg[bank]:
            failures.append("bank %d does not come back byte for byte through the "
                            "charmap" % bank)
    if not failures:
        lines.append("text: all four Pokedex banks decode and encode back byte for "
                     "byte through the engine's charmap")

    # The numbers, over every species both games hold.
    for what, mine, theirs in (("height", heights, black["height"]),
                               ("weight", weights, black["weight"])):
        off = [s for s in range(FIRST_SHARED, LAST_SHARED + 1) if mine[s] != theirs[s]]
        if off != [GIRATINA]:
            failures.append("%s disagrees on %d of the %d species both games hold "
                            "(%s), and the only one this fill expects is Giratina"
                            % (what, len(off), LAST_SHARED, off[:6]))
        else:
            lines.append("%s: %d of %d shared species agree with the cartridge's own "
                         "personal entry, the one exception being Giratina, whose "
                         "Origin forme this game keeps in a second archive"
                         % (what, LAST_SHARED - 1, LAST_SHARED))

    # The strings, restyled from the cartridge's own.
    for what, bank, field, source in (("height", BANK_HEIGHT, HEIGHT_FIELD, "height_str"),
                                      ("weight", BANK_WEIGHT, WEIGHT_FIELD, "weight_str")):
        texts = banks[bank][2]
        off = [s for s in range(FIRST_SHARED, LAST_SHARED + 1)
               if restyle(black[source][s], field) != texts[s]]
        if off != [GIRATINA]:
            failures.append("the %s string rebuilt from the cartridge differs on %d "
                            "shared species (%s), and the only one this fill expects "
                            "is Giratina" % (what, len(off), off[:6]))
        else:
            lines.append("%s string: restyling the cartridge's own reproduces %d of "
                         "%d, same single exception" % (what, LAST_SHARED - 1, LAST_SHARED))

    # The category, which crosses with no change at all.
    texts = banks[BANK_CATEGORY][2]
    off = [s for s in range(FIRST_SHARED, LAST_SHARED + 1)
           if black["category"][s] != texts[s]]
    if off:
        failures.append("the category differs on %d shared species (%s), so the two "
                        "numberings are not the same one" % (len(off), off[:6]))
    else:
        lines.append("category: all %d shared species are spelled identically in both "
                     "games" % LAST_SHARED)

    # What is about to be written, held to this game's fields and its box.
    unfit = 0
    for engine_id, species in engine_ids():
        for what, field, source in (("height", HEIGHT_FIELD, "height_str"),
                                    ("weight", WEIGHT_FIELD, "weight_str")):
            if restyle(black[source][species], field) is None:
                failures.append("species %d's %s string is wider than this game's "
                                "field: %r" % (engine_id, what, black[source][species]))
        if entry_text(black["entry"][species], widths, encode) is None:
            unfit += 1
        for text in (black["category"][species],
                     fold(black["entry"][species]).replace(portmoves.GEN5_NEWLINE, " ")):
            for char in text:
                if char not in encode:
                    failures.append("species %d uses %r, which the charmap has no row "
                                    "for" % (engine_id, char))
    if unfit:
        failures.append("%d appended dex entries do not fit %d lines of %d px"
                        % (unfit, ENTRY_LINES, ENTRY_WIDTH_PX))
    else:
        lines.append("entries: every one of the %d appended entries fits this game's "
                     "%d lines at the %d px its own renderer centres to"
                     % (sum(1 for _ in engine_ids()), ENTRY_LINES, ENTRY_WIDTH_PX))
    # THE SORT LISTS, held to the members this game ships. Every rule is rebuilt
    # from this game's OWN 493 and compared: a rule that no longer reproduces
    # them is a rule that would reorder a shipped list, which is worse than not
    # growing it. The ported species are then merged into the same rebuild.
    if black_rom is not None:
        zk = plat.narc_members(ZUKAN_NARC)
        facts = species_facts(black_rom, plat, engine)
        own = list(range(FIRST_SHARED, LAST_SHARED + 1))
        wrong = []
        for member, rows in sorted(sort_lists(facts, own).items()):
            shipped = list(struct.unpack("<%dH" % (len(zk[member]) // 2), zk[member]))
            if rows != shipped:
                wrong.append(member)
        if wrong:
            failures.append("%d of the sort lists do not rebuild from this game's "
                            "own species (members %s)" % (len(wrong), wrong[:6]))
        else:
            lines.append("sort lists: all 45 rebuild this game's own members from "
                         "its own names, heights, weights, types and shapes")

    return failures, lines


def fill(pkg, black, plat, engine, write, black_rom=None):
    encode, _decode = portmoves.charmap(engine)
    _, decode = portmoves.charmap(engine)
    widths = glyph_widths(engine)
    heights, weights = plat_arrays(plat)
    msg, banks = plat_banks(plat, decode)
    last = max(engine_id for engine_id, _ in engine_ids())

    # The two numeric arrays, grown to the last engine id and filled at it.
    grown = {}
    for member, mine, source in ((ZUKAN_HEIGHT, heights, "height"),
                                 (ZUKAN_WEIGHT, weights, "weight")):
        rows = list(mine) + [0] * (last + 1 - len(mine))
        for engine_id, species in engine_ids():
            rows[engine_id] = black[source][species]
        grown[member] = struct.pack("<%di" % len(rows), *rows)
        write(pkg, ZUKAN_NARC, member, grown[member])

    # And the order the screen walks, which is what makes the new species
    # reachable at all rather than merely recorded.
    zk = plat.narc_members(ZUKAN_NARC)
    national = list(struct.unpack("<%dH" % (len(zk[ZUKAN_NATIONAL]) // 2),
                                 zk[ZUKAN_NATIONAL]))
    if len(national) != NATIONAL_ROWS:
        die("your Platinum's national dex list holds %d entries and this fill is "
            "built on %d" % (len(national), NATIONAL_ROWS))
    national += national_order()
    write(pkg, ZUKAN_NARC, ZUKAN_NATIONAL,
          struct.pack("<%dH" % len(national), *national))

    # The size comparison rows, borrowed from the nearest height this game draws.
    zk_all = plat.narc_members(ZUKAN_NARC)
    nearest = {}
    for engine_id, species in engine_ids():
        want = black["height"][species]
        nearest[engine_id] = min(range(FIRST_SHARED, LAST_SHARED + 1),
                                 key=lambda s: (abs(heights[s] - want), s))
    for index in range(COMPARISON_LISTS):
        member = COMPARISON_FIRST + index
        rows = list(struct.unpack("<%dh" % (len(zk_all[member]) // 2),
                                  zk_all[member]))
        if len(rows) != ZUKAN_ROWS:
            die("your Platinum's comparison member %d holds %d rows and this "
                "fill is built on %d" % (member, len(rows), ZUKAN_ROWS))
        rows += [0] * (last + 1 - len(rows))
        for engine_id in nearest:
            rows[engine_id] = rows[nearest[engine_id]]
        write(pkg, ZUKAN_NARC, member,
              struct.pack("<%dh" % len(rows), *rows))

    # And the 45 sort and filter lists, rebuilt whole over every species in the
    # national list. Appending to a sorted list would not sort it, so these are
    # built from the facts rather than edited; `check` is what holds the rebuild
    # of this game's own 493 to the members it ships.
    if black_rom is None:
        die("the list rebuild needs the cartridge as well as what was read off it")
    facts = species_facts(black_rom, plat, engine)
    for member, rows in sorted(sort_lists(facts, national).items()):
        write(pkg, ZUKAN_NARC, member,
              struct.pack("<%dH" % len(rows), *rows))

    # The five banks, the same shape.
    blank = portmoves.encode_text("", encode, "an egg's dex entry")
    for bank, source, field in ((BANK_HEIGHT, "height_str", HEIGHT_FIELD),
                                (BANK_WEIGHT, "weight_str", WEIGHT_FIELD),
                                (BANK_CATEGORY, "category", None),
                                (BANK_ENTRY, "entry", None)):
        seed, entries, _texts = banks[bank]
        rows = list(entries) + [blank] * (last + 1 - len(entries))
        for engine_id, species in engine_ids():
            raw = black[source][species]
            if field is not None:
                text = restyle(raw, field)
            elif source == "category":
                text = raw
            else:
                text = entry_text(raw, widths, encode)
            if text is None:
                die("species %d does not fit bank %d; the check that says so should "
                    "have stopped this" % (engine_id, bank))
            rows[engine_id] = portmoves.encode_text(text, encode, "species %d" % engine_id)
        write(pkg, MESSAGE_NARC, bank, portspecies.write_bank(seed, rows))

    count = sum(1 for _ in engine_ids())
    return ["pokedex: %d heights, weights, categories and dex entries, two arrays "
            "and four banks of %d, a national list of %d, 8 borrowed size rows "
            "and 45 sort lists"
            % (count, last + 1, NATIONAL_ROWS + count)]


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true",
                    help="read both cartridges and print what the oracles say")
    ap.add_argument("--rom", help="a Black or White cartridge")
    ap.add_argument("--plat", help="your own Platinum cartridge")
    ap.add_argument("--engine", help="the pokeplatinum checkout")
    args = ap.parse_args(argv)
    if not args.check:
        die("this module is run by tools/portspecies.py; --check is its own door")
    if not args.rom or not args.plat:
        die("--check needs --rom <Black> and --plat <Platinum>")
    engine = gen5_tables.engine_dir(args.engine)
    black = gen5_tables.nitro_rom(Path(args.rom), engine)
    plat = gen5_tables.nitro_rom(Path(args.plat), engine)
    failures, lines = check(black_dex(black), plat, engine, black)
    for line in lines:
        print("  ok   %s" % line)
    for line in failures:
        print("  FAIL %s" % line)
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
