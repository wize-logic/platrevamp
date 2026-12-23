/*
 * platrevamp_link.c -- PvP as the engine's own link battle, with this server as
 * the wire.
 *
 * A PvP fight used to be a server-side turn engine whose events this client
 * drew onto a *wild* encounter: the opponent's lead monster stood there alone,
 * the arithmetic was Kotlin's, and nothing about it was a trainer battle. The
 * engine already has the real thing. BATTLE_TYPE_LINK is a fight between two
 * systems where one of them (net id 0) runs the whole simulation and the other
 * presents the message stream it emits -- the same 67-opcode stream BATTLE.md
 * describes, over a transport instead of a ring buffer. Both screens are real
 * battle screens, with both trainers, both parties, the VS intro and the
 * result screen, because they ARE the engine's.
 *
 * WHAT THE ENGINE WANTS, AND WHAT IT GETS HERE. The DS transport is a wireless
 * stack: CommSys owns a net id, a connected count, a send ring and a set of
 * command handlers, and CommTiming owns a barrier both systems step through.
 * None of that is up in this port and none of it is being brought up. What the
 * *battle* uses of it is four questions and one pipe:
 *
 *   - which net id am I          CommSys_CurNetId()
 *   - how many of us are there   CommSys_ConnectedCount()
 *   - send these bytes           CommSys_SendData(23, ...) in sub_0207ACB4
 *   - deliver those bytes        the cmd-23 handler in unk_0207A6DC.c
 *   - line the two of us up      CommTiming_StartSync / _IsSyncState
 *
 * This file answers all five, and the four patches beside it are the calls
 * into these answers. Everything above the pipe is untouched engine: the
 * message layout, the ring, the enqueue/dequeue bookkeeping, who computes and
 * who presents, and the fact that a message is broadcast and each side filters
 * it. What crosses is not interpreted here, but what the PEER sent is held to
 * the shape the engine assumes (linkmsg.h) before it is queued: the engine
 * takes its array indexes and its copy length straight off these bytes.
 *
 * LOOPBACK IS PART OF THE PIPE. On a DS, a system receives its own broadcast:
 * that is how the computing half's messages reach its own scene at all. So a
 * send here is queued twice -- once to the peer over the socket, once onto our
 * own inbound queue -- and both are delivered from the same FIFO, one per
 * battle frame, which is the rate the engine's own SysTask pair works at. The
 * two sources keep their own order, which is all the engine needs: a client
 * command stream has one writer and so does each battler's answer.
 *
 * NO PARTY IS ROLLED. Both clients build BOTH parties, from the same two sets
 * of server records -- ours from the mirror we already hold, theirs from the
 * seat packet. So every value that decides a number must come off the record
 * or off the record's id, never off the RNG: platrevamp_link_build_mon derives
 * the personality from the monster's server id and bends it to the nature the
 * server holds, derives the OT id from the same and bends it to the shiny bit,
 * and writes the IVs, EVs, friendship, ability, form, moves, PP and HP as
 * sent. Two clients seating the same record get the same monster, byte for
 * byte, or the half that computes and the half that presents are drawing two
 * different fights.
 *
 * NOTHING IS WRITTEN BACK. The engine does not persist a link battle: its own
 * FieldTask_LinkEncounter updates the Pokedex and nothing else, so HP and PP
 * spent here are spent for the scene only. This file keeps that rule rather
 * than inventing one, so the only thing a finished duel reports is the result
 * mask, and the server records that.
 */

#include <stdio.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/heap.h"
#include "encounter.h"
#include "field/field_system.h"
#include "field_battle_data_transfer.h"
#include "field_system.h"
#include "charcode_util.h"
#include "heap.h"
#include "party.h"
#include "pokemon.h"
#include "save_player.h"
#include "savedata.h"
#include "struct_defs/trainer.h"
#include "trainer_info.h"

#include "../../../include/charcode.h"
#include "../../../include/species_port.h"
#include "../../../include/client.h"
#include "../../../include/idmap.h"
#include "../../../include/linkmsg.h"

