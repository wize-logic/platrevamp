/* platrevamp_contest_link.c — four real players in one Super Contest.
 *
 * A Super Contest against the engine's own rivals needs nothing from this file
 * and never did: `Contest_StartCommSync` and `Contest_IsSyncState` both return
 * immediately when `isLinkContest` is false, so the visual round, the dance
 * round, the acting round and the final scoring all run out of overlays 17 and
 * 22 without a wire. `CONTEST_MODE_LINK` is the one mode that wants a group,
 * and this is the group: two to four players, with this server between them.
 *
 * WHAT THE MODE ACTUALLY WANTS, MEASURED RATHER THAN GUESSED. `contest/comm.c`
 * registers the contest's own sixteen-entry command table through
 * `CommCmd_Init`, based at command 22; fourteen are live, and the round
 * overlays add two of those themselves. The barriers are `CommTiming` sync
 * numbers 0, 2, 3, 4, 5-18 (the comm task) and 19-26 (the lobby's own
 * bytecode). One command is capped at 1024 bytes -- `Contest_GetCommRecvBuffer` asserts it
 * and reassembles into `Contest.commRecvBuffers[4][1024]` -- and the widest real one is
 * the recorded Chatot cry at 1,005. Nothing above that pipe changes here.
 *
 * THE SAME SHAPE AS THE UNDERGROUND AND THE TRADE TABLE, WITH ONE DIFFERENCE.
 * Those two are one console talking to itself or to one other; a contest is up
 * to four, and that changes exactly two things. A barrier is passed when EVERY
 * seated player has announced it rather than when the other one has, and a
 * delivered command has to carry its sender, because `CommCmd_Callback` takes a
 * net id and four parties cannot infer it the way two can. The server stamps
 * the sender on every frame it relays, so this file never has to believe one.
 *
 * LOOPBACK IS PART OF THIS PIPE, THE SAME WAY IT IS PART OF A LINK BATTLE'S,
 * AND FOR ONCE THE HANDLERS SAY SO OUTRIGHT. On a DS a system receives its own
 * broadcast, and the contest's fourteen handlers are written around that in two
 * ways that cannot be worked around from outside them. Every one of them
 * increments `Contest.numMessagesReceived`, and the comm task's own state machine steps only
 * when `numMessagesReceived >= connectionCount` (contest/manager.c, states 3, 7, 11, 15 and 19) --
 * so a client that never hears itself counts one short for ever. And four of
 * them fill a per-seat slot indexed by the NET ID rather than by anything in the
 * payload -- `Contest_RecvHostElectionData` (the seed and leader exchange, which then reads all
 * `connectionCount` entries to pick the leader), `ov17_02252CEC`, `sub_02095C98`
 * -- and nothing anywhere fills this client's own. The engine does not
 * pre-fill: `Contest_SendHostElectionData`, `Contest_SendMon` and `Contest_SendPhoto` send and do
 * nothing else.
 *
 * This was measured rather than reasoned about, twice on 2026-09-10: with the
 * relay strictly outbound, two seats reached `Contest_SetUpLinkContest` and both
 * sat in its comm task for as long as they were given, which is a hang with no
 * error in it on either side. Feeding a send back locally, at the queue, is what
 * the DS does and what platrevamp_link.c already does for a duel; the server still
 * does not echo, because a round trip would only add latency to a frame this
 * client already has. Writing a slot with what is already in it is idempotent,
 * so the earlier worry about overwriting our own contestant does not arise --
 * the bytes are the ones we just sent.
 *
 * AND DELIVERY WAITS FOR ROOM, BECAUSE A RADIO SPACED ITSELF AND A SOCKET DOES
 * NOT. The DS handed over at most one packet per console per frame, and every
 * step kept its place in line by that alone. Over the internet several arrive in
 * one frame, or none for ten, and one message lost is a contest that never ends:
 * nobody asks for it again. Three places counted on the spacing.
 *   - The opening's four-in-a-row broadcasts. A follower steps on "one or more
 *     arrived" and zeroes the count, so two in a frame are one step short.
 *   - The rounds' mailbox, one message per seat, emptied one per frame. A second
 *     message from the same seat was copied over the first.
 *   - The rounds themselves. Nothing makes the seats start one together, so a
 *     quick seat's first message reached a slow one still leaving the last.
 * So a command is held until what it goes into is free (src/contestq.c), and each
 * seat says which round it has entered, on the barrier channel under numbers the
 * engine does not use, so what it sends can be kept for that round. A seat whose
 * client is too old to say so is taken at its word as before.
 *
 * TWO OR THREE PLAYERS ARE AS GOOD AS FOUR. `Contest_SetUpLinkContest` sets
 * `npcCount = CONTEST_NUM_PARTICIPANTS - connectionCount`, so the engine fills
 * the empty places with its own rivals and a lobby never has to hold anyone
 * waiting for a fourth.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/heap.h"
#include "contest/manager.h"
#include "field/field_system.h"
#include "field_script_context.h"
#include "field_system.h"
#include "generated/vars_flags.h"
#include "heap.h"
#include "save_player.h"
#include "savedata.h"
#include "script_manager.h"
#include "trainer_info.h"

#include "../../../include/charcode.h"
#include "../../../include/client.h"
#include "../../../include/contestq.h"
#include "../../../include/endpoint.h"

/* communication_system.c: the engine's own delivery into the command table
 * registered for whatever scene is up. */
