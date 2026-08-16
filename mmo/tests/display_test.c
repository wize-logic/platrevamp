/* display_test.c — the client's type tables against a second program's copy.
 *
 * The tables in display_types.gen.h are flattened out of the pokeplatinum
 * engine: its type list, its text bank and the sparse matchup chart its battle
 * code walks. A test that only read them back would prove the generator can
 * parse its own output. So the oracle here is a different program entirely.
 *
 * The decompiled PokeMMO 31914 client carries the same chart in the opposite
 * shape — a dense eighteen-wide row of multipliers per type, built by its type
 * enum's static initialiser — and it was derived from retail ROMs rather than
 * from a decompilation. RETAIL_MATCHUP below is that table, and RETAIL_WIRE is
 * the second, compact id it gives each type. Both were read by loading the
 * client's own class and printing the fields it had filled in, so they are what
 * that program computes rather than what its decompiled source appears to say —
 * the decompiler renders that initialiser as 200 lines of aliased temporaries
 * and cannot be read reliably by eye.
 *
 * The two agree on all 324 cells. That is the claim this file pins: if an engine
 * pin bump changes a matchup, or the generator mis-parses the sparse table's
 * 0xFE split, this fails and the two programs stop agreeing. Nothing here needs
 * the engine, a server or the retail client at run time. */
#include <stdio.h>
#include <string.h>

#include "display.h"
#include "display_types.gen.h"

static int failures;

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) {                                                             \
            printf("  ok   %s\n", msg);                                         \
        } else {                                                                \
            printf("  FAIL %s\n", msg);                                         \
            failures++;                                                         \
        }                                                                       \
    } while (0)

/* origin: retail | RETAIL_MATCHUP — the 31914 client's own type-effectiveness
 * rows and its compact per-type wire id, read out of the type enum it fills in
 * at class-initialisation time; the multipliers are its doubles in tenths */
static const u8 RETAIL_MATCHUP[MMO_TYPE_COUNT][MMO_TYPE_COUNT] = {
    { 10, 10, 10, 10, 10,  5, 10,  0,  5, 10, 10, 10, 10, 10, 10, 10, 10, 10 }, /* NORMAL   */
    { 20, 10,  5,  5, 10, 20,  5,  0, 20, 10, 10, 10, 10, 10,  5, 20, 10, 20 }, /* FIGHTING */
    { 10, 20, 10, 10, 10,  5, 20, 10,  5, 10, 10, 10, 20,  5, 10, 10, 10, 10 }, /* FLYING   */
    { 10, 10, 10,  5,  5,  5, 10,  5,  0, 10, 10, 10, 20, 10, 10, 10, 10, 10 }, /* POISON   */
    { 10, 10,  0, 20, 10, 20,  5, 10, 20, 10, 20, 10,  5, 20, 10, 10, 10, 10 }, /* GROUND   */
    { 10,  5, 20, 10,  5, 10, 20, 10,  5, 10, 20, 10, 10, 10, 10, 20, 10, 10 }, /* ROCK     */
    { 10,  5,  5,  5, 10, 10, 10,  5,  5, 10,  5, 10, 20, 10, 20, 10, 10, 20 }, /* BUG      */
    {  0, 10, 10, 10, 10, 10, 10, 20,  5, 10, 10, 10, 10, 10, 20, 10, 10,  5 }, /* GHOST    */
    { 10, 10, 10, 10, 10, 20, 10, 10,  5, 10,  5,  5, 10,  5, 10, 20, 10, 10 }, /* STEEL    */
    { 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10 }, /* ???      */
    { 10, 10, 10, 10, 10,  5, 20, 10, 20, 10,  5,  5, 20, 10, 10, 20,  5, 10 }, /* FIRE     */
    { 10, 10, 10, 10, 20, 20, 10, 10, 10, 10, 20,  5,  5, 10, 10, 10,  5, 10 }, /* WATER    */
    { 10, 10,  5,  5, 20, 20,  5, 10,  5, 10,  5, 20,  5, 10, 10, 10,  5, 10 }, /* GRASS    */
    { 10, 10, 20, 10,  0, 10, 10, 10, 10, 10, 10, 20,  5,  5, 10, 10,  5, 10 }, /* ELECTRIC */
    { 10, 20, 10, 20, 10, 10, 10, 10,  5, 10, 10, 10, 10, 10,  5, 10, 10,  0 }, /* PSYCHIC  */
    { 10, 10, 20, 10, 20, 10, 10, 10,  5, 10,  5,  5, 20, 10, 10,  5, 20, 10 }, /* ICE      */
    { 10, 10, 10, 10, 10, 10, 10, 10,  5, 10, 10, 10, 10, 10, 10, 10, 20, 10 }, /* DRAGON   */
    { 10,  5, 10, 10, 10, 10, 10, 20,  5, 10, 10, 10, 10, 10, 20, 10, 10,  5 }, /* DARK     */
};

