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
 * WHAT IT DOES NOT DO YET. The local arithmetic still runs and still paces the
 * fight; what it no longer does is decide what the scene draws. With a source
 * attached the message the scene receives is the one from the source, not the
 * one the local math computed, and the local one is discarded. Stopping the
 * arithmetic from running at all is a larger cut -- the same code sets the
 * battle up, so nothing can enter a fight without it -- and it is not this
 * file's job. Until then a source must supply one message per local message, in
 * order, which is why the source runs dry loudly rather than silently.
 *
 * NOTHING IS INVENTED FROM A FIELD NAME. A record carries the message's bytes
 * as bytes; only the opcode (byte 0, which the engine's own dispatch indexes
 * on), the recipient and the battler are read out, because those three are what
 * the transport itself uses. Everything else is hex.
 *
 *   PLATREVAMP_BATTLE_TRACE=<path>   record the seam to this file
 *   PLATREVAMP_BATTLE_SOURCE=<path>  drive the scene from a recorded file
 *
 * A trace is a text file, one record per line, versioned by its first line, and
 * every record has the same six fields:
 *
 *   platrevamp-battle 1
 *   emit <n> <recipient> <battler> <size> <hex>     the local math's message
 *   feed <n> <recipient> <battler> <size> <hex>     what was delivered instead
 *   present <n> <recipient> <battler> <size> <hex>  what the scene executed
 *
 * NOTHING HAPPENS WITHOUT ONE OF THOSE TWO VARIABLES. The hooks are compiled
 * into every build and are on every command of every fight, so their idle path
 * is a load and a branch, and none of the checks below -- which end in abort()
 * because a half-fed scene has no sane fallback -- can fire in a session that
 * did not ask to be measured.
 */

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/battle/battle_controller.h"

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

static int sInit;
static FILE *sTrace;
static FILE *sSource;
static const char *sSourcePath;
static unsigned long sEmitSeq;
static unsigned long sFeedSeq;
static unsigned long sPresentSeq;
static u8 sFeedBuf[PLATREVAMP_BATTLE_MSG_MAX];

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

    path = getenv("PLATREVAMP_BATTLE_SOURCE");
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

    if (!sInit) {
        platrevamp_battle_init();
    }
    if (sTrace == NULL && sSource == NULL) {
        return size;
    }

    platrevamp_battle_record("emit", sEmitSeq++, recipient, battler, bytes, size);

    if (sSource == NULL || recipient != COMM_RECIPIENT_CLIENT) {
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