/* platrevamp_moves.c: a move past Shadow Force is one only a fill serves. */
extern int platrevamp_move_served(unsigned move);

/* encounter.c, via mods/platrevamp/patches: the link-battle door, minus the party
 * order menu and the FieldTask a script would have supplied. */
extern void platrevamp_encounter_new_vs_link(FieldSystem *fs, FieldBattleDTO *dto);

/* unk_0207A6DC.c, via mods/platrevamp/patches: the cmd-23 handler by another
 * name, so a delivered blob lands in the engine's own client ring. */
extern void platrevamp_link_battle_deliver(void *battleSys, const void *data, int size);

/* unk_0207A6DC.c, via mods/platrevamp/patches: what the DS does when the link
 * goes away mid-fight -- stop both transport tasks and tell the battle to end
 * its wait. Without it a peer that walks out leaves the other player inside a
 * scene waiting for messages that are not coming. */
extern void platrevamp_link_battle_abort(void *battleSys);

/* platrevamp_battle.c: how much of what the scene was told to draw is still
 * being drawn. */
extern void platrevamp_battle_scene_begin(void);
extern int platrevamp_battle_scene_busy(void);

/* One queued blob. The width is the engine's own ceiling: a BattleMessageInfo
 * (4 bytes) plus a body whose size rides in a u8. */
#define LINK_MSG_MAX  (4 + 255)
#define LINK_QUEUE    32

/* Frames the scene has to have been still for before a fight cut short is taken
 * down. The first command reports itself finished while the flash it starts is
 * still running, and the panel slides and palette fades report to nobody; the
 * flash is the longest of them at a little over a second. */
#define LINK_SETTLE_FRAMES 120

static struct {
    int len;
    u8  data[LINK_MSG_MAX];
} s_in[LINK_QUEUE];
static int s_in_head;
static int s_in_count;
static int s_in_dropped;

static int s_active;        /* a link battle is seated */
static int s_net_id;        /* 0 computes the fight, 1 presents it */
static int s_scene;         /* the encounter task is up */
static int s_saw_child;
static int s_result;        /* the engine's result mask, latched */
static int s_reported;
static platrevamp_client *s_client;
static FieldBattleDTO *s_dto;
static void *s_battle_sys;

/* CommTiming, as the two of us. The DS semantics are: my number is broadcast,
 * and the barrier is "state" once every system has reported the same one --
 * and it STAYS that number afterwards, which is why the same tag can be
 * stepped through twice (the VS intro and the result screen both use 62). */
static int s_sync_mine = -1;
static int s_sync_peer = -1;
static int s_sync_state = -1;
static int s_peer_gone;
static int s_still;         /* frames the scene has been still since */

/* ------------------------------------------------------------------ *
 * What the engine asks
 * ------------------------------------------------------------------ */

int platrevamp_link_battle_active(void)
{
    return s_active;
}

/* < 0 when no link battle is up, so CommSys_CurNetId keeps its own answer. */
int platrevamp_link_battle_net_id(void)
{
    return s_active ? s_net_id : -1;
}

/* 0 when no link battle is up. Two, otherwise: the engine counts *clients*,
 * and both of them are one. */
int platrevamp_link_battle_connected(void)
{
    return s_active ? 2 : 0;
}

void platrevamp_link_battle_attach(void *battleSys)
{
    s_battle_sys = battleSys;
    s_still = 0;
    platrevamp_battle_scene_begin();
}

/* Ends the wait of the attached battle, once. The transport's two tasks free
 * their state as they stop, and the battle keeps its pointers to it, so telling
 * the same battle twice would write into freed memory. */
static void link_end_scene(void)
{
    void *battleSys = s_battle_sys;

    s_battle_sys = NULL;
    if (battleSys != NULL)
        platrevamp_link_battle_abort(battleSys);
}

