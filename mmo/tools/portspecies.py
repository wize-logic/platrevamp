#!/usr/bin/env python3
"""portspecies.py -- fill a package with the 156 species a Gen 5 cartridge adds.

The server's tables reached Black's 649 species on 2026-08-30 and the client
still stops at 493, because putting one of those ids into an engine `Pokemon` is
not one bound's worth of work: `Pokemon_InitWith` reads the personal archive for
it, the box screen reads the icon archive and the species name bank, the battle
screen reads the sprite archive, and the sound system reads the cry archive.
This fills all of them but the cry, and says what the cry does.

    poketool/personal/pl_personal.narc    508 members -> 156 appended at 508
    poketool/personal/wotbl.narc          508 members -> 156 appended at 508
    poketool/personal/evo.narc            508 members -> 156 appended at 508
    poketool/icongra/pl_poke_icon.narc    547 members -> 156 appended at 547
    msgdata/pl_msg.narc member 412        496 entries -> 156 appended at 496
    poketool/pokegra/pl_pokegra.narc     2964 members -> 936 appended at 2964
    poketool/pokegra/height.narc         1976 members -> 624 appended at 1976
  and, through tools/portmoves.py, the six a MOVE id indexes: the 16-byte table,
  three text banks, the animation scripts and the battle stubs, 468..559,
  and, through tools/portabilities.py, the three an ABILITY id indexes:

    msgdata/pl_msg.narc members 610, 611, 612    124 entries -> 41 appended at 124

The fill is ALL OF THEM OR NONE. Every one of those seven is read for a species
the client is asked to draw, so a package holding some of them is a package this
tool did not write. The client asks one archive's live count to decide whether
the data fill happened at all, and holds the two sprite archives to each other.

WHAT EACH ONE RESTS ON. Nothing here is a copy of bytes whose meaning was
assumed; each of the three has an oracle over the range both games share, and
the fill refuses whole if any of them does not come out the way it was measured.

  * PERSONAL DATA IS SYNTHESISED, NOT COPIED. Gen 5's entry is 60 bytes and Gen
    4's `SpeciesData` is 44, and the fields moved. So this builds a Gen 4 entry
    out of a Gen 5 one and checks it by building all 493 shared species and
    comparing them against this game's OWN archive, byte for byte. Every field
    that means the same thing in both comes out identical; the ones that differ
    are named below and are differences of meaning or of generation, not of
    decode.
  * THE ICONS ARE COPIED, one header byte aside. mmo/POKE_ICONS is the table and
    tools/porticons.py is what proves it; this reads both rather than repeating
    the measurement.
  * THE NAME BANK IS REWRITTEN, so the writer is checked by rewriting the bank
    UNCHANGED first and insisting on the same 12,180 bytes. The letter map is
    not assumed either: it is read off the 494 names the bank already holds
    against the decomp's own spelling of them, and a Gen 5 name using a
    character no shared name does is refused rather than guessed.
  * THE EVOLUTIONS ARE CARRIED, and the oracle is the archive itself: all 493
    shared species are rebuilt out of the cartridge and held against this game's
    own evo.narc, where 492 come back byte for byte. The one that does not is
    Feebas, whose Prism Scale trade Gen 5 added. Two rows are dropped by name --
    Karrablast's and Shelmet's trade for each other is Gen 5's own method, which
    this game has no number and no mechanic for.

  * THE BATTLE SPRITE IS ASSEMBLED, by tools/portsprites.py: Black draws a
    species out of cells and animation banks every frame, and this game reads
    one 160x80 sheet, so the picture is assembled once, here, into that sheet
    -- the still and one step of the animation -- with the byte that seats it.
    The writer is proven on every sheet this game ships before one is written.
    Pictures wider or taller than 80 are scaled to fit and every one is listed.

WHAT THE FILL DOES NOT REACH:

  * A FEMALE PICTURE. Black keeps those in separate blocks this fill does not
    address yet, so both gender slots hold the default picture.
  * THE CRY. `Sound_PlayPokemonCryEx` already clamps a species past its own last
    to Bulbasaur's cry. That is a substitution and it is the engine's, not ours;
    it is safe, it is wrong, and it is cheaper to leave visible than to silence.

WHERE THE FIELDS COME FROM, and what Gen 5 means differently:

    carried    base stats, both types, catch rate, EV yields, gender ratio,
               hatch cycles, base friendship, growth rate, both egg groups,
               both abilities, body colour and the sprite flip. All of these
               reproduce this game's own archive exactly over the shared 493.
    narrowed   base experience. Gen 5 keeps a u16 and Gen 4 a u8, and 21 of the
               ported species are past 255. The client's copy is clamped and
               says so; the SERVER holds the true number and is what pays a
               battle out, so nothing a player sees is decided by this byte.
    folded     held items. Gen 5 has three slots and Gen 4 two; the 50% and 5%
               ones cross and a species with only a 1% item keeps it as its
               rare one. mmo/tools/gen5_tables.py carries the same fold.
    dropped    the Great Marsh flee rate, which is a different quantity in Gen
               5, and the TM and HM flags, because Gen 5's TM list is not this
               game's. Both are written as zero rather than as a number that
               would mean something else here. Gen 5 keeps its flags at bytes
               0x28..0x34, 13 bytes for 104 bits -- located on 2026-09-06 by
               correlating every bit of Black's entry against this game's known
               TM columns over the 493 shared species, 64 of the 100 exact. That
               places them and does not carry them: the list was renumbered, so
               a bit has to be matched by the MOVE it teaches, and Black's TM
               item -> move table (a/0/2/4, 627 members of 36 bytes) has not
               been read. mmo/TABLES holds the rest of that note.

    portspecies.py --rom PATH [--engine DIR] [--host-rom PATH]
                   [--package DIR] [--check]

--check    read and verify everything, write nothing.
--package  the package directory to fill (default mmo/mods/imports).
--header   write the client's copy of the appended bases and nothing else. Needs
           no cartridge: the bases are this file's own constants and the icon
           palettes are mmo/POKE_ICONS. It lives here rather than in a generator
           of its own so that the numbers the fill writes at and the numbers the
           client reads at cannot become two numbers.
"""

