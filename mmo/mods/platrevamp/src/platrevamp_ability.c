/*
 * platrevamp_ability.c -- what an ability Gen 5 invented does in this game's battle.
 *
 * The engine's generated/abilities.h defines exactly 124 constants, ending at
 * ABILITY_BAD_DREAMS. Its battle code therefore has no case for anything past
 * 123 and no name to write one with -- so every one of the 41 abilities the
 * species port brought across was INERT here, and 64 of the 156 ported species
 * carry one as an ordinary ability. A Whimsicott's Prankster did nothing, a
 * Ferrothorn's Iron Barbs did nothing, and Reshiram's Turboblaze did nothing,
 * in the fights this client runs itself -- which is most of them, since a wild
 * or trainer battle is computed here and only reported to the server.
 *
 * This file is the answer to that, and platrevamp_ability_ids.h is where the ids
 * come from: generated out of codegen/gen5/enums.json, the same file the
 * server's Ability enum and mmo/src/display_data.gen.h are built from, so an
 * id means one thing in all three.
 *
 * EVERY FUNCTION HERE IS A PURE QUESTION, and that is deliberate. The engine's
 * battle is a big machine with a lot of state, and the way to add to it without
 * owning it is to answer a question at a site that already asks one. So each
 * patch is a clause added to a condition the engine already evaluates, in the
 * place it already evaluates it, and the arithmetic is the games' own: a
 * percentage applied by integer arithmetic in the order the engine applies its
 * own, because a different order rounds differently on the boundary.
 *
 * WHAT IS HERE, and each one sits at a site the engine already had:
 *
 *   Turboblaze, Teravolt   Battler_IgnorableAbility, beside Mold Breaker
 *   Prankster              the priority comparison in the turn order
 *   Sand Rush              the speed doubling beside Swift Swim and Chlorophyll
 *   Defeatist              the attack stat, beside Hustle and Guts
 *   Sheer Force            the move's power, in the same block
 *   Sand Force             the same
 *   Victory Star           the hit rate, beside Compound Eyes
 *   Wonder Skin            the same
 *   Iron Barbs             the on-hit trigger, sharing Rough Skin's whole case
 *   Big Pecks              the stat-drop refusal, beside Keen Eye and Hyper Cutter
 *
 * WHAT IS NOT, and why, so that "does nothing" can be told from "not written":
 *
 *   Moxie, Defiant, Justified, Weak Armor  each raises or lowers a stat with a
 *     message of its own, which is a battle SUBSCRIPT, and a subscript is script
 *     data in battle/skill/ rather than code. Reachable, and a data fill.
 *   Cursed Body, Mummy, Poison Touch       the same, and each needs an effect
 *     the engine has no subscript for at all (a disable, an ability swap, a
 *     status applied from the attacker's side rather than the defender's).
 *   Regenerator, Unnerve, Infiltrator, Overcoat  each needs a site this file
 *     does not reach yet: a switch-out hook, the berry check, the screen checks
 *     and the weather damage step. All four are ordinary work.
 *   Illusion                               needs the display layer, not the
 *     battle one: the monster is drawn and named as another party member until
 *     it is hit. It is the one of the 26 that is not a small change.
 *   Healer, Telepathy                      act only on an ALLY, and this client
 *     runs no double battles. Inert here is the correct answer, not a gap.
 *
 * The server's own turn engine answers the same question for the fights IT runs
 * (server.game/.../battle/AbilityTable.kt) and splits the same three ways. The
 * two lists do not match, and should not: this side has weather, status, items
 * and healing, and that side has none of them.
 */
#include "constants/battle.h"
#include "constants/pokemon.h"
#include "generated/abilities.h"
#include "generated/pokemon_types.h"

#include "../include/platrevamp_ability_ids.h"

/* Whether an ability turns the target's off for one hit, the way Mold Breaker
 * does. Gen 5 gave the two cover legendaries a spelling each of the same rule;
 * the engine's own check is a bare `!= ABILITY_MOLD_BREAKER`, so this is what
 * the patched one asks instead. */
int platrevamp_ability_breaks_mould(int ability)
{
    return ability == ABILITY_MOLD_BREAKER
        || ability == PLATREVAMP_ABILITY_TURBOBLAZE
        || ability == PLATREVAMP_ABILITY_TERAVOLT;
}

