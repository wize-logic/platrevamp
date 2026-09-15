/*
 * platrevamp_pokedex.c -- the half of this game's Pokedex that holds the species
 * it did not ship with.
 *
 * WHY THEY ARE NOT IN THE STRUCT, which is the first thing anyone will ask.
 * `Pokedex` is a SAVE TABLE ENTRY. The engine lays its save out by walking that
 * table and adding up the sizes, so every block after an entry that changes
 * width moves, and the sector each block starts at moves with it. That would
 * cost more than a save format: the offline front door boots this engine ON THE
 * PLAYER'S OWN PLATINUM SAVE and reads their party, their boxes and their bag
 * with the engine's own getters (platrevamp_import.c). A Pokedex 236 bytes wider
 * makes every one of those reads look in the wrong sector of a file this
 * project did not write.
 *
 * It does not even fit. Measured 2026-09-14 by printing the engine's own
 * arithmetic: the normal save block is 53,220 bytes of a thirteen sector run
 * that holds 53,248, so there are TWENTY EIGHT bytes of slack in it, and the
 * total is already 32 of the 32 sectors `SAVE_PAGE_MAX` allows. Widening the
 * struct took it to 33 and tripped the engine's own assertion.
 *
 * So the struct keeps retail's shape and this holds the rest. Nothing is lost
 * by the split: a dex bit is a dex bit wherever it is stored, pokedex.c routes
 * every read and write of a ported species here, and the two halves cross the
 * wire as ONE block, because the save-block body for the dex is the struct
 * followed by these bytes (platrevamp_save_blocks.c). The server stores a blob and
 * never had an opinion about its width.
 *
 * WHAT IS HERE AND WHAT IS NOT. Seen, caught and the two recorded genders,
 * which is everything the dex screens read per species. Not the language
 * bitfield: that is the foreign-language dex entry, and a ported species has no
 * dex entry in any language yet, so pokedex.c refuses it rather than storing a
 * bit nothing can spend. Not the form arrays either, and those need nothing:
 * every one of them is keyed on a Gen 4 species by name and a ported species
 * falls straight through the switch.
 */

#include <stdio.h>
#include <string.h>

#include "constants/heap.h"
#include "constants/narc.h"

#include "applications/pokedex/pokedex_sort.h"
#include "heap.h"
#include "narc.h"
#include "pokedex.h"
#include "sound.h"

#include "../../../include/species_port.h"

/* The run this side owns, in ENGINE ids. It starts at the first id the fill can
 * append and ends at Snivy, who lives past Genesect because 494 and 495 are
 * this engine's own eggs (species_port.h). Those two ids fall inside the run and
 * are simply never set: two spare bits are cheaper than an index with a hole in
 * it, and `platrevamp_pokedex_ported` is what decides, by name rather than by
 * range, so an egg can never be recorded as an animal. */
#define PORTED_FIRST MMO_PORTED_EGG_ID
#define PORTED_LAST  MMO_PORTED_SNIVY_ENGINE_ID
#define PORTED_SLOTS (PORTED_LAST - PORTED_FIRST + 1)
#define PORTED_BYTES ((PORTED_SLOTS + 7) / 8)

/* Seen, caught, and the two gender records the engine keeps (the displayed one
 * and the secondary), in that order, which is also the order they cross. */
#define SIDE_ARRAYS 4

static u8 s_side[SIDE_ARRAYS][PORTED_BYTES];

static int slot_of(unsigned species)
{
    if (!mmo_species_port_is_ported((int)species))
        return -1;
    if (species < PORTED_FIRST || species > PORTED_LAST)
        return -1;
    return (int)species - PORTED_FIRST;
}

static int read_bit(int array, int slot)
{
    return (s_side[array][slot >> 3] >> (slot & 7)) & 1;
}

static void write_bit(int array, int slot, int value)
{
    u8 mask = (u8)(1u << (slot & 7));

    if (value)
        s_side[array][slot >> 3] |= mask;
    else
        s_side[array][slot >> 3] &= (u8)~mask;
}

static int count_bits(int array)
{
    int slot, n = 0;

    for (slot = 0; slot < PORTED_SLOTS; slot++) {
        if (read_bit(array, slot))
            n++;
    }
    return n;
}

/* Whether this dex question is one this side answers. Every entry point in
 * pokedex.c asks it first, which is what keeps the engine's own SpeciesInvalid
 * saying exactly what it always said about the range it covers. */
int platrevamp_pokedex_ported(unsigned species)
{
    return slot_of(species) >= 0;
}

int platrevamp_pokedex_seen(unsigned species)
{
    int slot = slot_of(species);

    return (slot >= 0) ? read_bit(0, slot) : 0;
}

