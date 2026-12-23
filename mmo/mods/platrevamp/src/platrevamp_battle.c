/*
 * platrevamp_battle.c -- who supplies the battle scene's commands.
 *
 * THE WALL. A single-player battle computes and presents in one process. The
 * turn sequencer, the script VM and the damage arithmetic
 * (battle_controller_player.c, battle_script.c, battle_lib.c) decide what
 * happens; the scene (battle_display.c, healthbox.c, the BtlIOCmd_* handlers)
 * draws it. Between them the engine already has a real message protocol: every
 * BattleController_Emit*() builds a typed struct whose first byte is a
 * BATTLE_COMMAND_* opcode and hands it to one static SendMessage(), which in a
 * single-player fight copies it into a ring buffer the scene reads back. The
 * scene owns no authoritative state -- its healthbox HP is a display copy -- so
 * it is already a presenter. What it is not is a presenter that can be fed from
 * anywhere else: the only writer of that ring is the arithmetic sitting beside
 * it.
 *
 * SO THE SEAM GETS AN OWNER. This file is it. Every message crossing between
 * the two halves passes through platrevamp_battle_emit() before it is delivered,
 * and every command the scene executes is reported to platrevamp_battle_present()
 * as it is dispatched. That buys two things a name-reading of the sources
 * cannot: the stream a real fight actually produces, recorded per message with
 * its bytes carried verbatim, and a place to put a different message in.
 *
 * THE ARITHMETIC CAN STOP. platrevamp_battle_compute() sits at the top of
 * BattleContext_Main. Returning zero skips the turn sequencer, the script VM
 * and the damage arithmetic for that frame. The scene is still there -- the
 * application set it up -- and the same function is what feeds it: when the
 * engine's own IO queue is empty it hands the next message to
 * BattleController_SendMessage, which is SendMessage under another name, so
 * the ring, the enqueue and the presenter's clear all stay the engine's. A
 * source that runs dry while the arithmetic is stopped idles; the fight is no
 * longer being computed, so there is nothing to run out of step with.
 *
 *   PLATREVAMP_BATTLE_HALT=1         do not run the local arithmetic
 *
 * Without HALT a source still substitutes one-for-one, which is the check that
 * the bytes come from the file. With HALT the file (or platrevamp_battle_offer)
 * is the only writer.
 *
 * NOTHING IS INVENTED FROM A FIELD NAME. A record carries the message's bytes
 * as bytes; only the opcode (byte 0, which the engine's own dispatch indexes
 * on), the recipient and the battler are read out, because those three are what
 * the transport itself uses. Everything else is hex.
 *
 *   PLATREVAMP_BATTLE_TRACE=<path>   record the seam to this file
 *   PLATREVAMP_BATTLE_SOURCE=<path>  drive the scene from a recorded file
 *   PLATREVAMP_BATTLE_HALT=1         do not run the local arithmetic
 *
 * A trace is a text file, one record per line, versioned by its first line, and
 * every record has the same six fields:
 *
 *   platrevamp-battle 1
 *   emit <n> <recipient> <battler> <size> <hex>     a message that crossed SendMessage
 *   feed <n> <recipient> <battler> <size> <hex>     what was delivered instead
 *   pump <n> <recipient> <battler> <size> <hex>     delivered with no local emit
 *   present <n> <recipient> <battler> <size> <hex>  what the scene executed
 *
 * NOTHING HAPPENS WITHOUT ONE OF THOSE THREE VARIABLES. The hooks are compiled
 * into every build and are on every command of every fight, so their idle path
 * is a load and a branch, and none of the checks below -- which end in abort()
 * because a half-fed scene has no sane fallback -- can fire in a session that
 * did not ask to be measured. HALT alone stops the arithmetic and delivers
 * nothing; a source or an offer is what the scene then draws.
 */

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/battle/battle_controller.h"
#include "battle/battle_lib.h"
#include "battle/battle_system.h"