/* Asked by the battle's own loop on every frame after its wait has ended: may
 * the scene be taken down yet?
 *
 * On a DS a dropped link resets the console, so the engine never had to take a
 * battle down from the middle. Here the player goes back to the field, and
 * whatever was on screen when the opponent left -- an animation, a line of text,
 * the command menu -- is a task still drawing into that battle. Nothing new can
 * start, because the transport is already stopped, so it is a matter of letting
 * the last one finish; an open menu finishes when the player picks from it. */
int platrevamp_link_battle_may_close(int opened)
{
    if (!s_active)
        return 1;
    if (platrevamp_battle_scene_busy() > 0) {
        s_still = 0;
        return 0;
    }
    /* A fight that ran to its end has nothing left moving. */
    if (opened && !s_peer_gone)
        return 1;
    return ++s_still > LINK_SETTLE_FRAMES;
}

static void link_push(const void *data, int size)
{
    int slot;

    if (size <= 0 || size > LINK_MSG_MAX) {
        printf("platrevamp: link battle refused a %d-byte message\n", size);
        s_in_dropped++;
        return;
    }
    if (s_in_count >= LINK_QUEUE) {
        /* The presenter has stopped draining. Saying so is the whole of what
         * can be done: the fight the two halves are in is no longer the same
         * fight, and a silently dropped message would look like a fight that
         * simply went quiet. */
        s_in_dropped++;
        return;
    }
    slot = (s_in_head + s_in_count) % LINK_QUEUE;
    s_in[slot].len = size;
    memcpy(s_in[slot].data, data, (size_t)size);
    s_in_count++;
}

/* The pipe. Returns 1 when the engine may advance its read cursor, which is
 * the contract CommSys_SendData had. */
int platrevamp_link_battle_send(const void *data, int size)
{
    if (!s_active || data == NULL || size <= 0)
        return 0;
    if (size > LINK_MSG_MAX) {
        printf("platrevamp: link battle will not send a %d-byte message\n", size);
        return 0;
    }
    /* Our own copy first, so this engine's stream keeps its order regardless
     * of what the socket does with the peer's. */
    link_push(data, size);
    if (s_client != NULL)
        platrevamp_client_link_send(s_client, MMO_LINK_KIND_MESSAGE, data, size);
    return 1;
}

/* Called from the engine's own client-ring drain, and only when that ring is
 * empty: one message at a time is the rate the DS transport worked at and the
 * rate the reader consumes at, so the ring never has to hold a backlog. */
void platrevamp_link_battle_pump(void *battleSys)
{
    int slot;

    if (!s_active || s_in_count <= 0 || battleSys == NULL)
        return;
    slot = s_in_head;
    s_in_head = (s_in_head + 1) % LINK_QUEUE;
    s_in_count--;
    platrevamp_link_battle_deliver(battleSys, s_in[slot].data, s_in[slot].len);
}

/* The fight is over, from the side that computed it. On a DS this is comm
 * command 22, broadcast to every system including the sender (loopback), and
 * each system's handler ends its main loop. Here the same two deliveries are
 * made by hand: the peer gets an ENDWAIT blob and this side runs the handler
 * directly. Returns 1 when handled, 0 when no link battle is up (so the
 * caller's CommSys path keeps its own behaviour). */
int platrevamp_link_battle_end_fight(void *battleSys)
{
    if (!s_active)
        return 0;
    if (!s_peer_gone && s_client != NULL)
        platrevamp_client_link_send(s_client, MMO_LINK_KIND_ENDWAIT, NULL, 0);
    /* The fight is over, so the transport is: nothing sends or delivers past
     * this point, and the BattleSystem dies with the application while the
     * result screen is still up. Holding the pointer across that window let a
     * peer-left notice abort a freed battle -- measured as a crash on the
     * first fought duel. */
    (void)battleSys;
    link_end_scene();
    return 1;
}

/* Returns 1 when this barrier is ours, so the engine's own CommTiming stays
 * out of it (its state block is not allocated in this port and touching it
 * would be a null dereference, not a fallback). */