int platrevamp_pokedex_caught(unsigned species)
{
    int slot = slot_of(species);

    return (slot >= 0) ? read_bit(1, slot) : 0;
}

/* The gender the dex draws this species with. `secondary` picks the second
 * record, which is the one the screen shows when the player asks for the other
 * sex. Answers the engine's own GENDER_MALE (0) for a species never seen, which
 * is what an unset bit means on its side too. */
int platrevamp_pokedex_gender(unsigned species, int secondary)
{
    int slot = slot_of(species);

    return (slot >= 0) ? read_bit(secondary ? 3 : 2, slot) : 0;
}

void platrevamp_pokedex_set_seen(unsigned species, int gender)
{
    int slot = slot_of(species);

    if (slot < 0)
        return;
    if (!read_bit(0, slot)) {
        /* First sighting sets both records, the way the engine's own
         * UpdateGender does for a species it has not seen before. */
        write_bit(2, slot, gender);
        write_bit(3, slot, gender);
    }
    write_bit(0, slot, 1);
}

void platrevamp_pokedex_set_caught(unsigned species, int gender)
{
    int slot = slot_of(species);

    if (slot < 0)
        return;
    platrevamp_pokedex_set_seen(species, gender);
    write_bit(1, slot, 1);
}

int platrevamp_pokedex_count_seen(void)
{
    return count_bits(0);
}

int platrevamp_pokedex_count_caught(void)
{
    return count_bits(1);
}

/* ------------------------------------------------------------------- the wire
 *
 * These bytes ride the dex's own save block, appended to the engine's struct.
 * platrevamp_save_blocks.c stages the two together so the block the server holds
 * is one record of one dex, rather than two that could be seated a frame apart
 * and disagree. */

int platrevamp_pokedex_side_bytes(void)
{
    return (int)sizeof s_side;
}

void platrevamp_pokedex_side_read(void *out)
{
    memcpy(out, s_side, sizeof s_side);
}

void platrevamp_pokedex_side_write(const void *in)
{
    memcpy(s_side, in, sizeof s_side);
    printf("platrevamp: the ported half of the Pokedex seated, seen %d caught %d\n",
        platrevamp_pokedex_count_seen(), platrevamp_pokedex_count_caught());
}

void platrevamp_pokedex_side_clear(void)
{
    memset(s_side, 0, sizeof s_side);
}


/* ------------------------------------------------ whether there is an ENTRY
 *
 * Holding a dex bit for a species and having a dex PAGE to show for it are
 * different questions, and this is the second one. The page is drawn out of the
 * Pokedex data archive and four text banks, all of which hold 493 rows until a
 * fill grows them, and a fill is the player's own cartridges: a client that has
 * not run one has the bits and no page.
 *
 * Asked of the archive rather than of a build-time constant, because that is
 * what actually decides it. The engine's own readers bound themselves on the
 * bank's count, so a missing page is a blank screen rather than a read off the
 * end; this is what lets the catch sequence skip a screen it would only draw
 * empty, which is what it did for every ported species before there was
 * anything to draw at all. */
static int dex_rows(void)
{
    static int rows;

    if (rows == 0) {
        rows = (int)(NARC_GetMemberSizeByIndexPair(
            NARC_INDEX_APPLICATION__ZUKANLIST__ZKN_DATA__ZUKAN_DATA, 0)
            / sizeof(int));
    }
    return rows;
}

int platrevamp_pokedex_has_entry(unsigned species)
{
    if (!platrevamp_pokedex_ported(species))
        return 1;
    return (int)species < dex_rows();
}

/* The number the dex prints for a species, which is its own for everything but
 * the two that had to move. Victini and Snivy are national 494 and 495 and live
 * at 650 and 651 inside this engine, so the list sorts them where their national
 * numbers say and the label prints those numbers rather than their engine ids. */
int platrevamp_pokedex_national_number(unsigned species)
{
    return mmo_species_port_wire_id((int)species);
}


/* ---------------------------------------------------------------- the probe
 *
 * The dex screen's own list, driven without the screen. Nothing else headless
 * can reach it: the list is built by PokedexSort_Sort out of the national order
 * in the Pokedex data archive, and the only other way in is to open the app.
 *
 * Marks the three species the sprite probe names as caught, sorts the way the
 * screen sorts when it opens (numerical, unfiltered, national), and prints what
 * came back. A ported species showing up here is the whole claim that browsing
 * the dex reaches one. */