extern void CommCmd_Callback(int netId, int cmd, int size, void *data);
extern int CommCmd_PacketSizeOf(int cmd);
/* unk_02032798.c, via mods/platrevamp/patches: whether the table that is up has
 * a handler for `cmd`, which is a byte another player's client chose. */
extern int platrevamp_comm_cmd_known(int cmd);
/* The same patch: what the table's handlers are handed, a Contest here. */
extern void *platrevamp_comm_cmd_param(void);

/* pc/src/pc_lab.c: the running field, for the one thing this file needs off the
 * save -- this player's own TrainerInfo, which the engine asks for by net id
 * like any other seat's. */
extern FieldSystem *pc_lab_field_system(void);

/* platrevamp_heap.c: HEAP_ID_COMMUNICATION, which the radio would have made and
 * nothing here does. `Contest_SetUpLinkContest` registers the contest's own
 * command table through `CommCmd_Init`, which allocates its manager from that
 * heap the first time it is asked -- so without one every seat died on the
 * frame the group was set up, inside the SDK's expanded heap and nowhere near
 * the contest. The size is the one comm_manager.c uses for the field's own link
 * modes. */
extern int platrevamp_comm_heap_take(u32 size);
extern void platrevamp_comm_heap_put(void);

#define CONTEST_COMM_HEAP 0x7080

#define PACKET_SIZE_VARIABLE (-1)

static platrevamp_client *s_client;
static int s_pipe;                  /* a contest is seated and the pipe is up */
static int s_seat;                  /* this client's own net id */
static int s_humans;
static int s_gone[MMO_CONTEST_SEATS];

/* What has arrived and is waiting for the engine to have room for it, our own
 * sends included (contestq.h). Copies: the engine hands a pointer into its own
 * stack or into a static it is about to reuse. */
static mmo_contestq s_q;
static int s_asked;                 /* the queue request is out, seat not yet in */

/* Whether the contest's own command table is registered yet.
 *
 * `CommCmd_Callback` asserts on a NULL command manager, so a peer's command
 * delivered between the seat arriving and `Contest_Init` running would trap
 * rather than be dropped -- and the seat is what every client acts on at the
 * same moment, so that window is a race between machines rather than a
 * theoretical one. There is no way to ask the engine whether the table is up,
 * but there is a sound local answer: `Contest_InitCommCommands` registers it inside
 * `Contest_SetUpLinkContest`, before the comm task that does any sending or any
 * barrier. So the first time this client sends or announces a barrier, the
 * table is up. Until then a delivery waits in the queue. */
