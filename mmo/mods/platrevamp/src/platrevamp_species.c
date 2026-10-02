/*
 * platrevamp_species.c -- what the engine asks about a species this game did not
 * ship with.
 *
 * Five archives are indexed by species id, and every one of them is read for a
 * monster that merely sits in a box: the personal data, the learnset, the
 * evolutions, the icon and the species name. `mmo/tools/portspecies.py` appends
 * to all five out of a cartridge the player owns; these functions are what the
 * patched engine asks before it does its own arithmetic, and they answer only
 * for the appended range. Everything this game shipped with stays the engine's
 * own answer -- two answers for one species is how the two drift, and the one
 * that drifts is the one nobody is looking at.
 *
 * A fill is all five data archives or none, so one live count decides whether
 * one happened; the two sprite archives are held to each other in
 * platrevamp_sprite.c, which owns that overlay. It is asked once, lazily: pc_modfs_boot has run long before
 * anything reads a species, and asking on first use rather than from a boot
 * call site keeps this file out of platrevamp_boot.c.
 */

#include <stdio.h>
#include <string.h>

#include "constants/narc.h"
#include "constants/species.h"
#include "generated/text_banks.h"

#include "heap.h"
#include "message.h"
#include "message_util.h"
#include "narc.h"
#include "pc_modfs.h"
#include "pokedex.h"
#include "pokedex_heightweight.h"
#include "pokemon.h"
#include "string_gf.h"
#include "struct_defs/species_sprite_data.h"

#include "../../../include/charcode.h"
#include "../../../include/learnset_port.h"
#include "../../../include/species_port.h"

/* platrevamp_pokedex.c: whether this build has a dex page to draw for a species,
 * which the probe below asks before reading the four banks one comes out of. */
extern int platrevamp_pokedex_has_entry(unsigned species);

#define SPECIES_NARC "poketool/personal/pl_personal.narc"

static void bind_once(void)
{
    static int bound;
    unsigned count;

    if (bound)
        return;
    bound = 1;
    count = pc_modfs_narc_file_count(SPECIES_NARC,
        (unsigned)MMO_PORTED_SPECIES_ROM_MEMBERS);
    mmo_species_port_set_members((int)count);
    printf("platrevamp: species overlay pl_personal=%u, species to %d\n",
        count, mmo_species_port_max());
}

/* Ask now rather than on the first species question.
 *
 * The offline front door has to know whether this build can draw the save's
 * party BEFORE anything reads a species out of it (platrevamp_import.c), and
 * "before" is the whole point: the first read of a species the packages do not
 * carry is the one that corrupts the heap. pc_modfs_boot has long since run by
 * then, so this only moves the question earlier, never asks it differently. */
void platrevamp_species_bind(void)
{
    bind_once();
}

/* Each of these returns 1 and writes its answer when a fill served the species,
 * and 0 otherwise, which is the engine carrying on into its own arithmetic and
 * its own clamp. None of them substitutes anything. */

int platrevamp_species_member(int species, int *member)
{
    const char *why = NULL;

    bind_once();
    return mmo_species_port_member(species, member, &why) == 0;
}

/* The member of the four species-indexed personal archives to read for one
 * species: the fill's appended one where a fill served it, and the species id
 * itself everywhere else, which is the engine's own arithmetic unchanged. The
 * patched engine reads through this rather than around it, so a build with no
 * fill takes exactly the member it always took. */
int platrevamp_species_member_index(int species)
{
    int member;

    if (platrevamp_species_member(species, &member)) {
        return member;
    }

    return species;
}

/* The level up learnset of a ported species, which is the one thing about one
 * that no appended member can carry: a wotbl entry packs the move into nine
 * bits and stops at 511, where these reach 559. tools/portspecies.py writes
 * those members empty because of it, so until this answered, a ported species
 * had no level up moves anywhere. A wild one came out of the engine's own
 * roller with four empty slots and could only Struggle, a caught one learned
 * nothing on a level up, and the relearner had nothing to offer.
 *
 * Three engine walks read a learnset and all three now ask here first
 * (BoxPokemon_SetDefaultMoves, Pokemon_LevelUpMove,
 * Pokemon_LoadLevelUpMoveIdsOf). A count of 0 is every species this game
 * shipped with, and the engine walks the archive exactly as it always did.
 *
 * No fill check, unlike everything above: the table is compiled in rather than
 * filled, and it cannot be asked about a monster that does not exist, because a
 * species no fill served is refused before it is ever a Pokemon. */
