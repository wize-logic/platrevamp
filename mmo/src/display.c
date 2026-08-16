/* display.c — the type tables, bounds-checked.
 *
 * Every entry point here either answers out of display_types.gen.h or traps.
 * There is no third branch, and in particular no fallback that substitutes a
 * neutral multiplier or an empty name for an id nobody can place: a screen that
 * silently draws NORMAL for a type it does not know is a bug that survives to
 * production, and a screen that refuses to draw is one that gets fixed. */
#include "display.h"

#include "display_types.gen.h"

static int trap(const char **why, const char *msg)
{
    if (why)
        *why = msg;
    return MMO_TYPE_INVALID;
}

static int ok(const char **why, int value)
{
    if (why)
        *why = 0;
    return value;
}

static int in_range(int type)
{
    return type >= 0 && type < MMO_TYPE_COUNT;
}

/* The one message worth spelling out, because the id it refuses is the one a
 * reader will assume was an oversight. It is not: see display.h. */
static const char *const NO_EIGHTEENTH =
    "type: id past the eighteen slots this tree defines — the modern 18th type "
    "(Fairy) is in neither the engine, the 31914 client nor the server's tables, "
    "so there is nothing here to draw it from";

int mmo_display_type_count(void)
{
    return MMO_TYPE_COUNT;
}

const char *mmo_display_type_name(int type, const char **why)
{
    if (!in_range(type)) {
        trap(why, NO_EIGHTEENTH);
        return 0;
    }
    ok(why, type);
    return MMO_TYPE_NAME[type];
}

int mmo_display_type_matchup(int attack, int defend, const char **why)
{
    if (!in_range(attack) || !in_range(defend))
        return trap(why, NO_EIGHTEENTH);
    return ok(why, MMO_TYPE_MATCHUP[attack][defend]);
}

int mmo_display_type_matchup_dual(int attack, int defend1, int defend2, const char **why)
{
    int first, second;

    if (!in_range(attack) || !in_range(defend1))
        return trap(why, NO_EIGHTEENTH);
    if (defend2 != MMO_TYPE_NO_TYPE && !in_range(defend2))
        return trap(why, NO_EIGHTEENTH);

    first = MMO_TYPE_MATCHUP[attack][defend1];
    if (defend2 == MMO_TYPE_NO_TYPE || defend2 == defend1)
        return ok(why, first);

    /* Both factors are tenths, so the product carries one factor of ten too
     * many; dividing it back out is exact for every value the chart holds
     * (0, 5, 10, 20 — every product is a multiple of ten). */
    second = MMO_TYPE_MATCHUP[attack][defend2];
    return ok(why, first * second / MMO_TYPE_NEUTRAL);
}

int mmo_display_type_foresight_clears(int attack, int defend)
{
    int i;

    for (i = 0; i < MMO_TYPE_FORESIGHT_IMMUNITY_COUNT; i++) {
        if (MMO_TYPE_FORESIGHT_IMMUNITY[i][0] == attack
            && MMO_TYPE_FORESIGHT_IMMUNITY[i][1] == defend)
            return 1;
    }
    return 0;
}

/* origin: retail | mmo_display_type_from_wire — the compact type numbering is
 * 31914's own second id per type, read out of its type enum: `???` at -1, the
 * seventeen real types packed into 0..16 in the engine's order, and 17 spent on
 * NONE rather than on the type Gen 6 puts there */
int mmo_display_type_from_wire(int wire, const char **why)
{
    if (wire == MMO_TYPE_WIRE_MYSTERY)
        return ok(why, MMO_TYPE_MYSTERY);
    if (wire == MMO_TYPE_WIRE_NONE)
        return ok(why, MMO_TYPE_NO_TYPE);
    if (wire < 0 || wire >= MMO_TYPE_WIRE_NONE)
        return trap(why, NO_EIGHTEENTH);
    /* Below `???`'s slot the two numberings agree; above it the compact one is
     * short by exactly the slot `???` occupies. */
    return ok(why, wire < MMO_TYPE_MYSTERY ? wire : wire + 1);
}

int mmo_display_type_to_wire(int type, const char **why)
{
    if (type == MMO_TYPE_NO_TYPE)
        return ok(why, MMO_TYPE_WIRE_NONE);
    if (!in_range(type))
        return trap(why, NO_EIGHTEENTH);
    if (type == MMO_TYPE_MYSTERY)
        return ok(why, MMO_TYPE_WIRE_MYSTERY);
    return ok(why, type < MMO_TYPE_MYSTERY ? type : type - 1);
}

int mmo_display_effect_of(int tenths)
{
    if (tenths <= 0)
        return MMO_EFFECT_IMMUNE;
    if (tenths < MMO_TYPE_NEUTRAL)
        return MMO_EFFECT_RESISTED;
    if (tenths == MMO_TYPE_NEUTRAL)
        return MMO_EFFECT_NEUTRAL;
    return MMO_EFFECT_SUPER;
}