static int s_table_up;

/* A seat entering a round says so as barrier CONTEST_ROUND_SYNC plus the round's
 * number, which is the engine's own Contest.activeAppID plus one. The engine's
 * barriers stop at 26. */
#define CONTEST_ROUND_SYNC 32

static int s_round;                 /* the round this client is in or last was */
static int s_round_idle;            /* frames since that round's loop last ran */
static const u8 *s_mailbox;         /* that round's four "full" flags */
static int s_asked_frames;          /* frames the lobby's script has been waiting */

/* PLATREVAMP_CONTEST_TRACE=1: one line per command out, per command in and per
 * barrier. A contest that stops has nothing to say for itself otherwise -- both
 * seats simply sit there -- and which command was last exchanged is the whole
 * answer. Off by default; a running contest sends a few hundred of these. */
static int trace_on(void)
{
    static int on = -1;

    if (on < 0) {
        const char *v = platrevamp_dev_env("PLATREVAMP_CONTEST_TRACE");
        on = (v != NULL && v[0] != '\0' && v[0] != '0');
    }
    return on;
}

/* Below, beside the rest of the receiving half; declared here because a send
 * feeds itself back through it. */
static void contest_queue(int from, const u8 *frame, int len);

/* How long the door waits before giving up on the queue. The lobby holds a
 * short group for twenty seconds before starting with whoever it has, so this
 * has to be comfortably past that; what it is really for is the case the server
 * cannot answer at all -- a dropped frame, a session that went away -- because
 * the alternative is a player standing at the desk with the script paused and
 * no input that reaches them. At 60 frames a second this is a minute. */
#define CONTEST_ASK_FRAMES 3600

/* The barriers: one marker per seat per sync number, and the released number.
 *
 * A single "last number seat i announced" loses one. A peer passes a barrier
 * the frame this client announces it, arms the next and announces that, and
 * both can land before the engine next asks -- so the number it is waiting on
 * has been overwritten and its `Contest_IsSyncState` never comes true again.
 * The DS does not lose it because a release is an event there rather than a
 * comparison made afresh: net id 0 collects each seat's number and broadcasts
 * the one every connected seat has reached, and each system latches that in a
 * single `syncState` that nothing clears. This is the same thing locally -- a
 * mark per number, kept, and `s_sync_state` set the moment every seat still
 * here has marked it.
 *
 * Keeping a mark is only safe because nothing arms a number twice: the comm
 * task's own state machine walks 5 through 18 once each (its one loop turns
 * back on a step with no barrier in it), and the contest scripts arm 0, 3, 4
 * and 19 through 26 once each. */
static u8 s_sync_bits[MMO_CONTEST_SEATS][32];
static int s_sync_state = -1;

/* A TrainerInfo per seat, answered to CommInfo_TrainerInfo. The name and the
 * gender are real; the story-cleared and national-dex bits are not, and the
 * server-side comment beside the seat payload says why filling them is a change
 * to the join seat rather than to this file. They pick which of the engine's own
 * rivals fill the seats no human took, so what it costs is nothing in a contest
 * of four. Everything else the engine exchanges over its own commands once the
 * contest is running. */
static TrainerInfo *s_peer_info[MMO_CONTEST_SEATS];

void platrevamp_contest_link_attach(platrevamp_client *c)
{
    s_client = c;
}

/* ---- the shims' first question ------------------------------------------ */

int platrevamp_contest_pipe_up(void)
{
    return s_pipe;
}

int platrevamp_contest_net_id(void)
{
    return s_pipe ? s_seat : -1;
}

/* The engine sweeps the eight slots asking this, and a barrier stops waiting
 * for a seat it answers false for -- which is the engine's own way of hearing
 * that a console left, and is why a seat that has gone stays a "no" rather than
 * disappearing. */
int platrevamp_contest_player_connected(int netId)
{
    if (!s_pipe || netId < 0 || netId >= s_humans)
        return 0;
    return !s_gone[netId];
}