#include "../../../include/endpoint.h"

void BattleController_SendMessage(BattleSystem *battleSys, int recipient,
    int battler, void *message, u8 size);

/* The engine's own message buffer width (struct_defs/battler_data.h), which is
 * the ceiling on anything the scene can be handed. SendMessage carries its
 * size in a u8, so 255 is the real limit; a source line past either is a
 * malformed source rather than a big message. */
#define PLATREVAMP_BATTLE_MSG_MAX 255

/* A doubles fight has four battlers, which is the engine's own maximum, and the
 * ring between the halves is 4 KB of messages that are tens of bytes each. Both
 * are bounds rather than guesses: crossing either means the fight is a shape
 * this was not measured on, and is said out loud. */
#define PLATREVAMP_BATTLE_BATTLERS 4
#define PLATREVAMP_BATTLE_PENDING 32
#define PLATREVAMP_BATTLE_OFFER 32

static int sInit;
static int sHalt;
static FILE *sTrace;
static FILE *sSource;
static const char *sSourcePath;
static unsigned long sEmitSeq;
static unsigned long sFeedSeq;
static unsigned long sPumpSeq;
static unsigned long sPresentSeq;
static u8 sFeedBuf[PLATREVAMP_BATTLE_MSG_MAX];

static struct {
    u8 battler;
    u8 size;
    u8 bytes[PLATREVAMP_BATTLE_MSG_MAX];
} sOffer[PLATREVAMP_BATTLE_OFFER];
static int sOfferHead;
static int sOfferCount;

/* What was handed to each battler and not yet executed, so that a `present`
 * record can carry the message the scene acted on rather than only its opcode.
 * Per battler, because delivery is one ordered stream but execution is one
 * battler at a time: two battlers holding a message at once are executed in
 * battler order, not delivery order. */
static struct {
    u8 size;
    u8 command;
} sPending[PLATREVAMP_BATTLE_BATTLERS][PLATREVAMP_BATTLE_PENDING];
static int sPendingHead[PLATREVAMP_BATTLE_BATTLERS];
static int sPendingCount[PLATREVAMP_BATTLE_BATTLERS];

/* Commands each battler has been told to draw and has not reported finished.
 * The scene answers every command it executes with exactly one clear, sent when
 * the animation, message or menu it started is over, so this is zero exactly
 * when no such task is alive. A link battle whose opponent has left may only be
 * torn down then (platrevamp_link.c): each of those tasks holds a pointer into
 * the battle that the teardown frees. */
static int sDrawing[PLATREVAMP_BATTLE_BATTLERS];

void platrevamp_battle_scene_begin(void)
{
    memset(sDrawing, 0, sizeof sDrawing);
}

int platrevamp_battle_scene_busy(void)
{
    int i, busy = 0;

    for (i = 0; i < PLATREVAMP_BATTLE_BATTLERS; i++) {
        busy += sDrawing[i];
    }
    return busy;
}

/* Loud, and fatal. A scene fed half a stream draws a fight that never happened,
 * and the interesting failures here are all of that shape: a source recorded
 * from a different fight, a source that ran out, a message too wide for the
 * buffer the scene reads out of. None of those has a sane fallback. */
static void platrevamp_battle_fail(const char *why, const char *detail)
{
    fprintf(stderr, "platrevamp: battle seam -- %s", why);
    if (detail != NULL) {
        fprintf(stderr, " (%s)", detail);
    }
    fprintf(stderr, "\n");
    fflush(NULL);
    abort();
}