import argparse
import struct
import sys
from pathlib import Path

MMO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(MMO / "tools"))

import gen5_tables  # noqa: E402  (same directory: it owns the cartridge's own tables)
import porticons  # noqa: E402  (and it owns the icon half)
import portsprites  # noqa: E402  (and it owns the icon half)
import portmoves  # noqa: E402  (the 92 moves: table, text, animation, stub)
import portabilities  # noqa: E402  (and the 41 abilities they and the species name)

PERSONAL_NARC = "poketool/personal/pl_personal.narc"
PERSONAL_NARC_BLACK = gen5_tables.PERSONAL_NARC

# The learnset archive pokemon.c indexes by species carries nothing a ported
# species needs -- the server owns a monster's moveset and platrevamp_seat_build_mon
# overwrites the moves the engine would have chosen -- but it is READ on every
# seat, so an id past its end is a read off the end rather than a missing
# feature. It is filled with an empty learnset, which is the true answer as well
# as the safe one.
#
# A Gen 5 learnset could not be carried even if it were wanted: this game packs a
# learnset entry as `u16 move : 9; u16 level : 7`, and nine bits stop at move 511
# where Black's table reaches 559.
LEARNSET_NARC = "poketool/personal/wotbl.narc"
EMPTY_LEARNSET = b"\xff\xff\xff\xff"

# THE EVOLUTION ARCHIVE IS CARRIED, since 2026-09-06. It used to be filled empty
# beside the learnset and for the same stated reason, and that reason was wrong:
# the server does NOT own whether a monster evolves. Nothing on the server ever
# sends the evolution prompt -- EvolutionPromptPacket has a codec and no sender --
# because the CLIENT runs the game's own evolution screen off this archive and
# the server only holds the report against its table afterwards
# (LocalScriptService.evolvedDexId -> EvolutionRegistry.isReachable). So an empty
# member here was not "the true answer", it was a Gen 5 monster that levels up
# forever and never evolves, with a server standing ready to accept a report that
# could not arrive.
#
# The format is the same shape in both games -- seven rows of u16 method, u16
# parameter, u16 target -- and the method numbers agree below Gen 5's inserted
# trade-for-a-species, which gen5_tables.server_method maps. The oracle is the
# whole shared range rebuilt from the cartridge and held against this game's own
# archive: see check_evolutions.
EVOLUTION_NARC = "poketool/personal/evo.narc"
EVOLUTION_NARC_BLACK = gen5_tables.EVOLUTION_NARC
# `MAX_EVOLUTIONS` and `sizeof(SpeciesEvolution)` in the engine's own
# include/struct_defs/species.h. Gen 5 stores the same seven rows in 42 bytes and
# this game pads the member to 44; the two spare bytes are zero in every one of
# this game's 508, which the rebuild below proves rather than assumes.
EVOLUTION_ROWS = 7
EVOLUTION_ROW_SIZE = 6
G4_EVO_SIZE = 44
ICON_NARC = porticons.ICON_NARC_PLATINUM
MESSAGE_NARC = "msgdata/pl_msg.narc"

