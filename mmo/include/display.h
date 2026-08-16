#ifndef PLATREVAMP_DISPLAY_H
#define PLATREVAMP_DISPLAY_H
/* display.h — the tables a screen reads, as opposed to the rules a server runs.
 *
 * A server-authoritative client still has to *draw* things the server decides,
 * and drawing needs data the packets do not carry: what a type is called, and
 * how hard one type hits another so a move can be coloured before it is picked.
 * Neither is a rule. The server decides what the move did; this decides what
 * the player was shown while choosing it.
 *
 * The type table is the engine's, measured rather than assumed: eighteen slots,
 * seventeen types plus TYPE_MYSTERY (`???`) at 9, numbered by the engine's
 * generated/pokemon_types.txt, spelled by its own res/text/pokemon_type_names.json
 * and related by the sparse chart in src/battle/battle_lib.c. tools/gen_display_types.py
 * flattens all three into display_types.gen.h, and the decompiled 31914 client
 * carries the same chart in dense form — its own eighteen-wide row per type —
 * which agrees with the engine's on every one of the 324 cells. Two programs
 * derived it independently and got the same table, so this one is not a guess.
 *
 * THE EIGHTEENTH TYPE IS NOT HERE, AND NOT BECAUSE NOBODY LOOKED. There is no
 * source for it in this tree. The engine has seventeen types and `???`. The
 * 31914 client has the same seventeen and the same `???` — it is a pre-Fairy
 * build, and the modern compact numbering's slot 17, where Fairy sits from Gen 6
 * on, is spent on its NONE ("this field holds no type"). The server's own tables
 * are read from decompilations that are all older still. So every candidate
 * encoding for Fairy in this repository is either absent or already occupied,
 * and the honest answer is a trap: mmo_display_type_name() refuses id 18 with a
 * reason that says so, rather than returning a name nothing here can justify.
 * mmo/DISPLAY.md is the register of what else has no source.
 *
 * The trap contract is idmap.h's. A value with no verified correspondence
 * returns MMO_TYPE_INVALID and, when `why` is non-NULL, points `*why` at a
 * static reason string; on success `*why` is set to NULL. MMO_TYPE_INVALID is
 * never a drawable type — a caller MUST treat it as a hard error. */
#include "mmo.h"

/* The tables themselves are src/display_types.gen.h, which this deliberately
 * does not pull in: a caller wants the answers below, not eighteen rows of
 * multipliers in its translation unit. The suite includes it directly, because
 * comparing the generated grid with a second program's copy of it is the whole
 * point of that check. */

/* Never a type id. Returned on a trap, alongside the reason. */
#define MMO_TYPE_INVALID (-1)

/* Not a trap: the 31914 client's wire numbering has a value for "this field
 * holds no type", which the engine — where every species carries two type
 * slots and a mono-typed one repeats itself — has no id for. A caller that
 * meets this draws nothing, it does not fail. */
#define MMO_TYPE_NO_TYPE (-2)

/* The retail client numbers types twice: once as the engine does (its own enum
 * ordinal, which is what indexes its effectiveness rows) and once compactly,
 * with `???` pulled out to -1 so the seventeen real types are 0..16 and NONE
 * takes 17. The compact one is what its packets carry, so a server that speaks
 * 31914's protocol speaks this numbering and the conversion below is required
 * before any table here is indexed. */
#define MMO_TYPE_WIRE_MYSTERY (-1) /* the compact id 31914 gives `???` */
#define MMO_TYPE_WIRE_NONE    17   /* the compact id 31914 gives "no type" */

int mmo_display_type_count(void);

/* The engine's own on-screen spelling, or a trap. Uppercase, as the engine's
 * text bank stores it; the ??? slot is spelled "???". */
const char *mmo_display_type_name(int type, const char **why);

/* The multiplier in tenths: 0 immune, 5 resisted, 10 neutral, 20 super
 * effective. Traps on either id. This is the chart and only the chart —
 * abilities, items, weather and Foresight are the server's rules. */
int mmo_display_type_matchup(int attack, int defend, const char **why);

/* The same against a two-type defender, multiplied out and still in tenths, so
 * 40 is a quadruple and 0 an immunity. Pass MMO_TYPE_NO_TYPE for `defend2` when
 * the defender has one type; passing the same id twice is the engine's own way
 * of saying it and gives the same answer. */
int mmo_display_type_matchup_dual(int attack, int defend1, int defend2, const char **why);

/* Whether this cell is one of the two immunities Foresight clears. The rules
 * are the server's — a caller draws with this, it does not decide with it. */
int mmo_display_type_foresight_clears(int attack, int defend);

/* 31914's compact wire id to an engine type id, and back. `wire` 17 answers
 * MMO_TYPE_NO_TYPE with no reason set; anything the client cannot place traps. */
int mmo_display_type_from_wire(int wire, const char **why);
int mmo_display_type_to_wire(int type, const char **why);

/* The four buckets a screen actually colours by. Derived from a multiplier in
 * tenths, so a quadruple and a double are both SUPER — the number is what the
 * caller prints, this is what it tints. */
enum mmo_display_effect {
    MMO_EFFECT_IMMUNE = 0,
    MMO_EFFECT_RESISTED,
    MMO_EFFECT_NEUTRAL,
    MMO_EFFECT_SUPER
};
int mmo_display_effect_of(int tenths);

#endif /* PLATREVAMP_DISPLAY_H */