static void platrevamp_battle_init(void)
{
    const char *path;

    sInit = 1;

    path = getenv("PLATREVAMP_BATTLE_TRACE");
    if (path != NULL && path[0] != '\0') {
        sTrace = fopen(path, "w");
        if (sTrace == NULL) {
            platrevamp_battle_fail("cannot write the trace", path);
        }
        fprintf(sTrace, "platrevamp-battle 1\n");
    }

    path = platrevamp_dev_env("PLATREVAMP_BATTLE_SOURCE");
    if (path != NULL && path[0] != '\0') {
        char head[32];

        sSourcePath = path;
        sSource = fopen(path, "r");
        if (sSource == NULL) {
            platrevamp_battle_fail("cannot read the source", path);
        }
        if (fgets(head, sizeof head, sSource) == NULL
            || strncmp(head, "platrevamp-battle 1", 19) != 0) {
            platrevamp_battle_fail("the source is not a version 1 trace", path);
        }
        fprintf(stderr, "platrevamp: the battle scene is driven from %s\n", path);
    }

    if (!sHalt) {
        path = platrevamp_dev_env("PLATREVAMP_BATTLE_HALT");
        if (path != NULL && path[0] != '\0' && path[0] != '0') {
            sHalt = 1;
        }
    }
    if (sHalt) {
        fprintf(stderr, "platrevamp: the battle arithmetic is stopped\n");
    }
}

static void platrevamp_battle_record(const char *kind, unsigned long seq,
    int recipient, int battler, const u8 *bytes, int size)
{
    int i;

    if (sTrace == NULL) {
        return;
    }

    fprintf(sTrace, "%s %lu %d %d %d ", kind, seq, recipient, battler, size);
    for (i = 0; i < size; i++) {
        fprintf(sTrace, "%02x", bytes[i]);
    }
    fprintf(sTrace, "\n");
}

/*
 * The next message the source has for the scene, copied into sFeedBuf.
 *
 * Only `emit` records addressed to the client are read: a trace holds both
 * directions and both ends of a substitution, and the scene is fed by exactly
 * one of those four kinds. Everything else in the file is skipped, so a trace
 * recorded by a run that was itself being driven still works as a source.
 */
static int platrevamp_battle_next(int *recipient, int *battler)
{
    char line[8 + 2 * PLATREVAMP_BATTLE_MSG_MAX + 64];

    while (fgets(line, sizeof line, sSource) != NULL) {
        char kind[16];
        int rcpt, btlr, size, i, n;
        const char *hex;

        if (sscanf(line, "%15s %*u %d %d %d %n", kind, &rcpt, &btlr, &size, &n)
            != 4) {
            continue;
        }
        if (strcmp(kind, "emit") != 0 || rcpt != COMM_RECIPIENT_CLIENT) {
            continue;
        }
        if (size <= 0 || size > PLATREVAMP_BATTLE_MSG_MAX) {
            platrevamp_battle_fail("a source record is not a message this scene "
                                "can be handed", line);
        }

        hex = line + n;
        for (i = 0; i < size; i++) {
            unsigned byte;
            if (sscanf(hex + 2 * i, "%2x", &byte) != 1) {
                platrevamp_battle_fail("a source record is short of its bytes",
                    line);
            }
            sFeedBuf[i] = (u8)byte;
        }

        *recipient = rcpt;
        *battler = btlr;
        return size;
    }

    return 0;
}

/* Handed to a battler and not yet executed. */
static void platrevamp_battle_pend(int battler, const u8 *bytes, int size)
{
    int slot;

    if (battler < 0 || battler >= PLATREVAMP_BATTLE_BATTLERS) {
        platrevamp_battle_fail("a message is addressed to a battler this was "
                            "never measured on", NULL);
    }
    if (sPendingCount[battler] >= PLATREVAMP_BATTLE_PENDING) {
        platrevamp_battle_fail("a battler is holding more messages than the scene "
                            "has ever taken at once", NULL);
    }

    slot = (sPendingHead[battler] + sPendingCount[battler])
        % PLATREVAMP_BATTLE_PENDING;
    sPending[battler][slot].size = (u8)size;
    sPending[battler][slot].command = bytes[0];
    sPendingCount[battler]++;
}

/*
 * Every message between the battle's two halves, before it is delivered.
 *
 * Returns the size to deliver, and may repoint *message at a message of its
 * own. Zero means deliver nothing. The engine's SendMessage carries the size in
 * a u8 and the scene reads out of a 256-byte buffer, so a replacement is
 * bounded by both.
 */