int platrevamp_contest_connected(void)
{
    return s_pipe ? s_humans : 0;
}

int platrevamp_contest_queued(int cmd)
{
    return s_pipe && mmo_contestq_has(&s_q, cmd);
}

/* ---- sending ------------------------------------------------------------- */

/* How wide one command's body is. The fixed-size senders pass no length and the
 * command table is what knows it; asked here rather than inside the queue
 * because the frame that goes out needs the same answer. */
static int contest_body_size(int cmd, const void *data, int size)
{
    if (size == 0 && data != NULL) {
        size = CommCmd_PacketSizeOf(cmd);
        if (size == PACKET_SIZE_VARIABLE)
            size = 0;
    }
    return size;
}

/* One command out. The command id leads the payload, which is how the relay
 * carries a whole command without the server having to know the table. */
int platrevamp_contest_send(int cmd, const void *data, int size)
{
    u8 frame[1 + MMO_CONTEST_DATA_MAX];

    if (!s_pipe || s_client == NULL)
        return 0;
    size = contest_body_size(cmd, data, size);
    /* The engine tries again next frame, which is what a full radio told it to. */
    if (mmo_contestq_full(&s_q))
        return 0;
    if (size < 0 || size + 1 > (int)sizeof frame) {
        printf("platrevamp: contest — command %d is %d bytes, past this pipe's"
               " %d\n", cmd, size, (int)sizeof frame - 1);
        return 0;
    }
    s_table_up = 1;
    frame[0] = (u8)cmd;
    if (size > 0 && data != NULL)
        memcpy(frame + 1, data, (size_t)size);
    if (platrevamp_client_contest_send(s_client, MMO_CONTEST_KIND_DATA, frame,
                                    size + 1) != 0) {
        printf("platrevamp: contest — command %d (%d bytes) would not send\n",
               cmd, size);
        return 0;
    }
    if (trace_on())
        printf("platrevamp: contest trace — out cmd %d, %d byte(s)\n", cmd, size);
    /* And back to ourselves, because a console hears its own broadcast and the
     * handlers count on it -- see the head of this file. Queued rather than
     * dispatched here: the pump takes the queue's length before it delivers, so
     * this lands on the NEXT frame, which is where the radio would have put it
     * and where a handler that sends from inside a handler expects it. */
    contest_queue(s_seat, frame, size + 1);
    return 1;
}

/* ---- the barrier --------------------------------------------------------- */

static void sync_mark(int seat, int no)
{
    if (seat >= 0 && seat < MMO_CONTEST_SEATS)
        s_sync_bits[seat][(no & 0xFF) >> 3] |= (u8)(1u << (no & 7));
}

static int sync_marked(int seat, int no)
{
    if (seat < 0 || seat >= MMO_CONTEST_SEATS)
        return 0;
    return (s_sync_bits[seat][(no & 0xFF) >> 3] >> (no & 7)) & 1;
}

/* Released once every seat still here has announced this number. A seat that
 * left is one the engine has already been told to stop waiting for. */
static void sync_release(int no)
{
    int i;

    for (i = 0; i < s_humans; i++) {
        if (s_gone[i])
            continue;
        if (!sync_marked(i, no))
            return;
    }
    s_sync_state = no & 0xFF;
}

/* Every barrier this client has armed, re-run. Called when a seat goes away,
 * because the one it was the last holdout for releases now or never; ascending,
 * so what is left standing is the highest number that has come through. */
static void sync_release_all(void)
{
    int i;

    for (i = 0; i < 256; i++)
        if (sync_marked(s_seat, i))
            sync_release(i);
}

/* 1 when this barrier is ours, so the engine's own CommTiming stays out of it:
 * its state block is not allocated in this port and touching it would be a null
 * dereference rather than a fallback. */
