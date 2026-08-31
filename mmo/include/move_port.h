#ifndef PLATREVAMP_MOVE_PORT_H
#define PLATREVAMP_MOVE_PORT_H

/* move_port.h — where a fill put the moves this game did not ship.
 *
 * The server's move table runs to Black's 559 and this game's to Shadow Force,
 * 467. A move id past that is an index into six things the cartridge stops
 * short of -- the 16-byte table, three text banks, the animation script archive
 * and the per-move battle stub archive -- and tools/portmoves.py appends to all
 * six out of a Gen 5 cartridge, all of them or none. This file is the bound
 * both halves of the client agree on: idmap.h NAMES every move to 559, and the
 * questions below say whether one past 467 is actually SERVED, off the live
 * counts of the three archives a fill grows.
 *
 * The archives do not stop at 468: the table carries three dummies past Shadow
 * Force and the two script archives thirty-three placeholders each, and the
 * engine's own MAX_MOVES is 468 regardless. A fill writes over those, so "grew"
 * means "reached 560", not "is bigger than the cartridge's".
 *
 * The placeholder is real and useful: member 468 of both script archives is the
 * engine's own do-nothing animation and do-nothing stub, and a Gen 5 move the
 * package does not serve plays exactly that rather than reading past the end.
 */

#define MMO_MOVE_LAST_SHIPPED       467   /* MOVE_SHADOW_FORCE */
#define MMO_MOVE_PORT_FIRST         468   /* MOVE_HONE_CLAWS, on both wires */
#define MMO_MOVE_PORT_LAST          559   /* MOVE_FUSION_BOLT */
#define MMO_MOVE_PLACEHOLDER        468   /* the engine's own empty script, in the ROM */

#define MMO_MOVE_TABLE_ROM_MEMBERS  471   /* poketool/waza/pl_waza_tbl.narc */
#define MMO_MOVE_ANIM_ROM_MEMBERS   501   /* wazaeffect/we.arc */
#define MMO_MOVE_SEQ_ROM_MEMBERS    501   /* battle/skill/waza_seq.narc */
#define MMO_MOVE_PORT_MEMBERS       (MMO_MOVE_PORT_LAST + 1)

/* The live counts, as the fused plugin measured them at boot. Never below the
 * cartridge's own. */
void mmo_move_port_set_members(int table, int anim, int seq);
int mmo_move_port_table_members(void);

/* The last move the client will hand the engine: 559 when all three archives
 * reach 560, 467 otherwise. A fill is all three or none. */
int mmo_move_port_max(void);
int mmo_move_port_is_served(int move);

/* The member the two script archives should be read at for a move: the move
 * itself when this game ships it or a fill serves it, the placeholder otherwise.
 * The engine's script loaders ask this before they read. */
int mmo_move_port_script_id(int move);

#endif