int platrevamp_battle_emit(void *battleSys, int recipient, int battler,
    void **message, int size)
{
    const u8 *bytes = *(const u8 **)message;
    int fedSize, fedRecipient, fedBattler;

    (void)battleSys;

    if (recipient == COMM_RECIPIENT_QUEUE && battler >= 0
        && battler < PLATREVAMP_BATTLE_BATTLERS && sDrawing[battler] > 0) {
        sDrawing[battler]--;
    }

    if (!sInit) {
        platrevamp_battle_init();
    }
    if (sTrace == NULL && sSource == NULL) {
        return size;
    }

    platrevamp_battle_record("emit", sEmitSeq++, recipient, battler, bytes, size);

    /* HALT means this process is the writer, via SendMessage. Substituting
     * here would throw away the message we just decided to deliver. */
    if (sHalt || sSource == NULL || recipient != COMM_RECIPIENT_CLIENT) {
        if (recipient == COMM_RECIPIENT_CLIENT) {
            platrevamp_battle_pend(battler, bytes, size);
        }
        return size;
    }

    /* The local math's answer is discarded here: from this point the scene is
     * drawing what the source says, not what this process computed. */
    fedSize = platrevamp_battle_next(&fedRecipient, &fedBattler);
    if (fedSize == 0) {
        platrevamp_battle_fail("the source ran out with the fight still going",
            sSourcePath);
    }
    if (fedBattler != battler) {
        char detail[96];
        snprintf(detail, sizeof detail,
            "the source's next message is for battler %d, this one is for %d",
            fedBattler, battler);
        platrevamp_battle_fail("the source is out of step with the fight", detail);
    }

    platrevamp_battle_record("feed", sFeedSeq++, fedRecipient, fedBattler,
        sFeedBuf, fedSize);
    platrevamp_battle_pend(fedBattler, sFeedBuf, fedSize);

    *message = sFeedBuf;
    return fedSize;
}

/*
 * Every command the scene executes, as it is dispatched.
 *
 * This is the presentation half of the seam and the thing worth measuring: what
 * the scene did, rather than what something sent it. Two runs of the same fight
 * agree here or the fight was not the same fight -- which is what makes a
 * source-driven run checkable against a locally computed one.
 */
void platrevamp_battle_present(int battler, const void *data)
{
    const u8 *bytes = data;
    int slot, size;

    if (battler >= 0 && battler < PLATREVAMP_BATTLE_BATTLERS) {
        sDrawing[battler]++;
    }

    if (!sInit) {
        platrevamp_battle_init();
    }
    if (sTrace == NULL && sSource == NULL) {
        return;
    }
    if (battler < 0 || battler >= PLATREVAMP_BATTLE_BATTLERS) {
        platrevamp_battle_fail("the scene executed a command for a battler this "
                            "was never measured on", NULL);
    }

    /* Nothing reaches the scene except through the seam. If this fires, that
     * sentence is false and the measurement above it is worthless -- so it is
     * the check worth having, not a defensive one. */
    if (sPendingCount[battler] == 0) {
        platrevamp_battle_fail("the scene executed a command nothing delivered",
            NULL);
    }

    slot = sPendingHead[battler];
    sPendingHead[battler] = (slot + 1) % PLATREVAMP_BATTLE_PENDING;
    sPendingCount[battler]--;

    if (sPending[battler][slot].command != bytes[0]) {
        char detail[96];
        snprintf(detail, sizeof detail,
            "delivered %d, executed %d", sPending[battler][slot].command,
            bytes[0]);
        platrevamp_battle_fail("the scene executed a command out of the order it "
                            "was delivered in", detail);
    }

    size = sPending[battler][slot].size;
    platrevamp_battle_record("present", sPresentSeq++, COMM_RECIPIENT_CLIENT,
        battler, bytes, size);
}

