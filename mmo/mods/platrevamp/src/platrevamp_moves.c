/*
 * platrevamp_moves.c -- what the engine asks about a move this game did not ship.
 *
 * Six things are indexed by a move id and every one of them stops at Shadow
 * Force on the cartridge: the 16-byte table, three text banks, the animation
 * scripts and the per-move battle stubs. tools/portmoves.py appends to all six
 * out of a Gen 5 cartridge, all of them or none, and this file is what the
 * engine asks before it indexes past 467. A move the package does not serve is
 * not handed to the engine at all (the seat drops it, the way it always did),
 * and the two places a move id reaches a script archive without going through
 * a seat -- the animation loader and the battle-stub jumps -- ask here and get
 * this game's own placeholder instead.
 *
 * THE AI TABLE IS THE ONE THING A FILL CANNOT GROW. battle_controller_player.c
 * slurps the whole move table into `aiContext.moveTable[MAX_MOVES]` with one
 * read from member 0, and the battle arithmetic reads move data out of that
 * copy through MOVE_DATA(). The copy is a struct member sized 468, so the patch
 * on include/battle/common.h routes MOVE_DATA past 467 to the entries below,
 * read from the appended members on first use. Without a fill it answers the
 * NONE entry, which is a move with no power and no effect.
 *
 * The count is asked once, lazily, like the species overlay: pc_modfs_boot has
 * run long before anything reads a move.
 */

#include <stdio.h>
#include <string.h>

#include "constants/moves.h"

#include "message_util.h"
#include "move_table.h"
#include "narc.h"
#include "pc_modfs.h"
#include "string_gf.h"

#include "../../../include/charcode.h"
#include "../../../include/move_port.h"

static void bind_once(void)
{
    static int bound;
    unsigned table, anim, seq;

    if (bound)
        return;
    bound = 1;
    table = pc_modfs_narc_file_count("poketool/waza/pl_waza_tbl.narc",
        (unsigned)MMO_MOVE_TABLE_ROM_MEMBERS);
    anim = pc_modfs_narc_file_count("wazaeffect/we.arc",
        (unsigned)MMO_MOVE_ANIM_ROM_MEMBERS);
    seq = pc_modfs_narc_file_count("battle/skill/waza_seq.narc",
        (unsigned)MMO_MOVE_SEQ_ROM_MEMBERS);
    mmo_move_port_set_members((int)table, (int)anim, (int)seq);
    printf("platrevamp: move overlay pl_waza_tbl=%u we=%u waza_seq=%u, moves to %d\n",
        table, anim, seq, mmo_move_port_max());
}

/* The last move the engine may be handed: 559 with a fill, 467 without. */
int platrevamp_move_max(void)
{
    bind_once();
    return mmo_move_port_max();
}

int platrevamp_move_served(unsigned move)
{
    bind_once();
    return mmo_move_port_is_served((int)move);
}

/* The member a script archive is read at for a move: the move itself when this
 * game ships it or a fill serves it, the engine's own empty placeholder
 * otherwise. */
int platrevamp_move_script_id(int move)
{
    bind_once();
    return mmo_move_port_script_id(move);
}

/* MOVE_DATA() past the AI table's last entry. `table` is the AI copy itself, so
 * everything this game ships is still read from where the engine put it. */
struct MoveTable *platrevamp_move_data(struct MoveTable *table, int move)
{
    static MoveTable ported[MMO_MOVE_PORT_LAST + 1 - MMO_MOVE_PORT_FIRST];
    static unsigned char loaded[MMO_MOVE_PORT_LAST + 1 - MMO_MOVE_PORT_FIRST];
    int index;

    if (move >= 0 && move < MAX_MOVES)
        return &table[move];
    if (!platrevamp_move_served((unsigned)move))
        return &table[MOVE_NONE];
    index = move - MMO_MOVE_PORT_FIRST;
    if (!loaded[index]) {
        NARC_ReadWholeMemberByIndexPair(&ported[index], NARC_INDEX_POKETOOL__WAZA__PL_WAZA_TBL, move);
        loaded[index] = 1;
    }
    return &ported[index];
}

/* What the engine actually reads for a ported move, through its own getters:
 * the table entry the battle and the summary screen read, and the name out of
 * the bank. tests/sprite_oracle_test.sh does not hold these; the fill's own
 * --check does, and this is the running binary agreeing with it. */
void platrevamp_moves_dump_ported(int move)
{
    String *name;
    charcode_t chars[32];
    char utf8[64];

    if (!platrevamp_move_served((unsigned)move) || move <= MMO_MOVE_LAST_SHIPPED)
        return;
    name = MessageUtil_MoveName((u32)move, HEAP_ID_SYSTEM);
    memset(chars, 0, sizeof chars);
    String_ToChars(name, chars, sizeof chars / sizeof chars[0]);
    String_Free(name);
    mmo_charcode_to_utf8((const mmo_charcode *)chars, utf8, sizeof utf8);
    printf("ported move %d type %u class %u power %u acc %u pp %u effect %u name %s\n", move,
        MoveTable_LoadParam(move, MOVEATTRIBUTE_TYPE),
        MoveTable_LoadParam(move, MOVEATTRIBUTE_CLASS),
        MoveTable_LoadParam(move, MOVEATTRIBUTE_POWER),
        MoveTable_LoadParam(move, MOVEATTRIBUTE_ACCURACY),
        MoveTable_LoadParam(move, MOVEATTRIBUTE_PP),
        MoveTable_LoadParam(move, MOVEATTRIBUTE_EFFECT),
        utf8);
}