int platrevamp_contest_sync_start(int syncNo)
{
    u8 tag;

    if (!s_pipe)
        return 0;
    s_table_up = 1;
    if (trace_on())
        printf("platrevamp: contest trace — barrier %d armed\n", syncNo);
    sync_mark(s_seat, syncNo);
    tag = (u8)syncNo;
    if (s_client != NULL)
        platrevamp_client_contest_send(s_client, MMO_CONTEST_KIND_SYNC, &tag, 1);
    /* The others may already be sitting on this one, in which case the barrier
     * is passed the moment it is armed. */
    sync_release(syncNo);
    return 1;
}

/* 1 / 0 when this barrier is ours, -1 when it is not. */
int platrevamp_contest_sync_state(int syncState)
{
    if (!s_pipe)
        return -1;
    return s_sync_state == (syncState & 0xFF) ? 1 : 0;
}

/* ---- who the others are -------------------------------------------------- */

/* Answered to CommInfo_TrainerInfo while a contest is up. NULL for a seat that
 * is not one, which is what the engine reads as an empty place. */
TrainerInfo *platrevamp_contest_trainer_info(int netId)
{
    if (!s_pipe || netId < 0 || netId >= s_humans)
        return NULL;
    if (netId == s_seat) {
        FieldSystem *fs = pc_lab_field_system();

        if (fs == NULL || fs->saveData == NULL)
            return NULL;
        return SaveData_GetTrainerInfo(fs->saveData);
    }
    return s_peer_info[netId];
}

static void peers_free(void)
{
    int i;

    for (i = 0; i < MMO_CONTEST_SEATS; i++) {
        if (s_peer_info[i] != NULL) {
            Heap_Free(s_peer_info[i]);
            s_peer_info[i] = NULL;
        }
    }
}

/* Build a TrainerInfo for one peer out of what the seat carried. Only the two
 * answers the contest reads before it starts are real; the name is put in
 * because the engine's own text does ask for one in a few places, and the rest
 * is left at the zeroes TrainerInfo_Init leaves. */
static void peer_seat(int seat, const platrevamp_contest *ct)
{
    TrainerInfo *info = TrainerInfo_New(HEAP_ID_FIELD2);
    mmo_charcode name[TRAINER_NAME_LEN + 2];
    size_t k;

    if (info == NULL)
        return;
    TrainerInfo_Init(info);
    for (k = 0; k < sizeof name / sizeof name[0]; k++)
        name[k] = MMO_CHAR_EOS;
    mmo_utf8_to_charcode(ct->contestant[seat].name, name, TRAINER_NAME_LEN + 1);
    TrainerInfo_SetName(info, name);
    TrainerInfo_SetGender(info, ct->contestant[seat].gender ? 1 : 0);
    s_peer_info[seat] = info;
}

/* ---- the seat and the teardown ------------------------------------------- */

void platrevamp_contest_link_reset(void)
{
    peers_free();
    mmo_contestq_reset(&s_q);
    s_pipe = 0;
    s_asked = 0;
    s_asked_frames = 0;
    s_table_up = 0;
    s_round = 0;
    s_round_idle = 0;
    s_mailbox = NULL;
    s_seat = 0;
    s_humans = 0;
    memset(s_gone, 0, sizeof s_gone);
    memset(s_sync_bits, 0, sizeof s_sync_bits);
    s_sync_state = -1;
}

/* The server seated this client. Everything below the pipe is the engine's from
 * here: `Contest_SetUpLinkContest` asks how many of us there are and which one
 * this is, and every question it asks after that comes back through this file. */
int platrevamp_contest_link_open(void)
{
    const platrevamp_contest *ct;
    int i;

    if (s_client == NULL)
        return 0;
    ct = platrevamp_client_contest(s_client);
    if (ct == NULL || !ct->valid)
        return 0;
    if (s_pipe)
        return 1;

    if (!platrevamp_comm_heap_take(CONTEST_COMM_HEAP))
        return 0;

    platrevamp_contest_link_reset();
    s_seat = ct->seat;
    s_humans = ct->humans;
    for (i = 0; i < s_humans; i++)
        if (i != s_seat)
            peer_seat(i, ct);
    s_pipe = 1;
    printf("platrevamp: link contest %d up — seat %d of %d, rank %d type %d\n",
           ct->session_id, ct->seat, ct->humans, ct->rank, ct->type);
    return 1;
}