void platrevamp_pokedex_dump_list(void)
{
    /* 650 is Victini, who is national 494 and sorts before Tepig: the one
     * entry in the list whose position and whose printed number both depend on
     * the translation rather than on the id it carries. */
    static const u16 probe[] = { MMO_PORTED_VICTINI_ENGINE_ID, 496, 500, 649 };
    PokedexSortData *sort;
    Pokedex *dex;
    int i, n, shown = 0;

    dex = Pokedex_New(HEAP_ID_SYSTEM);
    if (dex == NULL)
        return;
    Pokedex_Init(dex);
    Pokedex_ObtainPokedex(dex);
    Pokedex_ObtainNationalDex(dex);
    /* Bulbasaur so the list has one of this game's own in it too, and the three
     * the rest of the probe speaks for. */
    platrevamp_pokedex_set_caught(MMO_PORTED_VICTINI_ENGINE_ID, 0);
    platrevamp_pokedex_set_caught(496, 0);
    platrevamp_pokedex_set_caught(500, 0);
    platrevamp_pokedex_set_caught(649, 0);

    sort = Heap_Alloc(HEAP_ID_SYSTEM, sizeof(PokedexSortData));
    if (sort == NULL) {
        Heap_Free(dex);
        return;
    }
    memset(sort, 0, sizeof(PokedexSortData));
    sort->pokedex = dex;
    if (!PokedexSort_SortUnfiltered(sort, SO_NUMERICAL, FN_NONE, FT_NONE,
                                    FT_NONE, FF_NONE, TRUE, HEAP_ID_SYSTEM)) {
        printf("dexlist: the screen's own sort refused\n");
        Heap_Free(sort);
        Heap_Free(dex);
        return;
    }
    n = PokedexSort_CaughtStatusLength(sort);
    printf("dexlist: %d species in the list the screen opens with\n", n);
    for (i = 0; i < n; i++) {
        int species;

        PokedexSort_SetCurrentStatusIndex(sort, i);
        species = (int)PokedexSort_CurrentSpecies(sort);
        for (shown = 0; shown < (int)(sizeof probe / sizeof probe[0]); shown++) {
            if (species == (int)probe[shown])
                printf("dexlist:   at %d, species %d (national %d)\n", i,
                    species, platrevamp_pokedex_national_number((unsigned)species));
        }
    }
    /* And the same dex through two of the 45 lists the fill also grows: the
     * alphabetical sort, and the body shape a ported species defaults into.
     * A Gen 5 species showing up in each is what says those lists were rebuilt
     * rather than left at the cartridge's 493. */
    if (PokedexSort_SortUnfiltered(sort, SO_ALPHABETICAL, FN_NONE, FT_NONE,
                                   FT_NONE, FF_NONE, TRUE, HEAP_ID_SYSTEM)) {
        n = PokedexSort_CaughtStatusLength(sort);
        printf("dexlist: alphabetical holds %d:", n);
        for (i = 0; i < n; i++) {
            PokedexSort_SetCurrentStatusIndex(sort, i);
            printf(" %d", (int)PokedexSort_CurrentSpecies(sort));
        }
        printf("\n");
    }
    if (PokedexSort_SortUnfiltered(sort, SO_NUMERICAL, FN_NONE, FT_NONE,
                                   FT_NONE, FF_QUADRUPED, TRUE, HEAP_ID_SYSTEM)) {
        n = PokedexSort_CaughtStatusLength(sort);
        printf("dexlist: the default body shape holds %d:", n);
        for (i = 0; i < n; i++) {
            PokedexSort_SetCurrentStatusIndex(sort, i);
            printf(" %d", (int)PokedexSort_CurrentSpecies(sort));
        }
        printf("\n");
    }

    Heap_Free(sort);
    Heap_Free(dex);
}


/* What a NATIVE cry's wave header actually says, so the one built for a ported
 * species can say the same kind of thing rather than a guess. Printed once. */
void platrevamp_pokedex_dump_cry(void)
{
    static const int probe[] = { 1, 496, 500, 649, MMO_PORTED_VICTINI_ENGINE_ID };
    unsigned i;

    for (i = 0; i < sizeof probe / sizeof probe[0]; i++) {
        const SNDWaveData *w = Sound_LoadPokedexDataForSpecies(probe[i]);

        if (w == NULL) {
            printf("dexcry: %d has no wave data\n", probe[i]);
            continue;
        }
        printf("dexcry: %d format %u rate %u timer %u looplen %u (%u samples)\n",
            probe[i], (unsigned)w->param.format, (unsigned)w->param.rate,
            (unsigned)w->param.timer, (unsigned)w->param.looplen,
            (unsigned)w->param.looplen * 4u);
    }
}