int platrevamp_link_sync_start(int syncNo)
{
    u8 tag;

    /* The trade scene's barriers are the pipe's (platrevamp_trade.c). */
    {
        extern int platrevamp_trade_sync_start(int syncNo);

        if (platrevamp_trade_sync_start(syncNo))
            return 1;
    }
    if (!s_active)
        return 0;
    s_sync_mine = syncNo;
    /* A barrier with one participant left is a barrier already passed. */
    if (s_peer_gone || s_sync_mine == s_sync_peer)
        s_sync_state = syncNo;
    tag = (u8)syncNo;
    if (s_client != NULL)
        platrevamp_client_link_send(s_client, MMO_LINK_KIND_SYNC, &tag, 1);
    return 1;
}

/* 1 / 0 when this barrier is ours, -1 when it is not. */
int platrevamp_link_sync_state(int syncState)
{
    {
        extern int platrevamp_trade_sync_state(int syncState);
        int tradeSync = platrevamp_trade_sync_state(syncState);

        if (tradeSync >= 0)
            return tradeSync;
    }
    if (!s_active)
        return -1;
    if (s_peer_gone)
        return 1;
    return s_sync_state == syncState ? 1 : 0;
}

/* ------------------------------------------------------------------ *
 * Seating a monster the other client will seat identically
 * ------------------------------------------------------------------ */

/* A 64-bit id folded to 32 bits. Any stable mixing does; this one is
 * splitmix64's finaliser, which spreads consecutive ids (the server hands them
 * out in sequence) across the whole range, so the OT id a link battle gives a
 * monster does not correlate with the order monsters were caught in. */
static u32 link_mix(s64 id, u32 salt)
{
    u64 z = (u64)id + 0x9E3779B97F4A7C15ULL + (u64)salt * 0xBF58476D1CE4E5B9ULL;

    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    z = z ^ (z >> 31);
    return (u32)(z ^ (z >> 32));
}

/* Build one battle monster from one server record, with nothing rolled.
 *
 * `species` has already crossed the id map; a record the map cannot name is
 * refused by the caller rather than drawn as some other monster.
 *
 * The personality is the record's own: the word the engine rolled when the
 * monster was caught, which the record has carried ever since and which the
 * server reads its nature out of (`seed % 25`). Gen 4 keeps the nature, the
 * ability and the gender nowhere else, so this is what makes the monster the
 * other player sees the monster its owner sees. It is a function of the record
 * alone, so both halves of the link build the same one. */