void platrevamp_contest_link_close(void)
{
    if (!s_pipe)
        return;
    printf("platrevamp: link contest down (%d command(s) dropped)\n", s_q.dropped);
    /* Say so, rather than letting the session carry the seat. Nothing else
     * does: the connection outlives the contest, so a server told nothing holds
     * this seat until the player logs out -- and the seats that did report are
     * waiting on it before the result can be taken. */
    if (s_client != NULL)
        platrevamp_client_contest_leave(s_client);
    platrevamp_contest_link_reset();
    platrevamp_comm_heap_put();
}

/* The contest is over, called from the lobby's own teardown command
 * (scrcmd_contests.c's ScrCmd_EndContest, via the patch beside this file) while
 * the Contest is still allocated.
 *
 * TWO THINGS HAPPEN HERE AND BOTH MATTER. The placements go up, because this
 * client computed the whole contest from the relayed inputs and the server
 * takes the vector only when every seat reports the same one -- nothing else
 * would ever send it, so without this a link contest would run and settle
 * nothing. And the pipe comes DOWN, because while it is up it answers for the
 * whole comm layer: CommSys_IsInitialized says yes, every send routes here and
 * CurNetId is a contest seat, so a pipe left standing after one contest would
 * quietly take the Underground and the trade table with it for the rest of the
 * session.
 *
 * A contestant index is a seat: Contest_SetUpLinkContest sets
 * playerContestantID to the net id, so results is in seat order. */
void platrevamp_contest_link_ended(void *contestVoid)
{
    const Contest *contest = contestVoid;
    u8 placement[MMO_CONTEST_SEATS];
    int i;

    if (!s_pipe) {
        /* An official or practice contest, which never had a pipe. */
        return;
    }
    if (contest == NULL || s_client == NULL) {
        platrevamp_contest_link_close();
        return;
    }
    for (i = 0; i < s_humans && i < MMO_CONTEST_SEATS; i++)
        placement[i] = contest->data.results[i].contestPlacement;
    if (s_humans >= 2) {
        printf("platrevamp: link contest ended — this seat placed %d\n",
               placement[s_seat] + 1);
        platrevamp_client_contest_result(s_client, placement, s_humans);
    }
    platrevamp_contest_link_close();
}

/* ---- receiving ----------------------------------------------------------- */

static void contest_queue(int from, const u8 *frame, int len)
{
    int was = s_q.dropped;

    mmo_contestq_push(&s_q, from, frame, len);
    if (was == 0 && s_q.dropped > 0)
        printf("platrevamp: contest — the command queue is full; this client"
               " is no longer running the same contest\n");
}

/* Called by each round's own loop, every frame it runs, with its mailbox flags.
 * The first call of a round is this seat entering it, which the others are told
 * so that what follows can be told from what came before. */
void platrevamp_contest_round(const void *contestVoid, const u8 *mailbox)
{
    const Contest *contest = contestVoid;
    int round = contest->activeAppID + 1;
    u8 tag = (u8)(CONTEST_ROUND_SYNC + round);

    if (!s_pipe || !contest->isLinkContest)
        return;
    s_mailbox = mailbox;
    s_round_idle = 0;
    if (round == s_round)
        return;
    s_round = round;
    mmo_contestq_enter(&s_q, s_seat, round);
    if (s_client != NULL)
        platrevamp_client_contest_send(s_client, MMO_CONTEST_KIND_SYNC, &tag, 1);
    if (trace_on())
        printf("platrevamp: contest trace — round %d entered\n", round);
}

/* One frame of the contest, taken off the wire. Called every frame a contest is
 * up, before the engine's own tick, so a barrier the engine is about to ask
 * about has already been told what the others said. */