# TEXT_BANK_SPECIES_NAME in the engine's own generated/text_banks.h. One of the
# thirty-nine banks the ROM build assembles out of other resources, so it exists
# in the built image and in no source tree; mmo/tools/gen_idmap_text.py says the
# same thing from the other side.
SPECIES_NAME_BANK = 412
# The bank beside it: the same names with an English article and a formatting
# tag round them ("a BULBASAUR", "an EKANS"), one entry a species, read by the
# script commands that name a species by id. Grown from the grown name bank.
ARTICLES_BANK = 413

# What each archive holds before a fill, and so where the appended run starts.
# Checked against the images rather than trusted: an archive that grew would put
# every appended member one place out.
# All three species archives hold the same 508, so one appended base serves them.
PERSONAL_MEMBERS = 508
ICON_MEMBERS = porticons.PLATINUM_ICON_MEMBERS
NAME_ENTRIES = 496

# Gen 5's personal entry, by the offsets tools/gen5_tables.py proved.
G5_TYPE1, G5_TYPE2 = 6, 7
G5_CATCH = 8
G5_EV = 10
G5_ITEM1, G5_ITEM2, G5_ITEM3 = 12, 14, 16
G5_GENDER, G5_HATCH, G5_FRIEND, G5_RATE = 18, 19, 20, 21
G5_EGG1, G5_EGG2 = 22, 23
G5_ABILITY1, G5_ABILITY2 = 24, 25
G5_COLOR = 33
G5_BASE_EXP = 34
G5_FLIP_BIT = 0x40
G5_COLOR_MASK = 0x3F

# Gen 4's SpeciesData, from include/struct_defs/species.h. 44 bytes, and the
# colour byte carries the flip in bit 7 where Gen 5 carries it in bit 6.
G4_SIZE = 44
G4_FLIP_BIT = 0x80

# The EV yield word is six two-bit fields and nothing else. Gen 5 sets a bit
# above them on two species (Diglett and Dugtrio); it is not an EV yield and is
# masked off rather than carried into a field Gen 4 does not have.
EV_MASK = 0x0FFF

MAX_G4_BASE_EXP = 255

LAST_GEN4_SPECIES = porticons.LAST_GEN4_SPECIES
LAST_GEN5_SPECIES = porticons.LAST_GEN5_SPECIES

# The Gen 4 message file's two keys, both the game's own.
MSG_TABLE_KEY = 0x2FD
MSG_STRING_KEY = 0x91BD3
MSG_STRING_STEP = 0x493D
MSG_TERMINATOR = 0xFFFF

# The bytes this fill does not carry, so comparing them would only be checking
# that a constant is a constant. 0x18 is the Great Marsh flee rate and 0x1C..0x2B
# are the TM and HM flags; both are written as zero, and the header says why.
DROPPED = {0x18} | set(range(0x1C, G4_SIZE))

# Of what IS carried, the bytes Gen 5 changed the value of, with how many of the
# 493 shared species differ there. A count that moves is a decode that drifted
# rather than one more generation difference, so these are exact and a gap that
# closes fails here until it is written down as closed.
EXPECTED_DIFFS = {
    0x09: 477,  # base experience, rebalanced across almost the whole dex
    0x0C: 5, 0x0D: 1, 0x0E: 8, 0x0F: 5,  # held items Gen 5 changed
}


def die(msg):
    sys.stdout.flush()
    sys.stderr.write("portspecies: %s\n" % msg)
    raise SystemExit(1)


# ------------------------------------------------------------------- personal