static int link_build_mon(Pokemon *mon, const platrevamp_party_mon *m)
{
    u32 pid, otid, otlo, x;
    int i;

    if (m->species == 0 || m->egg)
        return 0;

    pid = m->seed;

    /* OT id: derived, then bent to the shiny bit. Gen 4 has no shiny flag --
     * a monster is shiny when the two halves of the OT id and the two halves
     * of the personality xor below 8 -- so the record's flag is expressed by
     * choosing the high half. The OT id is not the player's own and that is
     * deliberate: it has to be a function of the record alone, or the two
     * clients would build the same monster two different ways, and in a link
     * battle it costs nothing (the obedience check returns early on
     * BATTLE_TYPE_LINK and a link battle awards no experience). */
    otlo = link_mix(m->id, 2) & 0xFFFF;
    x = otlo ^ (pid >> 16) ^ (pid & 0xFFFF);
    otid = ((m->shiny ? x : (x ^ 0x8000u)) << 16) | otlo;

    {
        /* The other side's record can name a species this build's tables do
         * not hold; the seat's bound applies to a foe exactly as to our own
         * party (platrevamp_encounter.c). */
        extern int platrevamp_species_seat_live(int wire);

        if (!platrevamp_species_seat_live(m->species))
            return 0;
    }

    Pokemon_Init(mon);
    Pokemon_InitWith(mon, (u16)mmo_species_port_engine_id(m->species),
                     m->level < 1 ? 1 : (m->level > 100 ? 100 : m->level),
                     INIT_IVS_RANDOM, TRUE, pid, OTID_SET, otid);

    /* Experience over the level, so a monster sits where its record sits
     * rather than at the bottom of its level. */
    if (m->xp > 0) {
        u32 exp = (u32)m->xp;
        Pokemon_SetValue(mon, MON_DATA_EXPERIENCE, &exp);
    }
    for (i = 0; i < 6; i++) {
        u32 iv = m->iv[i] > 31 ? 31 : m->iv[i];
        u32 ev = m->ev[i];

        Pokemon_SetValue(mon, MON_DATA_HP_IV + i, &iv);
        Pokemon_SetValue(mon, MON_DATA_HP_EV + i, &ev);
    }
    {
        u32 friendship = (u32)(m->friendship < 0 ? 0
                               : (m->friendship > 255 ? 255 : m->friendship));
        Pokemon_SetValue(mon, MON_DATA_FRIENDSHIP, &friendship);
    }
    /* What it is carrying. A link battle is where a held item matters most --
     * a Choice Band or a Focus Sash decides the fight, and both clients build
     * the monster from the same record, so both write the same item. */
    {
        u16 held = m->held_item_engine;

        Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &held);
    }
    if (m->form > 0) {
        u32 form = (u32)m->form;
        Pokemon_SetValue(mon, MON_DATA_FORM, &form);
    }
    /* Ability. Slot 2 is the hidden ability, which Gen 4 has no concept of;
     * the record already says the client cannot draw it, so the monster fights
     * on its first ordinary one and the mismatch is named out loud rather than
     * silently becoming the second. */
    {
        u32 first = SpeciesData_GetSpeciesValue(m->species, SPECIES_DATA_ABILITY_1);
        u32 second = SpeciesData_GetSpeciesValue(m->species, SPECIES_DATA_ABILITY_2);
        u32 want = first;

        if (m->ability_slot == 1 && second != 0)
            want = second;
        else if (m->ability_unrenderable)
            printf("platrevamp: link battle: %s has a hidden ability the engine"
                   " cannot draw; fighting on its first\n",
                   m->nickname[0] ? m->nickname : "a monster");
        Pokemon_SetValue(mon, MON_DATA_ABILITY, &want);
    }
    for (i = 0; i < 4; i++) {
        if (m->move[i] == 0 || !platrevamp_move_served(m->move[i]))
            continue;
        Pokemon_ResetMoveSlot(mon, m->move[i], (u8)i);
        if (m->move_pp[i] != 0) {
            u8 pp = m->move_pp[i];
            Pokemon_SetValue(mon, MON_DATA_MOVE1_PP + i, &pp);
        }
    }
    /* The name its trainer typed, and the trainer who typed it. Both are on
     * the wire in both directions, so both clients write the same two. */
    if (m->nickname[0] != '\0') {
        mmo_charcode nick[MON_NAME_LEN + 4];
        size_t k;

        for (k = 0; k < (size_t)(MON_NAME_LEN + 4); k++)
            nick[k] = MMO_CHAR_EOS;
        mmo_utf8_to_charcode(m->nickname, nick, MON_NAME_LEN + 1);
        Pokemon_SetValue(mon, MON_DATA_NICKNAME_AND_FLAG, nick);
    }
    if (m->ot[0] != '\0') {
        mmo_charcode ot[TRAINER_NAME_LEN + 4];
        size_t k;

        for (k = 0; k < (size_t)(TRAINER_NAME_LEN + 4); k++)
            ot[k] = MMO_CHAR_EOS;
        mmo_utf8_to_charcode(m->ot, ot, TRAINER_NAME_LEN + 1);
        Pokemon_SetValue(mon, MON_DATA_OT_NAME, ot);
    }

    Pokemon_CalcLevelAndStats(mon);

    /* HP last: the stat calculation writes a full bar, and the record's own
     * current HP is what the fight starts from. */
    {
        u32 maxhp = Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL);
        int want = m->hp;
        u16 hp;

        if (want < 0)
            want = (int)maxhp;
        if (want > (int)maxhp)
            want = (int)maxhp;
        hp = (u16)want;
        Pokemon_SetValue(mon, MON_DATA_HP, &hp);
    }
    return 1;
}