void platrevamp_contest_link_pump(void)
{
    mmo_contest_comm msg;
    mmo_contestq_msg m;
    mmo_contestq_gate gate;
    const Contest *contest;

    if (!s_pipe || s_client == NULL)
        return;

    /* Left in the client's own queue once this one is nearly full, rather than
     * taken out and dropped. */
    while (!mmo_contestq_near_full(&s_q)
           && platrevamp_client_contest_recv(s_client, &msg)) {
        switch (msg.kind) {
        case MMO_CONTEST_KIND_DATA:
            contest_queue(msg.seat, msg.data, msg.len);
            break;
        case MMO_CONTEST_KIND_SYNC:
            if (msg.len < 1)
                break;
            if (msg.data[0] > CONTEST_ROUND_SYNC
                && msg.data[0] <= CONTEST_ROUND_SYNC + MMO_CONTESTQ_ROUND_LAST) {
                mmo_contestq_enter(&s_q, msg.seat,
                                   msg.data[0] - CONTEST_ROUND_SYNC);
                break;
            }
            sync_mark(msg.seat, msg.data[0]);
            sync_release(msg.data[0]);
            break;
        case MMO_CONTEST_KIND_LEAVE:
            if (msg.seat >= 0 && msg.seat < MMO_CONTEST_SEATS) {
                s_gone[msg.seat] = 1;
                sync_release_all();
            }
            printf("platrevamp: contest — seat %d left\n", msg.seat);
            break;
        default:
            break;
        }
    }

    /* Nothing is delivered until the contest's own command table is up; see
     * s_table_up. The queue is deep enough to hold the opening exchange, which
     * is one command per seat. */
    if (!s_table_up)
        return;

    /* The round's loop runs once a frame after this. When it has stopped, its
     * mailbox is about to be freed or already has been. */
    if (s_mailbox != NULL && ++s_round_idle > 1)
        s_mailbox = NULL;

    contest = platrevamp_comm_cmd_param();
    gate.round = s_round;
    gate.mailbox = s_mailbox;
    gate.count = contest != NULL ? &contest->numMessagesReceived : NULL;

    /* One frame's delivery. What a handler sends waits for the next frame, which
     * is where the DS would have put it. */
    mmo_contestq_begin(&s_q);
    while (mmo_contestq_next(&s_q, &gate, &m)) {
        if (trace_on())
            printf("platrevamp: contest trace — in cmd %d from seat %d, %d"
                   " byte(s)\n", m.cmd, m.from, m.len);
        if (!platrevamp_comm_cmd_known(m.cmd)) {
            printf("platrevamp: contest refused command %d from seat %d\n",
                   m.cmd, m.from);
            continue;
        }
        CommCmd_Callback(m.from, m.cmd, m.len, m.data);
        if (!s_pipe)
            return; /* a handler tore the contest down under us */
    }
}

/* ---- the door ------------------------------------------------------------ *
 *
 * The Contest Hall's own bytecode asks for a group through the two comm-club
 * script commands, and the scrcmd.c patch beside this file hands both of them
 * here when the type is a contest. Retail's distinction between joining a group
 * and becoming its leader is a wireless one and means nothing to a queue, so
 * both do the same thing: ask, then wait for a seat.
 */

/* The engine's own comm-club return codes, which the lobby's script branches
 * on: 0 keeps waiting, 1 is the player backing out, 2 is a group, 3 is an
 * error. Restated rather than pulling generated/comm_club_ret_codes.h in for
 * four names. */
#define CONTEST_CLUB_WAIT   0
#define CONTEST_CLUB_CANCEL 1
#define CONTEST_CLUB_OK     2
#define CONTEST_CLUB_ERROR  3

/* COMM_TYPE_CONTEST. */
#define CONTEST_COMM_TYPE 8