int platrevamp_species_learnset_count(int species)
{
    return mmo_learnset_port_count(species);
}

int platrevamp_species_learnset_entry(int species, int index, int *level, int *move)
{
    return mmo_learnset_port_entry(species, index, level, move);
}

int platrevamp_species_icon_member(unsigned species, unsigned *out)
{
    int member, palette;
    const char *why = NULL;

    bind_once();
    if (mmo_species_port_icon((int)species, &member, &palette, &why) != 0)
        return 0;
    *out = (unsigned)member;
    return 1;
}

int platrevamp_species_icon_palette(unsigned species, unsigned *out)
{
    int member, palette;
    const char *why = NULL;

    bind_once();
    if (mmo_species_port_icon((int)species, &member, &palette, &why) != 0)
        return 0;
    *out = (unsigned)palette;
    return 1;
}

/* The per-species sprite row of pl_poke_data -- cry delay, the Gen 4 entry
 * animation and its ten frames, the front's extra y offset, the shadow -- is a
 * table of 494 with no ceiling on the read, so a ported species read whatever
 * lay past it: nonsense frame indices that paged through the texture as glitch,
 * offsets that walked the sprite off the summary screen, delays of seconds.
 * Black has no Gen 4 entry animation to port, and the loop the plugin composes
 * is the motion; so a ported species gets the row the engine keeps for species
 * 0, which the ticker reads as "no animation, frame 0" (a first frame of -1),
 * with a medium shadow and no offsets. 1 with the row filled; 0 for the
 * engine's own species, which read their own row. */
int platrevamp_species_sprite_data(unsigned species, void *out)
{
    SpeciesSpriteData *data = out;
    int face, k;

    bind_once();
    if (!mmo_species_port_is_ported((int)species))
        return 0;
    memset(data, 0, sizeof *data);
    for (face = 0; face < MAX_FACES; face++) {
        for (k = 0; k < MAX_ANIMATION_FRAMES; k++) {
            data->faceAnims[face].frames[k].spriteFrame = -1;
        }
    }
    /* The appear animation. A fabricated row cannot say "none" -- InitAnim
     * clamps every number to pattern 0, which 36 real species wear and a
     * player read as a borrowed identity. So a ported species wears the
     * pattern MOST of the table wears: front 2 (65 of 493 species), back 1
     * (55 of 493), measured over pl_poke_data on 2026-08-31. Bulbasaur's own
     * are 7 and 5, so the loan is generic in fact as well as in intent. */
    data->faceAnims[0].animation = 2;
    data->faceAnims[1].animation = 1;
    data->shadowSize = 2;
    return 1;
}

/* The engine's own read of that row, with the fabricated one in front of it.
 * A ported species never reaches the archive; every other species reads the
 * member it always read. */
void platrevamp_species_sprite_read(NARC *narc, u16 species, void *out)
{
    if (platrevamp_species_sprite_data(species, out)) {
        return;
    }

    NARC_ReadFromMember(narc, 0, species * sizeof(SpeciesSpriteData), sizeof(SpeciesSpriteData), out);
}

int platrevamp_species_name_entry(unsigned species, unsigned *out)
{
    int entry;
    const char *why = NULL;

    bind_once();
    if (mmo_species_port_name((int)species, &entry, &why) != 0)
        return 0;
    *out = (unsigned)entry;
    return 1;
}

/* The message loader's one door (src/message.c, all three getters): on the
 * species-name bank of pl_msg the entry of a ported species is where the fill
 * put its name, after the two egg names; the bank with articles ("a", "an")
 * beside it is grown the same way by the same fill. Any other bank, or a
 * species the fill does not serve, answers the caller's own entry. */
u32 platrevamp_message_entry(u32 narcID, u32 bankID, u32 entryID)
{
    unsigned ported;

    if (narcID != NARC_INDEX_MSGDATA__PL_MSG
        || (bankID != TEXT_BANK_SPECIES_NAME && bankID != TEXT_BANK_SPECIES_NAME_WITH_ARTICLES))
        return entryID;
    if (platrevamp_species_name_entry((unsigned)entryID, &ported))
        return (u32)ported;
    return entryID;
}