/* Fill one battler's party. Returns how many monsters it holds. */
static int link_seat_party(Party *party, const platrevamp_party *p)
{
    Pokemon *mon;
    int i, n = 0;

    Party_Init(party);
    if (p == NULL || !p->valid)
        return 0;
    mon = Pokemon_New(HEAP_ID_FIELD2);
    if (mon == NULL)
        return 0;
    for (i = 0; i < p->count && n < MAX_PARTY_SIZE; i++) {
        if (!link_build_mon(mon, &p->mon[i]))
            continue;
        if (!Party_AddPokemon(party, mon))
            break;
        n++;
    }
    Heap_Free(mon);
    return n;
}

/* The opponent's TrainerInfo. A link battle carries one over the wire; here
 * the server named the peer and the rest is a copy of ours, so the screens
 * that ask for a badge count or a language get answers of the right shape. */
static void link_seat_trainer(TrainerInfo *dst, const TrainerInfo *mine,
                              const char *name, int gender, s64 seed)
{
    mmo_charcode buf[TRAINER_NAME_LEN + 4];
    size_t k;

    /* Ours as the template, because everything a battle screen asks a
     * TrainerInfo that is not the name, the gender or the id -- language,
     * game code, badge mask -- has to be an answer of the right shape and the
     * wire carries none of it. */
    TrainerInfo_Copy(mine, dst);
    for (k = 0; k < (size_t)(TRAINER_NAME_LEN + 4); k++)
        buf[k] = MMO_CHAR_EOS;
    mmo_utf8_to_charcode(name != NULL ? name : "", buf, TRAINER_NAME_LEN + 1);
    TrainerInfo_SetName(dst, buf);
    TrainerInfo_SetID(dst, link_mix(seed, 3));
    TrainerInfo_SetGender(dst, gender ? 1 : 0);
}

/* ------------------------------------------------------------------ *
 * The scene
 * ------------------------------------------------------------------ */

static void link_reset(void)
{
    s_active = 0;
    s_net_id = 0;
    s_scene = 0;
    s_saw_child = 0;
    s_result = BATTLE_IN_PROGRESS;
    s_reported = 0;
    s_dto = NULL;
    s_battle_sys = NULL;
    s_in_head = 0;
    s_in_count = 0;
    s_in_dropped = 0;
    s_sync_mine = -1;
    s_sync_peer = -1;
    s_sync_state = -1;
    s_peer_gone = 0;
    s_still = 0;
}

/* The encounter task is up: the guest owns both screens (the battle draws
 * on both), and the window's panels stand aside while it does. */
int platrevamp_link_scene_up(void)
{
    return s_scene;
}

/* The server seated a link battle. Build both parties and open the engine's
 * own link encounter. Returns 0 when the scene started. */