static int platrevamp_contest_club_start(int commType, int contestType,
                                      int contestRank, int partySlot)
{
    if (commType != CONTEST_COMM_TYPE)
        return 0;   /* not a contest: the engine's own comm club has it */
    if (s_client == NULL) {
        printf("platrevamp: contest — no session, so no link contest\n");
        return 0;   /* and with no server there is nothing to ask */
    }
    if (platrevamp_client_contest_queue(s_client, contestRank, contestType,
                                     partySlot) != 0) {
        printf("platrevamp: contest — the queue request would not send\n");
        return 0;
    }
    s_asked = 1;
    s_asked_frames = 0;
    printf("platrevamp: contest — asked for a rank %d type %d link contest with"
           " party slot %d\n", contestRank, contestType, partySlot);
    return 1;
}

/* Polled every frame while the lobby's script waits. The pipe comes up the
 * moment a seat arrives, so the script's own branch is what starts the contest
 * from there. */
static int platrevamp_contest_club_result(void)
{
    const platrevamp_contest *ct;

    if (!s_asked)
        return CONTEST_CLUB_ERROR;
    if (s_client == NULL)
        return CONTEST_CLUB_ERROR;
    ct = platrevamp_client_contest(s_client);
    if (ct == NULL)
        return CONTEST_CLUB_ERROR;
    if (ct->valid) {
        s_asked = 0;
        if (!platrevamp_contest_link_open())
            return CONTEST_CLUB_ERROR;
        return CONTEST_CLUB_OK;
    }
    if (!ct->queued) {
        /* Neither queued nor seated: the server refused, and said so. Backing
         * out is what the lobby's script calls a cancel, and it puts the player
         * back on the "join or lead" menu rather than printing an error. */
        s_asked = 0;
        return CONTEST_CLUB_CANCEL;
    }
    /* Still waiting, and the belt under the refusal above: a server that cannot
     * answer at all must not leave the script paused forever. */
    if (++s_asked_frames > CONTEST_ASK_FRAMES) {
        s_asked = 0;
        printf("platrevamp: contest — no answer to the queue request in %d"
               " frames; giving the desk back\n", CONTEST_ASK_FRAMES);
        platrevamp_client_contest_cancel(s_client);
        return CONTEST_CLUB_ERROR;
    }
    return CONTEST_CLUB_WAIT;
}

/* The two script commands themselves. Retail's pair open the DS communication
 * club, "join a group" or "become the leader", and wait for a wireless
 * group to form. This client's group is its server and its queue, so for a
 * contest both mean the same thing: ask to be put in one, and wait for a seat.
 * Everything either side of them is the lobby's own bytecode, unchanged,
 * including the yes/no in front and the branch on the code that comes back.
 *
 * The party slot the player already registered is in VAR_MAP_LOCAL_0x02: the
 * lobby's script picks the Pokemon BEFORE it forms the group
 * (Contests_OfficialContestRegisterMon runs before Contests_OfficialContestStart),
 * so by the time either command runs there is a monster chosen. */
static BOOL contest_club_poll(ScriptContext *ctx)
{
    u16 *destVar = FieldSystem_GetVarPointer(ctx->fieldSystem, ctx->data[0]);
    int code = platrevamp_contest_club_result();

    if (code == CONTEST_CLUB_WAIT) {
        return FALSE;
    }

    *destVar = code;
    return TRUE;
}

/* TRUE when this client took the door, so the retail comm club stays out of it. */
BOOL platrevamp_contest_club_take(ScriptContext *ctx, int commType, int contestType,
    int contestRank, u16 destVarID)
{
    u16 *slotVar = FieldSystem_GetVarPointer(ctx->fieldSystem, VAR_MAP_LOCAL_0x02);
    int slot = slotVar != NULL ? (int)*slotVar : 0;

    if (!platrevamp_contest_club_start(commType, contestType, contestRank, slot)) {
        return FALSE;
    }

    ctx->data[0] = destVarID;
    ScriptContext_Pause(ctx, contest_club_poll);
    return TRUE;
}