/* The Sinnoh dex number of a species Sinnoh does not have is zero, and the
 * table that would otherwise be indexed for it is one member long. This is a
 * refusal wearing an answer's clothes and it is the right one: the engine's own
 * callers read 0 as "not in this dex". */
int platrevamp_species_no_sinnoh_dex(unsigned species)
{
    bind_once();
    return mmo_species_port_is_ported((int)species);
}


/* Whether this species is one a fill appends, asked by name rather than by
 * range so the two ids the engine spends on its own eggs cannot be mistaken for
 * ported ones.
 *
 * The Pokedex holds all of them now: its bit arrays and its language array are
 * sized from PLATREVAMP_DEX_SPECIES_MAX and an old, narrower block is carried
 * across rather than refused (platrevamp_save_blocks.c). So what pokedex.c asks
 * here is not whether a species belongs in the dex, it is what counts towards
 * FINISHING one, which is still the run this cartridge shipped with.
 *
 * The catch sequence asks the same question for a different reason, and that
 * one is temporary: the entry screen it opens reads a height, a weight, a
 * footprint and a paragraph of text out of archives no fill has grown yet. */
int platrevamp_species_is_ported(unsigned species)
{
    bind_once();
    return mmo_species_port_is_ported((int)species);
}


/* What the engine actually reads for a ported species, asked through its own
 * getters rather than through the tables above.
 *
 * The icon arithmetic is measured by the sprite probe beside this, and it was
 * the only one of the five archives a headless run could see. This is the other
 * two that a player would notice: the personal entry, which decides a monster's
 * type and its base stats, and the name, which is a whole separate archive with
 * a whole separate index. Both go through the patched engine, so a base that is
 * one out or a bank that was written wrong shows up here as a wrong type or a
 * garbled name rather than only in a box somebody has to open.
 *
 * Nothing here is a check; it prints, and tests/sprite_oracle_test.sh is what
 * holds the numbers to what mmo/data/POKE_ICONS and the server's own table say. */