def synthesise(gen5):
    """One Gen 4 SpeciesData, built from a Gen 5 personal entry."""
    out = bytearray(G4_SIZE)
    out[0:6] = gen5[0:6]
    out[6] = gen5_tables.server_type(gen5[G5_TYPE1])
    out[7] = gen5_tables.server_type(gen5[G5_TYPE2])
    out[8] = gen5[G5_CATCH]
    out[9] = min(struct.unpack_from("<H", gen5, G5_BASE_EXP)[0], MAX_G4_BASE_EXP)
    struct.pack_into("<H", out, 10, struct.unpack_from("<H", gen5, G5_EV)[0] & EV_MASK)
    struct.pack_into("<H", out, 12, struct.unpack_from("<H", gen5, G5_ITEM1)[0])
    rare = (struct.unpack_from("<H", gen5, G5_ITEM2)[0]
            or struct.unpack_from("<H", gen5, G5_ITEM3)[0])
    struct.pack_into("<H", out, 14, rare)
    out[16] = gen5[G5_GENDER]
    out[17] = gen5[G5_HATCH]
    out[18] = gen5[G5_FRIEND]
    out[19] = gen5[G5_RATE]
    out[20] = gen5[G5_EGG1]
    out[21] = gen5[G5_EGG2]
    out[22] = gen5[G5_ABILITY1]
    out[23] = gen5[G5_ABILITY2]
    # 0x18 flee rate and 0x1C..0x2B the TM masks stay zero; see the header.
    out[25] = (gen5[G5_COLOR] & G5_COLOR_MASK) | (
        G4_FLIP_BIT if gen5[G5_COLOR] & G5_FLIP_BIT else 0)
    return bytes(out)


def check_personal(gen5, gen4):
    """Build every shared species and hold it against this game's own archive."""
    seen = {}
    failures = []
    for species in range(1, LAST_GEN4_SPECIES + 1):
        if species >= len(gen5) or species >= len(gen4):
            failures.append("species %d is past one of the personal archives" % species)
            continue
        mine, theirs = synthesise(gen5[species]), gen4[species]
        if len(theirs) != G4_SIZE:
            failures.append("species %d is %d bytes in this game's archive, not %d"
                            % (species, len(theirs), G4_SIZE))
            continue
        for i in range(G4_SIZE):
            if i in DROPPED:
                continue
            if mine[i] != theirs[i]:
                seen[i] = seen.get(i, 0) + 1
    for offset, count in sorted(seen.items()):
        want = EXPECTED_DIFFS.get(offset)
        if want is None:
            failures.append("byte 0x%02x of the personal entry differs on %d species and "
                            "nothing says it should" % (offset, count))
        elif want != count:
            failures.append("byte 0x%02x differs on %d species and %d were measured"
                            % (offset, count, want))
    for offset in EXPECTED_DIFFS:
        if offset not in seen:
            failures.append("byte 0x%02x was measured as differing and no longer does; "
                            "a gap that closes has to be written down as closed" % offset)
    return failures


# ---------------------------------------------------------------- evolutions

def engine_species(species):
    """A wire species as the ENGINE numbers it.

    Two of the ids a fill appends are spent here already: SPECIES_EGG is 494 and
    SPECIES_BAD_EGG is 495, where Black puts Victini and Snivy, so inside the
    engine those two live past Genesect. An evolution TARGET is written straight
    into MON_DATA_SPECIES, so it has to be the engine's number and not the
    wire's. mmo/include/species_port.h is the other half of this and the two
    constants below are its.
    """
    if species == LAST_GEN4_SPECIES + 1:      # MMO_PORTED_EGG_ID
        return 650                            # MMO_PORTED_VICTINI_ENGINE_ID
    if species == LAST_GEN4_SPECIES + 2:      # MMO_PORTED_BAD_EGG_ID
        return 651                            # MMO_PORTED_SNIVY_ENGINE_ID
    return species


def evolution_member(gen5):
    """One Gen 4 evolution member, built from a Gen 5 one.

    Rows keep their order and their parameter. The method is Gen 5's mapped back
    through the trade-for-a-species it inserted at 7; a row whose method has no
    Gen 4 number is DROPPED rather than bent onto one that would fire on the
    wrong thing, which is Karrablast and Shelmet and nothing else. The parameter
    needs no translation: it is a level, or an item id, and the shared range
    witnesses that Gen 5 numbers both the way this game does (see the evolution
    parameter check in gen5_tables.py).
    """
    out = bytearray(G4_EVO_SIZE)
    written = 0
    for i in range(EVOLUTION_ROWS):
        method, param, target = struct.unpack_from("<HHH", gen5, i * EVOLUTION_ROW_SIZE)
        if not method:
            continue
        mapped = gen5_tables.server_method(method)
        if mapped is None:
            continue
        struct.pack_into("<HHH", out, written * EVOLUTION_ROW_SIZE,
                         mapped, param, engine_species(target))
        written += 1
    return bytes(out)