/* The same client's compact id per engine type id. Its eighteenth slot, 17, is
 * NONE — "this field holds no type" — and not the type Gen 6 numbers 17. */
static const int RETAIL_WIRE[MMO_TYPE_COUNT] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, -1, 9, 10, 11, 12, 13, 14, 15, 16
};

static void test_retail_agrees(void)
{
    int att, def, cells = 0, differing = 0;

    for (att = 0; att < MMO_TYPE_COUNT; att++) {
        for (def = 0; def < MMO_TYPE_COUNT; def++) {
            const char *why = "unset";
            int got = mmo_display_type_matchup(att, def, &why);
            cells++;
            if (got != RETAIL_MATCHUP[att][def] || why != 0)
                differing++;
        }
    }
    CHECK(cells == 324 && differing == 0,
          "all 324 cells match the 31914 client's own chart");

    /* A chart that came out all-neutral would pass the loop above if the
     * fixture were also all-neutral, so pin the shape too. */
    for (att = 0, cells = 0; att < MMO_TYPE_COUNT; att++)
        for (def = 0; def < MMO_TYPE_COUNT; def++)
            if (MMO_TYPE_MATCHUP[att][def] != MMO_TYPE_NEUTRAL)
                cells++;
    CHECK(cells == 110, "110 of the 324 cells are not neutral");
}

static void test_mystery_row_is_inert(void)
{
    int i, neutral = 1;

    for (i = 0; i < MMO_TYPE_COUNT; i++) {
        if (MMO_TYPE_MATCHUP[MMO_TYPE_MYSTERY][i] != MMO_TYPE_NEUTRAL)
            neutral = 0;
        if (MMO_TYPE_MATCHUP[i][MMO_TYPE_MYSTERY] != MMO_TYPE_NEUTRAL)
            neutral = 0;
    }
    CHECK(neutral, "the ??? slot is neutral in both directions");
    CHECK(strcmp(mmo_display_type_name(MMO_TYPE_MYSTERY, 0), "???") == 0,
          "the ??? slot keeps the engine's own spelling");
}

static void test_names(void)
{
    const char *why = "unset";

    CHECK(mmo_display_type_count() == MMO_TYPE_COUNT, "eighteen type slots");
    CHECK(strcmp(mmo_display_type_name(0, &why), "NORMAL") == 0 && why == 0,
          "type 0 is NORMAL");
    CHECK(strcmp(mmo_display_type_name(17, 0), "DARK") == 0, "type 17 is DARK");
    CHECK(strcmp(mmo_display_type_name(8, 0), "STEEL") == 0, "type 8 is STEEL");
}

/* The point of the module: an id past the table refuses rather than guessing,
 * and the refusal says why the eighteenth type is missing. */