/* Sand Rush, beside Swift Swim and Chlorophyll. The caller has already decided
 * that the weather is being felt (Cloud Nine and Air Lock turn the whole block
 * off), so this answers only about the ability and the sand. */
int platrevamp_ability_speed_doubled_in_sand(int ability)
{
    return ability == PLATREVAMP_ABILITY_SAND_RUSH;
}

/* Prankster: a status move goes a priority band earlier. `is_status` is the
 * move's class, which the caller has; a move with power is untouched. */
int platrevamp_ability_priority_bonus(int ability, int is_status)
{
    if (ability == PLATREVAMP_ABILITY_PRANKSTER && is_status)
        return 1;
    return 0;
}

/* The percentage an ability puts on the attack stat, applied the way the
 * engine applies Hustle's and Guts': `stat * percent / 100`.
 *
 * Defeatist halves BOTH attack stats at half health or less, so this asks
 * about the health and not about the move's class. */
int platrevamp_ability_attack_percent(int ability, int cur_hp, int max_hp)
{
    if (ability == PLATREVAMP_ABILITY_DEFEATIST && max_hp > 0 && cur_hp * 2 <= max_hp)
        return 50;
    return 100;
}

/* The percentage an ability puts on the move's power.
 *
 * Sheer Force trades a move's rider for 30% more power, and `has_secondary` is
 * the move's own effect chance -- a move with none is untouched, which is why
 * this cannot be decided from the ability alone. Sand Force is the same 30% for
 * three types while sand is falling; `in_sand` is the caller's, because only it
 * knows whether the weather is being felt. */
int platrevamp_ability_power_percent(int ability, int move_type, int has_secondary, int in_sand)
{
    if (ability == PLATREVAMP_ABILITY_SHEER_FORCE && has_secondary)
        return 130;
    if (ability == PLATREVAMP_ABILITY_SAND_FORCE && in_sand
        && (move_type == TYPE_ROCK || move_type == TYPE_GROUND || move_type == TYPE_STEEL))
        return 130;
    return 100;
}

/* Whether Sheer Force has spent the rider it was paid for. The power and the
 * rider are decided at two different sites, so both ask. */
int platrevamp_ability_spends_secondary(int ability)
{
    return ability == PLATREVAMP_ABILITY_SHEER_FORCE;
}

/* The percentage the two sides' abilities put on the hit rate, applied the way
 * the engine applies Compound Eyes' and Hustle's. Victory Star is the user's
 * own accuracy in a single battle -- it raises its allies' too, and there are
 * no allies here. Wonder Skin drags a status move down to a coin flip and
 * leaves a move with power alone. */
int platrevamp_ability_accuracy_percent(int attacker_ability, int defender_ability, int is_status)
{
    int percent = 100;

    if (attacker_ability == PLATREVAMP_ABILITY_VICTORY_STAR)
        percent = percent * 110 / 100;
    if (defender_ability == PLATREVAMP_ABILITY_WONDER_SKIN && is_status)
        percent = percent * 50 / 100;
    return percent;
}

/* An ability answered as one of this game's own, for the on-hit switch alone.
 *
 * Iron Barbs is Rough Skin under another name -- an eighth of the attacker's
 * health for touching it -- so it takes that case, its message and its
 * subscript rather than a copy of all three. Anything else is itself.
 *
 * This is deliberately narrow: it renames an ability for ONE switch and not for
 * the battle, so nothing else in the engine can come to believe a Ferrothorn
 * has Rough Skin. Battler_Ability is still the truth everywhere else, which is
 * what the summary screen, the ability message and Mold Breaker all read. */
int platrevamp_ability_on_hit_as(int ability)
{
    if (ability == PLATREVAMP_ABILITY_IRON_BARBS)
        return ABILITY_ROUGH_SKIN;
    return ability;
}

/* Big Pecks, beside Keen Eye and Hyper Cutter: one stat the foe cannot lower.
 * The engine's own message for those two reads the ability off the monster, so
 * this one names itself correctly as soon as the ability name bank is filled
 * (tools/portabilities.py), with nothing to add here. */
int platrevamp_ability_blocks_stat_drop(int ability, int stat)
{
    return ability == PLATREVAMP_ABILITY_BIG_PECKS && stat == BATTLE_STAT_DEFENSE;
}
