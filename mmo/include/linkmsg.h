/* linkmsg.h -- what a duel's other side may put into this side's engine.
 *
 * A link battle's messages are the engine's own bytes, and the engine reads
 * them the way a DS read another DS: the recipient, the battler and the length
 * are taken off the wire and used as array indexes and a copy count, and a
 * command byte picks a row of a function table (battle_controller.c's
 * BattleController_RecvCommMessage, battle_io_command.c's sBattleCommands).
 * None of that is checked there, and the wire here is another person's
 * program. So a message off the wire is held to this before it is queued. */
#ifndef PLATREVAMP_LINKMSG_H
#define PLATREVAMP_LINKMSG_H

#include "mmo.h"

/* BattleMessageInfo: recipient u8, battler u8, size u16 (little-endian). */
#define MMO_LINK_MSG_HEADER   4
#define MMO_LINK_MSG_BODY_MAX 255 /* the engine sends the size through a u8 */

/* enum BattleCommRecipient */
#define MMO_LINK_TO_SERVER 0 /* an answer, for the side that computes */
#define MMO_LINK_TO_CLIENT 1 /* a command, for the side that presents */
#define MMO_LINK_TO_QUEUE  2 /* "I have finished that command" */

/* A duel is one against one, so there are two battlers and two net ids. The
 * engine allocates no third battler for one, and a pointer to it is NULL. */
#define MMO_LINK_BATTLERS 2
/* One past BATTLE_COMMAND_CLEAR_MESSAGE_BOX, the last row of sBattleCommands. */
#define MMO_LINK_COMMANDS 67

/* Nonzero when `data` is one whole message the engine can be handed. `from` is
 * the sender's net id: 0 computes the fight and is the only side with commands
 * to give, and a side can only report its own commands finished. */
int mmo_link_message_ok(const u8 *data, int len, int from);

#endif