int platrevamp_link_battle_open(FieldSystem *fs, platrevamp_client *c)
{
    const platrevamp_link_battle *lb;
    const platrevamp_party *mine;
    FieldBattleDTO *dto;
    TrainerInfo *save_trainer;
    int me, them, n_mine, n_theirs;

    if (fs == NULL || fs->saveData == NULL || c == NULL)
        return -1;
    lb = platrevamp_client_link_battle(c);
    if (lb == NULL || !lb->valid)
        return -1;
    if (s_scene)
        return -1;
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs)) {
        /* The field is mid-anything. The seat stays live and the poll tries
         * again next frame rather than opening a scene over a transition. */
        return -1;
    }
    mine = platrevamp_client_party(c);
    if (mine == NULL || !mine->valid) {
        printf("platrevamp: link battle needs a party this client holds\n");
        return -1;
    }

    link_reset();
    s_client = c;
    s_net_id = lb->net_id != 0 ? 1 : 0;
    /* Live from here on: FieldBattleDTO_New asks CommSys which net id we are
     * and how many of us there are, and both answers are now ours. */
    s_active = 1;

    dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_LINK | BATTLE_TYPE_TRAINER);
    if (dto == NULL) {
        link_reset();
        return -1;
    }
    FieldBattleDTO_Init(dto, fs);
    dto->networkID = (u16)s_net_id;
    dto->linkPlayerPositions[0] = 0;
    dto->linkPlayerPositions[1] = 1;
    /* The link battle room, which is what retail draws for one. */
    dto->background = BACKGROUND_INDOORS_1;
    dto->terrain = TERRAIN_BUILDING;

    /* The parties are indexed by NET ID, not by us-and-them: the engine's own
     * transport writes an arriving party into dto->parties[sender], and
     * BattleSys_New reads dto->parties[i] as net id i's. */
    me = s_net_id;
    them = s_net_id ^ 1;
    n_mine = link_seat_party(dto->parties[me], mine);
    n_theirs = link_seat_party(dto->parties[them], &lb->party);
    if (n_mine < 1 || n_theirs < 1) {
        printf("platrevamp: link battle needs a party the engine can draw"
               " (ours %d, theirs %d)\n", n_mine, n_theirs);
        FieldBattleDTO_Free(dto);
        link_reset();
        return -1;
    }

    save_trainer = SaveData_GetTrainerInfo(fs->saveData);
    FieldBattleDTO_CopyTrainerInfoToBattler(dto, save_trainer, me);
    link_seat_trainer(dto->trainerInfo[them], save_trainer, lb->peer_name,
                      lb->peer_gender, (s64)lb->battle_id * 2 + 1);
    /* The Trainer record beside each TrainerInfo. Retail fills its own half
     * with FieldBattleDTO_CopyPlayerInfoToTrainerData and receives the other
     * over the link; the fields that matter to a link battle are the name and
     * the trainerType the sprite is picked from. Both halves are written here,
     * at their net id, because Init wrote ours at index 0 and index 0 is the
     * *host's*.
     *
     * The type is a TRAINER CLASS, and it used to be handed the gender, so
     * every duel was two Lucases or two Dawns whatever body either player had
     * picked. It is the picked body's own class now -- the one table the
     * picker and the trainer card read as well (platrevamp_lobby.c) -- so the
     * person across the field is the person across the battle. Ours goes in
     * too: the engine takes the back sprite from the class's gender when the
     * class has none of its own, so a body drawn as a woman throws a woman's
     * ball, and it is what the other client is drawing us as. */
    {
        extern int platrevamp_body_trainer_class_or_player(int gfx, int gender);
        int i;

        for (i = 0; i < 2; i++) {
            int side = i == 0 ? me : them;
            int gender = TrainerInfo_Gender(dto->trainerInfo[side]);
            int gfx = side == me ? platrevamp_client_body_gfx(c)
                                 : lb->peer_body_gfx;

            memset(&dto->trainer[side], 0, sizeof dto->trainer[side]);
            dto->trainer[side].header.trainerType =
                (u8)platrevamp_body_trainer_class_or_player(gfx, gender);
            CharCode_Copy(dto->trainer[side].name,
                          TrainerInfo_Name(dto->trainerInfo[side]));
        }
    }

    s_dto = dto;
    platrevamp_encounter_new_vs_link(fs, dto);
    if (fs->task == NULL) {
        printf("platrevamp: link battle would not start\n");
        FieldBattleDTO_Free(dto);
        link_reset();
        return -1;
    }
    s_scene = 1;
    printf("platrevamp: link battle %d vs %s -- this client is net id %d (%s),"
           " %d mon(s) against %d\n",
           lb->battle_id, lb->peer_name, s_net_id,
           s_net_id == 0 ? "computes" : "presents", n_mine, n_theirs);
    return 0;
}