def check_evolutions(gen5, gen4):
    """Rebuild every shared species' evolutions and hold them against this game's.

    This is the whole oracle for the method mapping, the row order and the two
    spare bytes at once: 492 of the 493 come back byte for byte. The one that
    does not is Feebas, which Gen 5 gave a second way to become Milotic (the
    Prism Scale trade) -- a row Gen 5 added and not a row this decodes wrongly,
    and the same species gen5_tables.py already has written down for the same
    reason. Anything else differing means the mapping moved.
    """
    failures = []
    changed = []
    for species in range(1, LAST_GEN4_SPECIES + 1):
        if species >= len(gen5) or species >= len(gen4):
            failures.append("species %d is past one of the evolution archives" % species)
            continue
        theirs = bytes(gen4[species])
        if len(theirs) != G4_EVO_SIZE:
            failures.append("species %d is %d bytes in this game's evolution archive, "
                            "not %d" % (species, len(theirs), G4_EVO_SIZE))
            continue
        if evolution_member(gen5[species]) != theirs:
            changed.append(species)
    want = sorted(EVOLUTION_ROWS_ADDED)
    if changed != want:
        failures.append("the shared range rebuilds every evolution member but %s, and "
                        "%s were measured" % (changed or "none", want))
    return failures


# The shared species whose evolutions Gen 5 CHANGED, so their members cannot come
# back byte for byte and their disagreement is the measurement rather than a
# fault. Feebas gained the Prism Scale trade beside its beauty evolution; nothing
# else in the 493 moved. gen5_tables.EVOLUTION_ROWS_CHANGED names the same one by
# its decomp constant, and these two have to stay in step.
EVOLUTION_ROWS_ADDED = {349}


# ----------------------------------------------------------------- name bank

def read_bank(blob):
    """The Gen 4 message file: an XORed entry table and per-entry XORed text."""
    count, seed = struct.unpack_from("<HH", blob, 0)
    key = (MSG_TABLE_KEY * seed) & 0xFFFF
    out = []
    for i in range(count):
        pair = (key * (i + 1)) & 0xFFFF
        mask = pair | (pair << 16)
        offset, length = struct.unpack_from("<II", blob, 4 + i * 8)
        offset ^= mask
        length ^= mask
        if offset + length * 2 > len(blob):
            die("message %d of the species name bank runs past its end" % i)
        text = struct.unpack_from("<%dH" % length, blob, offset)
        char_key = (MSG_STRING_KEY * (i + 1)) & 0xFFFF
        chars = []
        for char in text:
            chars.append(char ^ char_key)
            char_key = (char_key + MSG_STRING_STEP) & 0xFFFF
        out.append(chars)
    return seed, out


def write_bank(seed, messages):
    """The same file back. Checked by rewriting one unchanged, byte for byte."""
    out = bytearray(4 + len(messages) * 8)
    struct.pack_into("<HH", out, 0, len(messages), seed)
    key = (MSG_TABLE_KEY * seed) & 0xFFFF
    for i, chars in enumerate(messages):
        pair = (key * (i + 1)) & 0xFFFF
        mask = pair | (pair << 16)
        struct.pack_into("<II", out, 4 + i * 8, len(out) ^ mask, len(chars) ^ mask)
        char_key = (MSG_STRING_KEY * (i + 1)) & 0xFFFF
        for char in chars:
            out += struct.pack("<H", char ^ char_key)
            char_key = (char_key + MSG_STRING_STEP) & 0xFFFF
    return bytes(out)


def letter_map(messages, decomp_names):
    """character -> charcode, read off the names the bank already holds.

    Not a charmap this file carries: every letter is witnessed by a species both
    games name, so a Gen 5 name using a character no shared name uses is refused
    rather than encoded as something the engine would draw as another letter.
    """
    table = {}
    for species, name in sorted(decomp_names.items()):
        if species >= len(messages):
            continue
        chars = messages[species]
        if not chars or chars[-1] != MSG_TERMINATOR:
            die("message %d of the species name bank has no terminator" % species)
        body = chars[:-1]
        if len(body) != len(name):
            die("species %d is %r in the decomp and %d characters in the bank"
                % (species, name, len(body)))
        for letter, code in zip(name, body):
            if table.setdefault(letter, code) != code:
                die("%r is charcode %d in one name and %d in another"
                    % (letter, table[letter], code))
    return table


