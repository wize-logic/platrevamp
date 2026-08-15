/* idmap_test.c — the server<->engine id translation.
 *
 * The oracles are the two decompilations and the server's own id scheme: species
 * and moves share numbering with the engine over a known range (identity, bounds
 * enforced), while items are genuinely renumbered and pinned to specific pairs
 * that both decomp trees name identically. The divergent-but-mapped rows (Potion
 * 5013->17, not ->13) prove the table is a real renumbering and not a pass-through,
 * and the trapped rows pin the discipline: a Gen-3-only key item, a Gen-4-only
 * move, and the two HMs whose slot teaches a different move in each generation all
 * refuse to translate rather than guess. Nothing here needs the engine or a
 * server. */
#include <stdio.h>

#include "idmap.h"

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

/* Capture the call's result and its reason string in that order — the reason is
 * an out-parameter of the call, so it must be read *after* the call returns, not
 * evaluated as a sibling argument (argument evaluation order is unsequenced). A
 * mapped result matches `want` with the reason cleared; a trapped result is
 * MMO_ID_NONE with a reason set. `why_` is referenced by each `expr`. */
#define CK_MAP(expr, want, msg)                                                 \
    do {                                                                        \
        const char *why_ = "unset";                                            \
        u16 got_ = (expr);                                                      \
        CHECK(got_ == (u16)(want) && why_ == 0, msg);                          \
    } while (0)

#define CK_TRAP(expr, msg)                                                      \
    do {                                                                        \
        const char *why_ = "unset";                                            \
        u16 got_ = (expr);                                                      \
        CHECK(got_ == MMO_ID_NONE && why_ != 0, msg);                          \
    } while (0)

/* provenance: provisional | idmap_tests_run — the tables are generated from the server's item names */
int idmap_tests_run(void)
{
    failures = 0;

    printf("species are the National Dex number, identity within what the engine draws:\n");
    CK_MAP(mmo_id_species_from_server(1, &why_), 1, "Bulbasaur (#1) maps to itself");
    CK_MAP(mmo_id_species_from_server(151, &why_), 151, "Mew (#151) maps to itself");
    CK_MAP(mmo_id_species_from_server(493, &why_), 493, "Arceus (#493) maps to itself");
    CK_TRAP(mmo_id_species_from_server(0, &why_), "species 0 traps");
    CK_TRAP(mmo_id_species_from_server(494, &why_), "a dex number past Arceus traps");
    CK_MAP(mmo_id_species_to_server(386, &why_), 386, "engine->server species is identity too");
    CK_TRAP(mmo_id_species_to_server(0, &why_), "engine species 0 traps back");

    printf("moves share the Gen-3 range with the engine; Gen-4-only moves have no server id:\n");
    CK_MAP(mmo_id_move_from_server(1, &why_), 1, "Pound (#1) maps to itself");
    CK_MAP(mmo_id_move_from_server(354, &why_), 354, "Psycho Boost (#354, last Gen-3) maps");
    CK_TRAP(mmo_id_move_from_server(0, &why_), "move 0 traps");
    CK_TRAP(mmo_id_move_from_server(355, &why_), "a server move past the Gen-3 range traps");
    CK_MAP(mmo_id_move_to_server(354, &why_), 354, "engine Gen-3 move sends as itself");
    CK_TRAP(mmo_id_move_to_server(459, &why_), "Roar of Time (Gen-4-only) has no server move");
    CK_TRAP(mmo_id_move_to_server(468, &why_), "a move past the last platinum move traps");

    printf("items are genuinely renumbered; the wire id is region*1000 + FireRed index:\n");
    CK_MAP(mmo_id_item_from_server(5001, &why_), 1, "Master Ball (5001) -> platinum 1");
    CK_MAP(mmo_id_item_from_server(5013, &why_), 17, "Potion (5013) -> platinum 17, not 13");
    CK_MAP(mmo_id_item_from_server(5014, &why_), 18, "Antidote (5014) -> platinum 18");
    CK_MAP(mmo_id_item_from_server(5344, &why_), 425, "HM06 (5344, same move both gens) maps");
    CK_TRAP(mmo_id_item_from_server(5343, &why_), "HM05 (Flash/Defog slot mismatch) traps");
    CK_TRAP(mmo_id_item_from_server(5349, &why_), "Oak's Parcel (Gen-3-only key item) traps");
    CK_TRAP(mmo_id_item_from_server(5000, &why_), "index 0 (no item) traps");
    CK_TRAP(mmo_id_item_from_server(13, &why_), "an item id with no region block traps");
    CK_TRAP(mmo_id_item_from_server(6013, &why_), "an item outside region 5 traps");

    printf("engine->server items are the reverse of the same verified table:\n");
    CK_MAP(mmo_id_item_to_server(17, &why_), 5013, "platinum Potion (17) -> wire 5013");
    CK_MAP(mmo_id_item_to_server(1, &why_), 5001, "platinum Master Ball (1) -> wire 5001");
    CK_TRAP(mmo_id_item_to_server(0, &why_), "engine item 0 traps back");
    CK_TRAP(mmo_id_item_to_server(9999, &why_), "an engine item with no server id traps");

    if (failures)
        printf("idmap: %d check(s) FAILED\n", failures);
    else
        printf("idmap: all checks passed\n");
    return failures;
}