/* One frame. Drains the peer's half of the wire, opens a scene the field was
 * not settled enough for when the seat arrived, and reports the result the
 * moment the engine has one. */
void platrevamp_link_battle_poll(FieldSystem *fs, platrevamp_client *c)
{
    mmo_link_battle_data blob;
    const platrevamp_link_battle *lb;

    if (c == NULL)
        return;
    s_client = c;

    while (platrevamp_client_link_recv(c, &blob)) {
        if (blob.kind == MMO_LINK_KIND_SYNC) {
            if (blob.len >= 1) {
                s_sync_peer = blob.data[0];
                if (s_sync_peer == s_sync_mine)
                    s_sync_state = s_sync_peer;
            }
        } else if (blob.kind == MMO_LINK_KIND_MESSAGE) {
            if (mmo_link_message_ok(blob.data, blob.len, s_net_id ^ 1))
                link_push(blob.data, blob.len);
            else
                printf("platrevamp: link battle refused a malformed %d-byte"
                       " message from the peer\n", blob.len);
        } else if (blob.kind == MMO_LINK_KIND_ENDWAIT) {
            /* The other engine's fight ended; end this scene's wait the same
             * way its own cmd-22 handler would have. */
            link_end_scene();
        }
    }

    /* The notice that the other side left can beat the battle it is about: the
     * field takes a second or two to fade out before there is one to end. */
    if (s_peer_gone)
        link_end_scene();

    /* A seat that has not opened a scene yet, because the field was mid-warp
     * or mid-dialog when it landed. */
    lb = platrevamp_client_link_battle(c);
    if (!s_scene && lb != NULL && lb->valid)
        platrevamp_link_battle_open(fs, c);

    if (!s_scene)
        return;
    if (fs != NULL && FieldSystem_HasChildProcess(fs)) {
        s_saw_child = 1;
        /* The battle application writes the result into the DTO when its main
         * loop ends and then stays up for the result screen, so it is read
         * here -- while the DTO is certainly still alive -- rather than after
         * the encounter task has freed it. */
        if (s_dto != NULL && s_dto->resultMask != BATTLE_IN_PROGRESS
            && s_result == BATTLE_IN_PROGRESS) {
            s_result = s_dto->resultMask;
            printf("platrevamp: link battle result mask %d\n", s_result);
        }
        return;
    }
    if (!s_saw_child)
        return;
    /* The child is gone, and so is the BattleSystem the transport tasks
     * belonged to: nothing may call into it again. */
    s_battle_sys = NULL;
    /* The encounter task is still winding the map back up,
     * and the DTO is its to free, so nothing here touches it again. */
    if (s_in_dropped > 0)
        printf("platrevamp: link battle dropped %d message(s) -- the two halves"
               " were not drawing the same fight\n", s_in_dropped);
    if (!s_reported) {
        u8 mask = (u8)(s_result & 0xFF);

        s_reported = 1;
        platrevamp_client_link_send(c, MMO_LINK_KIND_RESULT, &mask, 1);
        printf("platrevamp: link battle ended (result %d)\n", s_result);
    }
    if (fs != NULL && fs->task != NULL)
        return;
    link_reset();
}

/* The server (or the peer walking out) closed the seat under us.
 *
 * s_active stays on. The engine is inside a scene that has already been told
 * it is one of two systems, and taking that back mid-fight would change the
 * net id and the connected count under a running battle. What ends instead is
 * the fight itself, through the engine's own link-lost path, and every barrier
 * from here on passes on sight because there is nobody left to wait for. */
void platrevamp_link_battle_closed(platrevamp_client *c)
{
    (void)c;
    if (!s_active && !s_scene)
        return;
    if (s_peer_gone)
        return;
    printf("platrevamp: link battle: the other side is gone\n");
    s_peer_gone = 1;
    s_sync_state = s_sync_mine;
    s_in_head = 0;
    s_in_count = 0;
    link_end_scene();
    if (!s_scene)
        link_reset();
}