static int platrevamp_battle_take_offer(int *battler)
{
    int slot, i;

    if (sOfferCount <= 0) {
        return 0;
    }

    slot = sOfferHead;
    sOfferHead = (slot + 1) % PLATREVAMP_BATTLE_OFFER;
    sOfferCount--;

    *battler = sOffer[slot].battler;
    for (i = 0; i < sOffer[slot].size; i++) {
        sFeedBuf[i] = sOffer[slot].bytes[i];
    }
    return sOffer[slot].size;
}

void platrevamp_battle_halt(int on)
{
    sHalt = on ? 1 : 0;
}

int platrevamp_battle_offer(int battler, const void *bytes, int size)
{
    const u8 *src = bytes;
    int slot, i;

    if (battler < 0 || battler >= PLATREVAMP_BATTLE_BATTLERS
        || bytes == NULL || size <= 0 || size > PLATREVAMP_BATTLE_MSG_MAX) {
        return -1;
    }
    if (sOfferCount >= PLATREVAMP_BATTLE_OFFER) {
        platrevamp_battle_fail("more commands were offered than the scene can "
                            "hold at once", NULL);
    }

    slot = (sOfferHead + sOfferCount) % PLATREVAMP_BATTLE_OFFER;
    sOffer[slot].battler = (u8)battler;
    sOffer[slot].size = (u8)size;
    for (i = 0; i < size; i++) {
        sOffer[slot].bytes[i] = src[i];
    }
    sOfferCount++;
    return 0;
}

/*
 * Whether the local arithmetic should run this frame.
 *
 * Zero means it should not, and this is then the place a message with no
 * local emit arrives: the engine's own IO queue is empty (the last command
 * the scene was handed has been cleared) so the next one from the source or
 * the offer queue goes through SendMessage. The fight idles when both are
 * empty -- that is not an error, because nothing here is computing a next
 * command the scene would have to keep up with.
 */
int platrevamp_battle_compute(void *inSys)
{
    BattleSystem *battleSys = inSys;
    BattleContext *ctx;
    int size, recipient, battler;

    if (!sInit) {
        platrevamp_battle_init();
    }
    if (!sHalt) {
        return 1;
    }

    ctx = BattleSystem_GetBattleContext(battleSys);
    if (ctx == NULL || !BattleIO_QueueIsEmpty(ctx)) {
        return 0;
    }

    recipient = COMM_RECIPIENT_CLIENT;
    battler = 0;
    size = 0;
    if (sSource != NULL) {
        /* A recording of a local fight includes the menus that asked the
         * player and the AI to pick. Those wait for an answer the arithmetic
         * would have produced. A source with the arithmetic stopped skips
         * them; an offer is not filtered, because a host that queued a
         * party menu means it. */
        while ((size = platrevamp_battle_next(&recipient, &battler)) > 0) {
            u8 op = sFeedBuf[0];
            if (op != BATTLE_COMMAND_SET_COMMAND_SELECTION
                && op != BATTLE_COMMAND_SHOW_MOVE_SELECT_MENU
                && op != BATTLE_COMMAND_SHOW_TARGET_SELECT_MENU
                && op != BATTLE_COMMAND_SHOW_BAG_MENU
                && op != BATTLE_COMMAND_SHOW_PARTY_MENU
                && op != BATTLE_COMMAND_SHOW_YES_NO_MENU
                && op != BATTLE_COMMAND_STOP_GAUGE_ANIMATION) {
                break;
            }
        }
    } else {
        size = platrevamp_battle_take_offer(&battler);
    }
    if (size <= 0) {
        return 0;
    }

    platrevamp_battle_record("pump", sPumpSeq++, COMM_RECIPIENT_CLIENT, battler,
        sFeedBuf, size);
    BattleController_SendMessage(battleSys, COMM_RECIPIENT_CLIENT, battler,
        sFeedBuf, (u8)size);
    return 0;
}