static void test_eighteenth_type_traps(void)
{
    const char *why = 0;

    CHECK(mmo_display_type_name(MMO_TYPE_COUNT, &why) == 0 && why != 0
              && strstr(why, "Fairy") != 0,
          "a name for the 18th type traps, naming what is missing");

    why = 0;
    CHECK(mmo_display_type_matchup(MMO_TYPE_COUNT, 0, &why) == MMO_TYPE_INVALID
              && why != 0,
          "a matchup against the 18th type traps");

    why = 0;
    CHECK(mmo_display_type_matchup(0, -1, &why) == MMO_TYPE_INVALID && why != 0,
          "a negative type traps");

    why = 0;
    CHECK(mmo_display_type_matchup_dual(0, 0, 99, &why) == MMO_TYPE_INVALID
              && why != 0,
          "an unknown second type traps rather than being ignored");
}

static void test_wire_numbering(void)
{
    int type, round = 1;
    const char *why = "unset";

    for (type = 0; type < MMO_TYPE_COUNT; type++) {
        int wire = mmo_display_type_to_wire(type, 0);
        if (wire != RETAIL_WIRE[type])
            round = 0;
        if (mmo_display_type_from_wire(wire, 0) != type)
            round = 0;
    }
    CHECK(round, "every type's compact id is 31914's, and converts back");

    CHECK(mmo_display_type_from_wire(MMO_TYPE_WIRE_NONE, &why) == MMO_TYPE_NO_TYPE
              && why == 0,
          "the compact id 17 is 'no type', not a trap and not a type");

    why = 0;
    CHECK(mmo_display_type_from_wire(18, &why) == MMO_TYPE_INVALID && why != 0,
          "a compact id past 31914's traps");

    CHECK(mmo_display_type_to_wire(MMO_TYPE_NO_TYPE, 0) == MMO_TYPE_WIRE_NONE,
          "'no type' converts back to the compact id 17");
}

static void test_dual_and_buckets(void)
{
    const char *why = "unset";

    /* Ground on a Fire/Rock defender: 2x and 2x. */
    CHECK(mmo_display_type_matchup_dual(4, 10, 5, &why) == 40 && why == 0,
          "a doubly weak defender is 4x");
    /* Electric on Water/Ground: 2x and immune. */
    CHECK(mmo_display_type_matchup_dual(13, 11, 4, 0) == 0,
          "an immunity on either half wins");
    /* Normal on Ghost with one type, said both ways. */
    CHECK(mmo_display_type_matchup_dual(0, 7, MMO_TYPE_NO_TYPE, 0) == 0
              && mmo_display_type_matchup_dual(0, 7, 7, 0) == 0,
          "a mono-typed defender reads the same repeated or absent");
    /* Fighting on Ghost/Steel: immune and 2x, so still immune. */
    CHECK(mmo_display_type_matchup_dual(1, 7, 8, 0) == 0,
          "immunity survives a doubling on the other half");

    CHECK(mmo_display_effect_of(0) == MMO_EFFECT_IMMUNE
              && mmo_display_effect_of(5) == MMO_EFFECT_RESISTED
              && mmo_display_effect_of(10) == MMO_EFFECT_NEUTRAL
              && mmo_display_effect_of(20) == MMO_EFFECT_SUPER
              && mmo_display_effect_of(40) == MMO_EFFECT_SUPER
              && mmo_display_effect_of(2) == MMO_EFFECT_RESISTED,
          "the four buckets a screen tints by");
}

static void test_foresight_pair(void)
{
    CHECK(MMO_TYPE_FORESIGHT_IMMUNITY_COUNT == 2,
          "the engine lists two Foresight-removable immunities");
    CHECK(mmo_display_type_foresight_clears(0, 7)
              && mmo_display_type_foresight_clears(1, 7),
          "they are Normal and Fighting against Ghost");
    CHECK(!mmo_display_type_foresight_clears(3, 8),
          "Poison against Steel is an ordinary immunity");
    CHECK(mmo_display_type_matchup(0, 7, 0) == 0
              && mmo_display_type_matchup(1, 7, 0) == 0,
          "both are in the grid as well as in the list");
}

int display_tests_run(void)
{
    failures = 0;
    printf("display:\n");
    test_names();
    test_retail_agrees();
    test_mystery_row_is_inert();
    test_eighteenth_type_traps();
    test_wire_numbering();
    test_dual_and_buckets();
    test_foresight_pair();
    return failures;
}