def encode_name(name, table):
    chars = []
    for letter in name:
        code = table.get(letter)
        if code is None:
            die("%r in %r is a character no shared species name uses, so this "
                "cannot say what the engine would draw for it" % (letter, name))
        chars.append(code)
    chars.append(MSG_TERMINATOR)
    return chars


# --------------------------------------------------------------------- fill

def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--rom", help="a Black or White NDS image")
    ap.add_argument("--header", action="store_true",
                    help="write mmo/src/species_port.gen.h and stop")
    ap.add_argument("--engine", help="the pokeplatinum checkout to verify against")
    ap.add_argument("--host-rom", help="the built Platinum image")
    ap.add_argument("--package", help="the package to fill (default mmo/mods/imports)")
    ap.add_argument("--out", help="where --header writes (default mmo/src/species_port.gen.h)")
    ap.add_argument("--check", action="store_true", help="verify only, write nothing")
    args = ap.parse_args(argv)

    if args.header:
        out = Path(args.out) if args.out else MMO / "src" / "species_port.gen.h"
        out.write_text(render_header(read_icon_table()))
        print("portspecies: wrote %s" % out)
        return 0
    if not args.rom:
        die("need --rom (a Gen 5 NDS image), or --header to write the client's copy")

    engine = porticons.engine_dir(args.engine)
    modport = porticons.load_modport(engine)
    rom = modport.NitroRom(Path(args.rom))
    host = Path(args.host_rom) if args.host_rom else engine / "build/rom/pokeplatinum.us.nds"
    if not host.is_file():
        die("no built Platinum image at %s; pass --host-rom" % host)
    plat = modport.NitroRom(host)
    print("portspecies: %s %s into %s %s" % (rom.code, rom.title, plat.code, plat.title))

    gen5 = rom.narc_members(PERSONAL_NARC_BLACK)
    gen4 = plat.narc_members(PERSONAL_NARC)
    learnsets = plat.narc_members(LEARNSET_NARC)
    evolutions = plat.narc_members(EVOLUTION_NARC)
    black_evolutions = rom.narc_members(EVOLUTION_NARC_BLACK)
    black_icons = rom.narc_members(porticons.ICON_NARC_BLACK)
    plat_icons = plat.narc_members(ICON_NARC)
    messages_narc = plat.narc_members(MESSAGE_NARC)
    black_sprites = rom.narc_members(portsprites.SPRITE_NARC_BLACK)
    move_rows, move_names, move_descs = portmoves.black_moves(rom)
    ability_names, ability_uppers, ability_descs = portabilities.black_abilities(rom)
    anims = portmoves.read_anims(MMO / "MOVE_ANIMS")
    plat_pokegra = plat.narc_members(portsprites.POKEGRA_NARC)
    plat_height = plat.narc_members(portsprites.HEIGHT_NARC)

    for path, got, want in ((PERSONAL_NARC, len(gen4), PERSONAL_MEMBERS),
                            (LEARNSET_NARC, len(learnsets), PERSONAL_MEMBERS),
                            (EVOLUTION_NARC, len(evolutions), PERSONAL_MEMBERS),
                            (ICON_NARC, len(plat_icons), ICON_MEMBERS)):
        if got != want:
            die("%s holds %d members and this fill is built on %d; every appended "
                "member would be in the wrong place" % (path, got, want))

    failures = check_personal(gen5, gen4)
    print("  personal: every shared species rebuilds this game's own entry, bar "
          "%d fields Gen 5 changed and %d this fill drops"
          % (len(EXPECTED_DIFFS), len(DROPPED)))

    failures += check_evolutions(black_evolutions, evolutions)
    print("  evolutions: %d of %d shared species rebuild this game's own member byte "
          "for byte; the rest are the rows Gen 5 added"
          % (LAST_GEN4_SPECIES - len(EVOLUTION_ROWS_ADDED), LAST_GEN4_SPECIES))

    sprite_failures, sprite_lines = portsprites.check(black_sprites, plat_pokegra, plat_height)
    failures += sprite_failures
    for line in sprite_lines:
        print("  " + line)
    move_failures, move_lines = portmoves.check(move_rows, move_names, move_descs, plat, engine, anims)
    failures += move_failures
    for line in move_lines:
        print("  " + line)
    ability_failures, ability_lines = portabilities.check(
        ability_names, ability_uppers, ability_descs, plat, engine)
    failures += ability_failures
    for line in ability_lines:
        print("  " + line)

    seed, messages = read_bank(messages_narc[SPECIES_NAME_BANK])
    if len(messages) != NAME_ENTRIES:
        failures.append("the species name bank holds %d entries and this fill is "
                        "built on %d" % (len(messages), NAME_ENTRIES))
    if write_bank(seed, messages) != messages_narc[SPECIES_NAME_BANK]:
        failures.append("rewriting the species name bank unchanged does not give the "
                        "same bytes, so this cannot be trusted to write a longer one")
    else:
        print("  names: the bank rewrites unchanged, byte for byte (%d entries)"
              % len(messages))

    icon_rows = read_icon_table()
    names = gen5_tables.read_names(rom, gen5_tables.TEXT_SPECIES_NAMES,
                                   LAST_GEN5_SPECIES + 1, "species names")
    decomp = decomp_species_names(engine)
    table = letter_map(messages, decomp)
    print("  names: %d characters, every one witnessed by a species both games name"
          % len(table))

    if failures:
        print("  %d disagreement(s):" % len(failures))
        for line in failures[:10]:
            print("    " + line)
        die("the shared range does not hold; nothing written")
    print("  every check holds")
    if args.check:
        return 0

    pkg = Path(args.package) if args.package else MMO / "mods" / "imports"
    # Upper case, because the 494 names the bank already holds are: Gen 4 wrote
    # them that way and Gen 5 switched to title case. One bank gets one
    # convention, and it is the one the 494 already there are in. The server's
    # own table folds the same way, for the same reason.
    grown = messages + [encode_name(names[s].upper(), table)
                        for s in range(LAST_GEN4_SPECIES + 1, LAST_GEN5_SPECIES + 1)]
    write_member(pkg, MESSAGE_NARC, SPECIES_NAME_BANK, write_bank(seed, grown))
    write_member(pkg, MESSAGE_NARC, ARTICLES_BANK,
                 write_bank(*grow_articles(messages_narc[ARTICLES_BANK], grown)))
    for species in range(LAST_GEN4_SPECIES + 1, LAST_GEN5_SPECIES + 1):
        i = species - (LAST_GEN4_SPECIES + 1)
        write_member(pkg, PERSONAL_NARC, PERSONAL_MEMBERS + i, synthesise(gen5[species]))
        write_member(pkg, LEARNSET_NARC, PERSONAL_MEMBERS + i, EMPTY_LEARNSET)
        write_member(pkg, EVOLUTION_NARC, PERSONAL_MEMBERS + i,
                     evolution_member(black_evolutions[species]))
        source = icon_rows[species][0]
        write_member(pkg, ICON_NARC, ICON_MEMBERS + i,
                     porticons.rewrite(black_icons[source]))
    for line in portsprites.fill(pkg, black_sprites, write_member):
        print("  " + line)
    for line in portmoves.fill(pkg, move_rows, move_names, move_descs, plat, engine, anims, write_member):
        print("  " + line)
    for line in portabilities.fill(pkg, ability_names, ability_uppers, ability_descs,
                                   plat, engine, write_member):
        print("  " + line)
    count = LAST_GEN5_SPECIES - LAST_GEN4_SPECIES
    evolving = sum(1 for s in range(LAST_GEN4_SPECIES + 1, LAST_GEN5_SPECIES + 1)
                   if evolution_member(black_evolutions[s]) != bytes(G4_EVO_SIZE))
    print("  filled %s: %d personal, %d learnset, %d evolution members (%d of them "
          "with somewhere to go), %d icon members and a %d entry name bank"
          % (pkg, count, count, count, evolving, count, len(grown)))
    return 0