void platrevamp_species_dump_ported(int species)
{
    charcode_t name[32];
    char utf8[64], utf8_util[64];
    int member;
    const char *why = NULL;

    bind_once();
    if (mmo_species_port_member(species, &member, &why) != 0)
        return;

    memset(name, 0, sizeof name);
    MessageLoader_GetSpeciesName((u32)species, HEAP_ID_SYSTEM, name);
    mmo_charcode_to_utf8((const mmo_charcode *)name, utf8, sizeof utf8);
    /* The other door to the same bank, the one a new monster's default name
     * comes through (MON_DATA_SPECIES_NAME): it read the raw id until
     * 2026-08-31 and named every ported monster two species early. */
    {
        String *other = MessageUtil_SpeciesName((u32)species, HEAP_ID_SYSTEM);

        memset(name, 0, sizeof name);
        if (other != NULL) {
            String_ToChars(other, name, 31);
            String_Free(other);
        }
        mmo_charcode_to_utf8((const mmo_charcode *)name, utf8_util, sizeof utf8_util);
    }

    /* The learnset, asked through the engine's own roller rather than off the
     * table. Pokemon_InitWith is the door a wild encounter, a gift and a trade
     * all come through, and until platrevamp_species_learnset_* answered, a ported
     * species came out of it with four empty slots and could only Struggle. At
     * level 100 the whole list has been walked, so the four printed are the
     * last four it keeps. */
    {
        Pokemon *mon = Pokemon_New(HEAP_ID_SYSTEM);

        if (mon != NULL) {
            int slot;

            Pokemon_InitWith(mon, (u16)species, 100, INIT_IVS_RANDOM, FALSE, 0,
                OTID_NOT_SET, 0);
            printf("learnset %d entries %d moves", species,
                mmo_learnset_port_count(species));
            for (slot = 0; slot < LEARNED_MOVES_MAX; slot++)
                printf(" %u", Pokemon_GetValue(mon, MON_DATA_MOVE1 + slot, NULL));
            printf("\n");

            /* And what this game's Pokedex does with the same monster, which
             * is record it. A fresh dex, one catch, then the bit back out and
             * the counts it moved: before the dex grew, the catch fired the
             * engine's assertion (counted, so a clean run is the whole claim),
             * read as uncaught for ever after, and took the height and the
             * weight off the end of a 493 row heap block. `rows` is what the
             * archive actually holds, which is the ceiling those two now have
             * and the number a fill moves when it serves them. */
            {
                Pokedex *dex = Pokedex_New(HEAP_ID_SYSTEM);
                HeightWeightData *hw = Pokedex_HeightWeightData(HEAP_ID_SYSTEM);

                Pokedex_Init(dex);
                Pokedex_Capture(dex, mon);
                Pokedex_HeightWeightData_Load(hw, 0, HEAP_ID_SYSTEM);
                printf("dex %d seen %d caught %d count %d/%d height %d weight %d"
                       " rows %d\n",
                    species,
                    Pokedex_HasSeenSpecies(dex, (u16)species) != 0,
                    Pokedex_HasCaughtSpecies(dex, (u16)species) != 0,
                    Pokedex_CountSeen_National(dex),
                    Pokedex_CountCaught_National(dex),
                    Pokedex_HeightWeightData_Height(hw, species),
                    Pokedex_HeightWeightData_Weight(hw, species),
                    hw->rows);
                Pokedex_HeightWeightData_Release(hw);
                Pokedex_HeightWeightData_Free(hw);
                Heap_Free(dex);

                /* And the four banks the entry screen reads, through the
                 * engine's own getters rather than off the fill. A species
                 * with no fill answers an empty line here, which is the
                 * archive saying so rather than a read past its end. */
                do {
                    MessageLoader *ml;
                    String *str;
                    charcode_t chars[256];
                    char utf8[512];
                    int b, banks[4] = { TEXT_BANK_SPECIES_HEIGHT,
                                        TEXT_BANK_SPECIES_WEIGHT,
                                        TEXT_BANK_SPECIES_CATEGORY,
                                        TEXT_BANK_SPECIES_POKEDEX_ENTRY_EN };
                    const char *what[4] = { "height", "weight", "category", "entry" };

                    /* Only where there IS a page. Without a fill these banks
                     * hold 493 rows, the engine's readers say so through their
                     * own assertion, and the catch sequence skips the screen
                     * for exactly that reason; asking anyway would count an
                     * assertion the game never fires. */
                    if (!platrevamp_pokedex_has_entry((unsigned)species)) {
                        printf("dextext %d none (no fill has grown the dex"
                               " archives)\n", species);
                        break;
                    }
                    for (b = 0; b < 4; b++) {
                        /* On demand, which is what PokedexText_DexEntry does.
                         * Preloading the entry bank whole is what the screen
                         * does NOT do, and asking for all 652 of them at once
                         * fills the system heap. */
                        ml = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND,
                            NARC_INDEX_MSGDATA__PL_MSG, (u32)banks[b], HEAP_ID_SYSTEM);
                        if (ml == NULL)
                            continue;
                        str = String_Init(256, HEAP_ID_SYSTEM);
                        if (str != NULL) {
                            MessageLoader_GetString(ml, species, str);
                            memset(chars, 0, sizeof chars);
                            String_ToChars(str, chars, 255);
                            mmo_charcode_to_utf8((const mmo_charcode *)chars, utf8,
                                sizeof utf8);
                            printf("dextext %d %s %s\n", species, what[b], utf8);
                            String_Free(str);
                        }
                        MessageLoader_Free(ml);
                    }
                } while (0);
            }

            Heap_Free(mon);
        }
    }

    printf("ported %d type %u %u stats %u %u %u %u %u %u name %s util %s\n", species,
        SpeciesData_GetSpeciesValue(species, SPECIES_DATA_TYPE_1),
        SpeciesData_GetSpeciesValue(species, SPECIES_DATA_TYPE_2),
        SpeciesData_GetSpeciesValue(species, SPECIES_DATA_BASE_HP),
        SpeciesData_GetSpeciesValue(species, SPECIES_DATA_BASE_ATK),
        SpeciesData_GetSpeciesValue(species, SPECIES_DATA_BASE_DEF),
        SpeciesData_GetSpeciesValue(species, SPECIES_DATA_BASE_SPEED),
        SpeciesData_GetSpeciesValue(species, SPECIES_DATA_BASE_SP_ATK),
        SpeciesData_GetSpeciesValue(species, SPECIES_DATA_BASE_SP_DEF),
        utf8, utf8_util);
}