def render_header(rows):
    """The client's copy of where the fill put things."""
    first, last = LAST_GEN4_SPECIES + 1, LAST_GEN5_SPECIES
    missing = [s for s in range(first, last + 1) if s not in rows]
    if missing:
        die("mmo/POKE_ICONS has no row for %d species, first %d"
            % (len(missing), missing[0]))
    out = [
        "/* species_port.gen.h -- GENERATED by tools/portspecies.py --header; DO NOT EDIT.",
        " *",
        " * Where a fill put the 156 species a Gen 5 cartridge adds, and which of the three",
        " * icon palettes each is drawn with.",
        " *",
        " * Every member is arithmetic, because each appended run has no gap in it: the",
        " * base plus the species less MMO_PORTED_FIRST. The palette is not arithmetic and",
        " * never will be, so it is a byte each, out of mmo/POKE_ICONS.",
        " *",
        " * The bases are the fill tool's own constants, emitted from it rather than",
        " * written again here: the place the bytes go and the place the client looks for",
        " * them are one number or they are a bug nobody sees until a box is opened. */",
        "",
        "#define MMO_PORTED_FIRST          %d  /* first species a fill appends */" % first,
        "#define MMO_PORTED_LAST           %d  /* last one */" % last,
        "/* pl_personal, wotbl and evo all held 508, so one base serves all three. */",
        "#define MMO_PORTED_SPECIES_BASE   %d" % PERSONAL_MEMBERS,
        "#define MMO_PORTED_ICON_BASE      %d" % ICON_MEMBERS,
        "/* The name bank keeps its egg names at 494 and 495, so names start after them. */",
        "#define MMO_PORTED_NAME_BASE      %d" % NAME_ENTRIES,
        "",
        "/* One per species from MMO_PORTED_FIRST, in order. */",
        "static const unsigned char MMO_PORTED_ICON_PALETTE[] = {",
    ]
    line = "   "
    for species in range(first, last + 1):
        piece = " %d," % rows[species][2]
        if len(line) + len(piece) > 78:
            out.append(line)
            line = "   "
        line += piece
    out.append(line)
    out.append("};")
    out.append("")
    return "\n".join(out)


def write_member(pkg, narc, index, data):
    d = pkg / "narc" / narc
    d.mkdir(parents=True, exist_ok=True)
    (d / str(index)).write_bytes(data)


def grow_articles(member, names):
    """The articles bank grown to match `names` (the grown species-name bank):
    every existing entry is "a " or "an ", an opening tag, the name, a closing
    tag; a new entry is built the same way, "an" before a vowel."""
    seed, entries = read_bank(member)
    if len(entries) >= len(names):
        return seed, entries
    tag = 65534
    sample = entries[1]
    open_tag = sample[sample.index(tag):sample.index(tag) + 4]
    close_at = len(sample) - 1 - sample[::-1].index(tag)
    close_tag = sample[close_at:close_at + 4]
    letters = {code: chr(ord("A") + code - 299) for code in range(299, 325)}
    a = [c for c in entries[1][:entries[1].index(tag)]]            # "a "
    an = [c for c in entries[23][:entries[23].index(tag)]]         # "an " (EKANS)
    grown = list(entries)
    for i in range(len(entries), len(names)):
        name = [c for c in names[i] if c != 65535]
        first = letters.get(name[0], "") if name else ""
        article = an if first in "AEIOU" else a
        grown.append(article + list(open_tag) + name + list(close_tag) + [65535])
    return seed, grown


def read_icon_table():
    """mmo/POKE_ICONS, which tools/porticons.py wrote and checks."""
    path = MMO / "POKE_ICONS"
    if not path.is_file():
        die("no icon table at %s; run tools/porticons.py first" % path)
    rows = {}
    for line in path.read_text().splitlines():
        line = line.split("#")[0].strip()
        if not line:
            continue
        species, source, dest, palette = [int(p) for p in line.split()]
        rows[species] = (source, dest, palette)
    return rows


def decomp_species_names(engine):
    """Species -> the name this game spells it with, out of the decomp."""
    import json
    species = {}
    running = 0
    for line in (engine / "generated/species.txt").read_text().splitlines():
        line = line.split("//")[0].strip().rstrip(",")
        if not line:
            continue
        if "=" in line:
            key, value = [part.strip() for part in line.split("=", 1)]
            running = int(value, 0) if value.lstrip("-").isdigit() else species[value]
        else:
            key = line
        species[key] = running
        running += 1
    out = {}
    for constant, dex in species.items():
        if not 1 <= dex <= LAST_GEN4_SPECIES:
            continue
        path = (engine / "res/pokemon"
                / constant.removeprefix("SPECIES_").lower() / "data.json")
        if path.exists():
            out[dex] = json.loads(path.read_text())["pokedex_data"]["en"]["name"]
    return out


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
