/* client.c — the frame-driven session FSM behind client.h.
 *
 * One platrevamp_client owns a socket, a session's crypto, a game inflater, a frame
 * accumulator and a small event queue, and steps the Phase-2 flow forward one
 * non-blocking pump at a time:
 *
 *   connect -> ClientHello/ServerHello/ClientReady -> LoginRequest/LoginResponse
 *     LOGIN_HOLD: hold the idle login session at AUTHED
 *     GAME_JOIN:  RequestGameServerList -> JoinGameServer -> GameServerNodes,
 *                 then reconnect to the game server, re-handshake (CRC profile),
 *                 JoinPacket -> JoinResponse -> IN_GAME
 *
 * Every wait has a wall-clock deadline so a silent-but-live server fails loudly
 * rather than hanging, and a dropped link is surfaced the instant the socket
 * dies (net.c already distinguishes the two). pump() never sleeps: it does one
 * mmo_net_pump and decodes whatever whole frames have accumulated, so the cost
 * of a stalled server is a single poll() with a zero timeout. */
#include "client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "net.h"
#include "codec.h"
#include "crypto.h"
#include "session.h"
#include "login.h"
#include "handoff.h"
#include "game.h"
#include "entity.h"
#include "idmap.h"

/* Finer internal phases than the coarse status the API exposes. */
typedef enum {
    P_IDLE = 0,
    P_LOGIN_CONNECT,    /* TCP connect to the login server in flight */
    P_LOGIN_HELLO,      /* ClientHello sent, awaiting ServerHello */
    P_LOGIN_AUTH,       /* LoginRequest sent, awaiting LoginResponse */
    P_LOGIN_HELD,       /* AUTHED, holding the idle login session */
    P_HANDOFF_LIST,     /* RequestGameServerList sent, awaiting GameServerList */
    P_HANDOFF_NODES,    /* JoinGameServer sent, awaiting GameServerNodes */
    P_GAME_CONNECT,     /* TCP connect to the game server in flight */
    P_GAME_HELLO,       /* game ClientHello sent, awaiting ServerHello */
    P_GAME_JOIN,        /* JoinPacket sent, awaiting JoinResponse */
    P_GAME_CHARLIST,    /* RequestCharacters sent, awaiting CharactersList */
    P_GAME_SELECT,      /* SelectCharacter sent, awaiting the world-state block + LoadMap */
    P_GAME_ENTER,       /* RequestPlayer sent, awaiting RenderScreen -> in-world */
    P_IN_GAME,          /* standing in the map */
    P_FAILED,           /* terminal failure */
    P_DEAD              /* terminal, torn down */
} phase;

#define EVQ_CAP 32

/* A preloaded/loaded map's server-side scene and grid, keyed by (bank,map) inside
 * the current region. The server preloads the spawn map's neighbours (and a warp
 * destination's), so the client holds their dimensions and connection edges — the
 * only thing that lets it predict a seamless map-edge crossing, which the server
 * runs (MovementService.edgeTransition) without sending a LoadMap of its own. */
typedef struct {
    int valid;
    int bank, map;
    int width, height;
    int weather, lighting, map_type, encounter_type;
    int connection_count;
    mmo_map_connection connections[MMO_MAP_MAX_CONNECTIONS];
} mmo_map_grid;

/* Enough for a spawn map and its preloaded neighbourhood (preload depth 2). */
#define MMO_MAP_REG_MAX 32

struct platrevamp_client {
    /* configuration, copied on start */
    char         host[256];
    u16          login_port;
    u16          game_port;
    char         user[64];
    char         pass[128];
    platrevamp_mode mode;
    int          timeout_s;

    phase              ph;
    platrevamp_status     status;
    mmo_net            net;
    mmo_session        sess;
    mmo_game_stream    gstream;
    mmo_gs_nodes       nodes;
    mmo_buf            acc;        /* frame accumulator across pumps */
    time_t             deadline;   /* wall-clock budget for the current wait */

    /* Carried from JoinResponse to the in-world terminal, where the JOINED event
     * is finally emitted. */
    s32 join_playtime, join_reward_points, join_balance;

    /* Remote-entity presence. The reconcile model owns the compact slot table and
     * the per-frame tile walk; in-game frames feed its targets and each pump ticks
     * it once, draining the resulting SPAWN/STEP/TURN/DESPAWN into the event queue.
     * self_entity_id is the local player's own id (captured from the self
     * LoadEntity during the enter window) so the server's own re-send of it is not
     * mistaken for a second avatar. */
    platrevamp_entity_mgr ent;
    u32 self_entity_id;
    int have_self;
    /* The local player's own spawn tile, captured from the self LoadEntity in the
     * same burst as self_entity_id. This is the authoritative from-tile the server
     * validates a MovementPacket against, so a caller that has no other source of
     * truth for its position (the world-state block is Phase 4.2) can still send an
     * accepted first step. Field (x,z); z is the server's y axis. */
    int self_x, self_z;
    int have_self_tile;
    int self_dir;         /* engine DIR_* the self LoadEntity placed the player facing */
    /* A server-driven warp is in flight: set when the MapTransition signal arrives
     * in-world and cleared at the arrival terminal, where it selects a WARP event
     * over a JOINED one. Between the two the enter-window handler is reused to
     * consume the same arrival burst a fresh join does. */
    int warping;
    /* The server's authoritative overworld state, accumulated across the
     * select/resync world-state block and marked valid when LoadMap terminates
     * it. A host seats the session from this on JOINED. */
    platrevamp_world_state ws;
    /* The server-owned progression store (see platrevamp_story_store): the world-flag
     * table, the set story flags and the story variables, seeded from the
     * world-state block and updated by live StoryFlagUpdate deltas. Read-only to a
     * host; the client never writes it back to the server. */
    platrevamp_story_store story;
    /* The preloaded-map registry (see mmo_map_grid): the current map and its
     * neighbours, refreshed from every LoadMap and reset on a warp. `region` is the
     * region all entries share (a connection stays inside one region). */
    mmo_map_grid maps[MMO_MAP_REG_MAX];
    int nmaps;
    int map_region;
    /* Scratch for decoding one game frame. The S->C inflater is stateful, so
     * every compressed frame in the join-to-world burst must be inflated in full
     * even when its body is ignored; this holds the largest such frame. */
    u8 gbuf[65536];

    platrevamp_event evq[EVQ_CAP];
    int           evq_head, evq_tail;
};

/* --- event queue ------------------------------------------------------- */

static platrevamp_event *evq_push(platrevamp_client *c, platrevamp_event_kind kind)
{
    int next = (c->evq_tail + 1) % EVQ_CAP;
    if (next == c->evq_head)
        return NULL; /* full: drop rather than block (should never happen) */
    platrevamp_event *e = &c->evq[c->evq_tail];
    memset(e, 0, sizeof *e);
    e->kind = kind;
    c->evq_tail = next;
    return e;
}

static void set_status(platrevamp_client *c, platrevamp_status s)
{
    if (c->status == s)
        return;
    c->status = s;
    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_STATUS);
    if (e)
        e->status = s;
}

/* Enter a terminal failure state, queueing the reason. */
static void fail(platrevamp_client *c, const char *fmt_msg)
{
    c->ph = P_FAILED;
    set_status(c, PLATREVAMP_FAILED);
    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_FAILED);
    if (e)
        snprintf(e->message, sizeof e->message, "%s", fmt_msg);
}

/* A live session (authed or in-game) was closed by the peer: not a failure to
 * connect, but the end of a session that was up. */
static void disconnected(platrevamp_client *c, const char *why)
{
    c->ph = P_DEAD;
    set_status(c, PLATREVAMP_DISCONNECTED);
    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_DISCONNECTED);
    if (e)
        snprintf(e->message, sizeof e->message, "%s", why);
}

/* --- timers ------------------------------------------------------------ */

static void arm_deadline(platrevamp_client *c)
{
    c->deadline = time(NULL) + c->timeout_s;
}

/* --- framing ----------------------------------------------------------- */

/* Move everything the socket has received into the frame accumulator. */
static void drain_rx(platrevamp_client *c)
{
    size_t avail = mmo_net_available(&c->net);
    while (avail > 0) {
        u8 chunk[4096];
        size_t take = avail < sizeof chunk ? avail : sizeof chunk;
        size_t got = mmo_net_recv(&c->net, chunk, take);
        if (got == 0)
            break;
        mmo_buf *b = &c->acc;
        /* grow acc and append */
        if (b->len + got > b->cap) {
            size_t want = b->cap ? b->cap : 256;
            while (want < b->len + got)
                want *= 2;
            u8 *p = realloc(b->data, want);
            if (!p)
                return; /* out of memory: leave what we have; a wait will time out */
            b->data = p;
            b->cap = want;
        }
        memcpy(b->data + b->len, chunk, got);
        b->len += got;
        avail -= got;
    }
}

/* Try to pull one whole frame out of the accumulator without blocking. Returns
 * MMO_FRAME_OK with body/blen set (valid until the next call), MMO_FRAME_SHORT
 * if not enough has arrived yet, or MMO_FRAME_BAD on a malformed length. */
static mmo_frame_result next_frame(platrevamp_client *c, const u8 **body, size_t *blen)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, c->acc.data + c->acc.head, c->acc.len - c->acc.head);
    mmo_frame_result fr = mmo_frame_get(&r, body, blen);
    if (fr == MMO_FRAME_OK) {
        c->acc.head += r.pos;
        /* compact once fully consumed so head does not grow without bound */
        if (c->acc.head == c->acc.len)
            c->acc.head = c->acc.len = 0;
    }
    return fr;
}

/* --- handshake steps --------------------------------------------------- */

/* Begin the session handshake on the (already connected) socket: generate the
 * ephemeral keypair, queue a framed ClientHello, and move to the hello-wait
 * phase named by `next`. Resets the session and inflater for a fresh stream. */
static void begin_handshake(platrevamp_client *c, phase next, platrevamp_status st)
{
    memset(&c->sess, 0, sizeof c->sess);
    mmo_game_stream_init(&c->gstream);
    mmo_net_read_reset(&c->acc);

    mmo_wbuf out;
    mmo_wbuf_init(&out);
    if (mmo_session_start(&c->sess, &out) != 0) {
        mmo_wbuf_free(&out);
        fail(c, c->sess.errmsg[0] ? c->sess.errmsg : "handshake: no entropy");
        return;
    }
    if (mmo_net_send(&c->net, out.data, out.len) != 0) {
        mmo_wbuf_free(&out);
        fail(c, "handshake: could not queue ClientHello");
        return;
    }
    mmo_wbuf_free(&out);
    c->ph = next;
    set_status(c, st);
    arm_deadline(c);
}

/* On a ServerHello: verify + derive, queue the framed ClientReady. Returns 0 on
 * success (crypto installed), -1 having already failed the client. */
static int on_server_hello(platrevamp_client *c, const u8 *body, size_t blen)
{
    mmo_wbuf ready;
    mmo_wbuf_init(&ready);
    if (mmo_session_on_server_hello(&c->sess, body, blen, &ready) != 0) {
        mmo_wbuf_free(&ready);
        fail(c, c->sess.errmsg[0] ? c->sess.errmsg : "handshake: ServerHello rejected");
        return -1;
    }
    int rc = mmo_net_send(&c->net, ready.data, ready.len);
    mmo_wbuf_free(&ready);
    if (rc != 0) {
        fail(c, "handshake: could not queue ClientReady");
        return -1;
    }
    return 0;
}

/* --- application sends ------------------------------------------------- */

static void send_login_request(platrevamp_client *c)
{
    char pwhex[41];
    mmo_sha1_hex(c->pass, strlen(c->pass), pwhex);

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_login_write_request(&body, c->user, pwhex);

    mmo_wbuf frame;
    mmo_wbuf_init(&frame);
    mmo_session_send_app(&c->sess.crypto, MMO_LOGIN_OP_REQUEST,
                         body.data, body.len, &frame);
    mmo_wbuf_free(&body);
    if (frame.err || mmo_net_send(&c->net, frame.data, frame.len) != 0) {
        mmo_wbuf_free(&frame);
        fail(c, "login: could not send LoginRequest");
        return;
    }
    mmo_wbuf_free(&frame);
    c->ph = P_LOGIN_AUTH;
    set_status(c, PLATREVAMP_AUTHENTICATING);
    arm_deadline(c);
}

/* Send one login-stream RPC body under the encrypted envelope and move to `next`. */
static void send_login_rpc(platrevamp_client *c, u8 opcode,
                           const mmo_wbuf *body, phase next, const char *ctx)
{
    mmo_wbuf frame;
    mmo_wbuf_init(&frame);
    mmo_session_send_app(&c->sess.crypto, opcode, body->data, body->len, &frame);
    if (frame.err || mmo_net_send(&c->net, frame.data, frame.len) != 0) {
        mmo_wbuf_free(&frame);
        fail(c, ctx);
        return;
    }
    mmo_wbuf_free(&frame);
    c->ph = next;
    set_status(c, PLATREVAMP_REQUESTING_GAME);
    arm_deadline(c);
}

static void request_game_list(platrevamp_client *c)
{
    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_handoff_write_reqlist(&body);
    send_login_rpc(c, MMO_LOGIN_OP_REQ_GS_LIST, &body, P_HANDOFF_LIST,
                   "handoff: could not request the game-server list");
    mmo_wbuf_free(&body);
}

static void send_join_packet(platrevamp_client *c)
{
    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_game_write_join(&body, c->nodes.user_id, c->nodes.token, c->nodes.token_len);

    mmo_wbuf frame;
    mmo_wbuf_init(&frame);
    mmo_game_send(&c->sess.crypto, MMO_GAME_OP_JOIN, body.data, body.len, &frame);
    mmo_wbuf_free(&body);
    if (frame.err || mmo_net_send(&c->net, frame.data, frame.len) != 0) {
        mmo_wbuf_free(&frame);
        fail(c, "join: could not send JoinPacket");
        return;
    }
    mmo_wbuf_free(&frame);
    c->ph = P_GAME_JOIN;
    arm_deadline(c);
}

/* Frame one game packet through the session envelope and queue it. Returns 0, or
 * -1 having failed the client with `ctx`. */
static int send_game_packet(platrevamp_client *c, u8 opcode,
                            const u8 *body, size_t blen, const char *ctx)
{
    mmo_wbuf frame;
    mmo_wbuf_init(&frame);
    mmo_game_send(&c->sess.crypto, opcode, body, blen, &frame);
    int bad = frame.err || mmo_net_send(&c->net, frame.data, frame.len) != 0;
    mmo_wbuf_free(&frame);
    if (bad) {
        fail(c, ctx);
        return -1;
    }
    return 0;
}

/* Tear down the login socket and open the game socket for the handoff target. */
static void connect_game_server(platrevamp_client *c)
{
    mmo_net_close(&c->net);
    mmo_net_read_reset(&c->acc);
    u16 port = c->game_port ? c->game_port : c->nodes.port;
    if (mmo_net_connect(&c->net, c->host, port) != 0) {
        fail(c, c->net.errmsg[0] ? c->net.errmsg : "join: could not connect the game server");
        return;
    }
    c->ph = P_GAME_CONNECT;
    set_status(c, PLATREVAMP_JOINING_GAME);
    arm_deadline(c);
}

/* --- inbound frame handlers -------------------------------------------- */

static void handle_login_response(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 plain[1024];
    size_t n = mmo_session_recv_app(&c->sess.crypto, body, blen, plain, sizeof plain);
    if (n == (size_t)-1) { fail(c, "login: reply failed checksum/decrypt"); return; }
    if (n < 1 || plain[0] != MMO_LOGIN_OP_RESPONSE) {
        fail(c, "login: unexpected reply opcode"); return;
    }
    int state = mmo_login_read_response_state(plain + 1, n - 1);
    if (state != MMO_LOGIN_AUTHED) { fail(c, "login: rejected"); return; }

    if (c->mode == PLATREVAMP_MODE_LOGIN_HOLD) {
        c->ph = P_LOGIN_HELD;
        set_status(c, PLATREVAMP_AUTHED);
    } else {
        set_status(c, PLATREVAMP_AUTHED);
        request_game_list(c);
    }
}

static void handle_gs_list(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 plain[2048];
    size_t n = mmo_session_recv_app(&c->sess.crypto, body, blen, plain, sizeof plain);
    if (n == (size_t)-1) { fail(c, "handoff: GameServerList failed checksum/decrypt"); return; }
    if (n < 1 || plain[0] != MMO_LOGIN_OP_GS_LIST) {
        fail(c, "handoff: expected GameServerList"); return;
    }
    mmo_gameserver srv;
    if (mmo_handoff_read_serverlist(plain + 1, n - 1, &srv) != 0 || !srv.found) {
        fail(c, "handoff: no joinable game server advertised"); return;
    }
    mmo_wbuf join;
    mmo_wbuf_init(&join);
    mmo_handoff_write_join(&join, srv.id);
    send_login_rpc(c, MMO_LOGIN_OP_JOIN_GS, &join, P_HANDOFF_NODES,
                   "handoff: could not request a game ticket");
    mmo_wbuf_free(&join);
}

static void handle_gs_nodes(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 plain[2048];
    size_t n = mmo_session_recv_app(&c->sess.crypto, body, blen, plain, sizeof plain);
    if (n == (size_t)-1) { fail(c, "handoff: GameServerNodes failed checksum/decrypt"); return; }
    if (n < 1 || plain[0] != MMO_LOGIN_OP_GS_NODES) {
        fail(c, "handoff: expected GameServerNodes"); return;
    }
    if (mmo_handoff_read_nodes(plain + 1, n - 1, &c->nodes) != 0) {
        fail(c, "handoff: malformed GameServerNodes"); return;
    }
    if (c->nodes.login_state != MMO_LOGIN_AUTHED) {
        fail(c, "handoff: ticket refused"); return;
    }
    connect_game_server(c);
}

/* Decode one whole game frame into c->gbuf, advancing the stateful inflater.
 * Returns the body length and writes the opcode, or (size_t)-1 on failure. */
static size_t recv_game_frame(platrevamp_client *c, const u8 *body, size_t blen, u8 *opcode)
{
    return mmo_game_recv(&c->sess.crypto, &c->gstream, body, blen,
                         opcode, c->gbuf, sizeof c->gbuf);
}

/* JoinResponse accepted: the account is in, but the client is not yet standing in
 * a map. Stash the stats for the eventual JOINED event and start the character-
 * select round-trip by asking for the character list. */
static void handle_join_response(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 opcode;
    size_t n = recv_game_frame(c, body, blen, &opcode);
    if (n == (size_t)-1) { fail(c, "join: JoinResponse failed checksum/decrypt"); return; }
    if (opcode != MMO_GAME_OP_JOIN_RSP) { fail(c, "join: unexpected game opcode"); return; }
    mmo_join_response jr;
    if (mmo_game_read_join_response(c->gbuf, n, &jr) != 0) {
        fail(c, "join: malformed JoinResponse"); return;
    }
    if (!jr.can_join) { fail(c, "join: server rejected the join"); return; }

    c->join_playtime = jr.playtime;
    c->join_reward_points = jr.reward_points;
    c->join_balance = jr.balance;

    if (send_game_packet(c, MMO_GAME_OP_REQ_CHARS, NULL, 0,
                         "join: could not request the character list") != 0)
        return;
    c->ph = P_GAME_CHARLIST;
    arm_deadline(c);
}

/* The character list: pick the first character and select it. Character creation
 * is a separate flow; with no character there is nothing to join, so trap. */
static void handle_characters_list(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 opcode;
    size_t n = recv_game_frame(c, body, blen, &opcode);
    if (n == (size_t)-1) { fail(c, "join: CharactersList failed checksum/decrypt"); return; }
    if (opcode != MMO_GAME_OP_CHARS_LIST) { fail(c, "join: expected the character list"); return; }

    s64 char_id = 0;
    int count = mmo_game_read_first_character_id(c->gbuf, n, &char_id);
    if (count < 0) { fail(c, "join: malformed CharactersList"); return; }
    if (count == 0) { fail(c, "join: this account has no character to select"); return; }

    mmo_wbuf sel;
    mmo_wbuf_init(&sel);
    mmo_game_write_select_character(&sel, char_id, 0);
    int rc = send_game_packet(c, MMO_GAME_OP_SELECT_CHAR, sel.data, sel.len,
                              "join: could not select a character");
    mmo_wbuf_free(&sel);
    if (rc != 0) return;
    c->ph = P_GAME_SELECT;
    arm_deadline(c);
}

/* Set or clear one story flag in the store's set-flag list. Only set flags are
 * held, so a set adds the id (if absent) and a clear swap-removes it. An overflow
 * of the held set is recorded in flag_overflow rather than dropped silently. */
static void story_set_flag(platrevamp_story_store *s, int flag_id, int enabled)
{
    for (int i = 0; i < s->set_flag_count; i++) {
        if (s->set_flag[i] == flag_id) {
            if (!enabled)
                s->set_flag[i] = s->set_flag[--s->set_flag_count];
            return;
        }
    }
    if (!enabled)
        return;                          /* clearing a flag that was not set */
    if (s->set_flag_count >= PLATREVAMP_STORY_FLAG_MAX) {
        s->flag_overflow++;
        return;
    }
    s->set_flag[s->set_flag_count++] = flag_id;
}

/* Fold one already-decoded world-state frame (in c->gbuf, length n) into the
 * session's world-state snapshot. The block carries the server's authoritative
 * overworld state; the packets with state a host seats are read here, and Gen-3
 * ids cross the 4.1 id map at this boundary. The WorldFlagTableReset leads the
 * block and resets the progression store, into which the story flags and the
 * LocalPlayerState variables are then seated. The seven PokemonContainer packets
 * (whose party species already ride LocalPlayerState) and SelectedCharacter are
 * consumed by recv_game_frame to keep the inflater in step but carry nothing
 * seated yet — full monster detail is Phase 6. An unmapped id is counted, never
 * guessed. */
static void seat_world_state(platrevamp_client *c, u8 opcode, size_t n)
{
    switch (opcode) {
    case MMO_GAME_OP_WORLD_FLAG_RESET: {
        /* The flag table leads the block and resets the whole progression store:
         * a login or resync re-sends the flags and vars in full, so clear the
         * prior set before seating the new one, then inflate the table into it. */
        memset(&c->story, 0, sizeof c->story);
        c->ws.flag_count = 0;
        int count = 0;
        if (mmo_game_read_world_flag_reset(c->gbuf, n,
                (u8 *)c->story.flag_block, PLATREVAMP_WORLD_FLAG_BLOCK,
                c->story.flag_block_len, PLATREVAMP_WORLD_FLAG_GROUPS, &count) == 0)
            c->story.flag_group_count = count;
        break;
    }
    case MMO_GAME_OP_LOCAL_PLAYER_STATE: {
        mmo_local_player_state ps;
        if (mmo_game_read_local_player_state(c->gbuf, n, &ps) != 0)
            break;
        c->ws.region = ps.region;
        c->ws.map_id = ps.map_id;
        c->ws.x = ps.x;
        c->ws.y = ps.y;
        c->ws.z = ps.z;
        c->ws.money = ps.money;
        c->ws.gender = ps.gender;
        c->ws.var_count = ps.var_count;
        c->ws.party_count = ps.party_count;
        c->ws.party_untranslatable = 0;
        for (int i = 0; i < ps.party_count; i++) {
            const char *why = NULL;
            u16 sp = mmo_id_species_from_server(ps.party_dex[i], &why);
            c->ws.party_species[i] = sp;
            if (sp == MMO_ID_NONE)
                c->ws.party_untranslatable++;
        }
        /* Seat the story variables into the store (GBA 0x4000+key, keyed by the
         * wire offset). The store is the server's; the client only reads it. */
        c->story.region = ps.region;
        c->story.var_count = 0;
        for (int i = 0; i < ps.var_stored; i++) {
            int k = ps.var_key[i];
            if (k < 0 || k >= PLATREVAMP_STORY_VARS)
                continue;
            if (!c->story.var_present[k])
                c->story.var_count++;
            c->story.var[k] = ps.var_val[i];
            c->story.var_present[k] = 1;
        }
        break;
    }
    case MMO_GAME_OP_STORY_FLAG: {
        int flag_id = 0, enabled = 0;
        if (mmo_game_read_story_flag(c->gbuf, n, NULL, &flag_id, &enabled) == 0) {
            story_set_flag(&c->story, flag_id, enabled);
            c->ws.flag_count = c->story.set_flag_count;
        }
        break;
    }
    case MMO_GAME_OP_ITEM_STACKS: {
        mmo_item_stack stacks[64];
        int total = 0;
        int got = mmo_game_read_item_stacks(c->gbuf, n, stacks,
                                            (int)(sizeof stacks / sizeof stacks[0]),
                                            &total);
        if (got < 0)
            break;
        c->ws.item_count = total;
        c->ws.item_untranslatable = 0;
        for (int i = 0; i < got; i++) {
            const char *why = NULL;
            if (mmo_id_item_from_server(stacks[i].item_id, &why) == MMO_ID_NONE)
                c->ws.item_untranslatable++;
        }
        break;
    }
    default:
        break; /* consumed to keep the stream in step; nothing seated */
    }
}

/* --- the preloaded-map registry ---------------------------------------- *
 *
 * Every LoadMap the client parses — the primary map and the neighbours the server
 * preloads around it — is folded in here, keyed by (bank,map). It is what lets the
 * client seat the current map's scene from server state and predict a seamless
 * map-edge crossing, which the server runs without a LoadMap of its own. */

/* Forget the whole registry — called when the map set changes wholesale (a fresh
 * join or a warp), since a warp's deleteCache throws the server-side cache away. */
static void map_reg_reset(platrevamp_client *c)
{
    c->nmaps = 0;
    memset(c->maps, 0, sizeof c->maps);
}

/* Upsert a parsed LoadMap into the registry, keyed by (bank,map). A repeat load
 * overwrites; a new map appends until the table is full, after which the extra is
 * dropped (logged by the caller's live harness, never silently rendered). Returns
 * the stored entry, or NULL when the table is full. NDS maps carry no grid or
 * connections, so those stay zero — an NDS region has no GBA-style edge crossing. */
static mmo_map_grid *register_map(platrevamp_client *c, const mmo_load_map *lm)
{
    if (lm->region_id != c->map_region) {
        /* The region changed under us; the old neighbourhood no longer applies. */
        map_reg_reset(c);
        c->map_region = lm->region_id;
    }
    mmo_map_grid *g = NULL;
    for (int i = 0; i < c->nmaps; i++) {
        if (c->maps[i].bank == lm->bank_id && c->maps[i].map == lm->map_id) {
            g = &c->maps[i];
            break;
        }
    }
    if (!g) {
        if (c->nmaps >= MMO_MAP_REG_MAX)
            return NULL;
        g = &c->maps[c->nmaps++];
    }
    g->valid = 1;
    g->bank = lm->bank_id;
    g->map = lm->map_id;
    g->width = lm->width;
    g->height = lm->height;
    g->weather = lm->weather;
    g->lighting = lm->lighting;
    g->map_type = lm->map_type;
    g->encounter_type = lm->encounter_type;
    g->connection_count = lm->connection_count;
    for (int i = 0; i < lm->connection_count; i++)
        g->connections[i] = lm->connections[i];
    return g;
}

static const mmo_map_grid *find_map(const platrevamp_client *c, int bank, int map)
{
    for (int i = 0; i < c->nmaps; i++)
        if (c->maps[i].valid && c->maps[i].bank == bank && c->maps[i].map == map)
            return &c->maps[i];
    return NULL;
}

/* Seat the current map's scene into the world snapshot from a just-parsed primary
 * LoadMap and announce it, so a host applies the server's weather/lighting rather
 * than the local map file's. Fires before the JOINED or WARP that shares the load. */
static void seat_current_scene(platrevamp_client *c, const mmo_load_map *lm)
{
    c->ws.map_is_nds = lm->is_nds;
    c->ws.weather = lm->weather;
    c->ws.lighting = lm->lighting;
    c->ws.map_type = lm->map_type;
    c->ws.encounter_type = lm->encounter_type;
    c->ws.map_width = lm->width;
    c->ws.map_height = lm->height;

    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_MAP);
    if (!e)
        return;
    e->map.region = lm->region_id;
    e->map.bank = lm->bank_id;
    e->map.map = lm->map_id;
    e->map.is_nds = lm->is_nds;
    e->map.weather = lm->weather;
    e->map.lighting = lm->lighting;
    e->map.map_type = lm->map_type;
    e->map.encounter_type = lm->encounter_type;
    e->map.width = lm->width;
    e->map.height = lm->height;
}

/* Server Direction ordinals (common/enums/Direction.kt), as they ride the wire and
 * key a map's connection edges. */
enum { WIRE_DOWN = 0, WIRE_UP = 1, WIRE_LEFT = 2, WIRE_RIGHT = 3 };

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* A seamless map-edge crossing the server ran without a LoadMap. The client walked
 * off the current map's edge into a `connection`, so the server's
 * MovementService.edgeTransition placed it on the neighbour at a tile it computed
 * from the connection and the neighbour's dimensions; the client reproduces that
 * placement here (the same formula), seats the new map, drops the old map's peers
 * (the server re-sends the new map's presence in-world) and announces the crossing
 * as a seamless WARP so a host reseats the avatar. `wire` is the crossing direction
 * as a server Direction ordinal; `from_x`/`from_z` the tile it stepped off from. */
static void predict_edge_crossing(platrevamp_client *c, const mmo_map_grid *tgt,
                                  const mmo_map_connection *conn, int wire,
                                  int from_x, int from_z, int ds_dir)
{
    int ex, ez;
    if (wire == WIRE_LEFT)       ex = tgt->width - 1;
    else if (wire == WIRE_RIGHT) ex = 0;
    else                         ex = clampi(from_x - conn->offset, 0, tgt->width - 1);
    if (wire == WIRE_UP)         ez = tgt->height - 1;
    else if (wire == WIRE_DOWN)  ez = 0;
    else                         ez = clampi(from_z - conn->offset, 0, tgt->height - 1);

    c->ws.bank_id = tgt->bank;
    c->ws.map_id = tgt->map;
    c->ws.x = ex;
    c->ws.z = ez;
    c->self_x = ex;
    c->self_z = ez;
    c->self_dir = ds_dir;
    c->have_self_tile = 1;

    /* The server left the old map's presence group and streams the new map's peers
     * in-world, so forget the old ones (mirrors a warp's entity reset). */
    platrevamp_client_reset_entities(c);

    mmo_load_map lm = { .region_id = c->ws.region, .bank_id = tgt->bank,
                        .map_id = tgt->map, .is_nds = 0, .weather = tgt->weather,
                        .lighting = tgt->lighting, .map_type = tgt->map_type,
                        .encounter_type = tgt->encounter_type,
                        .width = tgt->width, .height = tgt->height };
    seat_current_scene(c, &lm);           /* MAP before WARP, as on a full warp */

    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_WARP);
    if (!e)
        return;
    e->warp.region = c->ws.region;
    e->warp.bank = tgt->bank;
    e->warp.map = tgt->map;
    e->warp.x = ex;
    e->warp.z = ez;
    e->warp.dir = ds_dir;
    e->warp.seamless = 1;
}

/* If a just-sent move steps off the current map's edge into a connection, predict
 * the crossing the server is about to run. The server sends no LoadMap and no
 * self snap-back for a successful edge crossing, so a client that did not predict
 * would keep walking the old map's grid until its next move desynced; predicting
 * keeps it in step. It only predicts when it holds the neighbour's dimensions (a
 * preloaded map) — without them it cannot place the player, so it leaves the tile
 * alone and lets the next move's snap-back (self_correct, now map-aware) recover,
 * rather than guessing. */
static void try_edge_crossing(platrevamp_client *c, int from_x, int from_z, int ds_dir)
{
    const mmo_map_grid *cur = find_map(c, c->ws.bank_id, c->ws.map_id);
    if (!cur || cur->width <= 0 || cur->height <= 0)
        return;                           /* current map unknown or NDS: no GBA edge */

    int wire = mmo_game_dir_from_ds(ds_dir);
    int tox = from_x, toz = from_z;
    switch (wire) {
    case WIRE_RIGHT: tox++; break;
    case WIRE_LEFT:  tox--; break;
    case WIRE_DOWN:  toz++; break;
    case WIRE_UP:    toz--; break;
    }
    if (tox >= 0 && tox < cur->width && toz >= 0 && toz < cur->height)
        return;                           /* still inside the current map */

    const mmo_map_connection *conn = NULL;
    for (int i = 0; i < cur->connection_count; i++) {
        if (cur->connections[i].direction == wire) {
            conn = &cur->connections[i];
            break;
        }
    }
    if (!conn)
        return;                           /* edge with no neighbour: a wall, not a crossing */

    const mmo_map_grid *tgt = find_map(c, conn->target_bank, conn->target_map);
    if (!tgt || tgt->width <= 0 || tgt->height <= 0)
        return;                           /* neighbour not held: recover via snap-back */

    predict_edge_crossing(c, tgt, conn, wire, from_x, from_z, ds_dir);
}

/* The world-state block streams in after SelectCharacter: WorldFlagTableReset,
 * LocalPlayerState, story flags, the pokemon containers and the bag snapshot,
 * each folded into the session snapshot, then a LoadMap that terminates the block
 * and asks the client to re-request its player. Every frame is decoded to keep the
 * inflater in step; only LoadMap advances the FSM. */
static void handle_select_window(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 opcode;
    size_t n = recv_game_frame(c, body, blen, &opcode);
    if (n == (size_t)-1) { fail(c, "join: world-state frame failed to decode"); return; }

    seat_world_state(c, opcode, n);

    if (opcode != MMO_GAME_OP_LOAD_MAP)
        return; /* part of the block, not the trigger */

    /* LoadMap closes the block: the snapshot is complete and a host may seat it.
     * The LoadMap is the authoritative placement — read its region/bank/map from
     * the header, which is where the bank id (absent from LocalPlayerState) comes
     * from — and its scene (weather/lighting/map type), which a host renders from
     * server state. This is a fresh map set, so start the registry from it. */
    mmo_load_map lm;
    if (mmo_game_read_load_map(c->gbuf, n, &lm) == 0) {
        c->ws.region = lm.region_id;
        c->ws.bank_id = lm.bank_id;
        c->ws.map_id = lm.map_id;
        map_reg_reset(c);
        c->map_region = lm.region_id;
        register_map(c, &lm);
        seat_current_scene(c, &lm);
    }
    c->ws.valid = 1;

    if (send_game_packet(c, MMO_GAME_OP_REQ_PLAYER, NULL, 0,
                         "join: could not request the player") != 0)
        return;
    c->ph = P_GAME_ENTER;
    arm_deadline(c);
}

static void apply_presence(platrevamp_client *c, u8 opcode, size_t n);

/* After RequestPlayer the server places the avatar and streams entities, then a
 * RenderScreen(true) — the "you are standing in the map" signal. That is the join
 * FSM's terminal; the JOINED event fires here, not at JoinResponse. */
static void handle_enter_window(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 opcode;
    size_t n = recv_game_frame(c, body, blen, &opcode);
    if (n == (size_t)-1) { fail(c, "join: player-load frame failed to decode"); return; }

    /* The player's own LoadEntity arrives first in this burst; remember its id and
     * spawn tile so the in-game stream never spawns a second avatar for ourselves,
     * and so the local player has an authoritative from-tile to move off of. */
    if (opcode == MMO_GAME_OP_LOAD_ENTITY && !c->have_self) {
        mmo_load_entity le;
        if (mmo_game_read_load_entity(c->gbuf, n, &le) == 0) {
            c->self_entity_id = le.entity_id;
            c->have_self = 1;
            /* Server (x,y) -> field (x,z), the axis convention entity.c and the
             * send path both use. */
            c->self_x = le.x;
            c->self_z = le.y;
            c->self_dir = mmo_game_dir_to_ds((u8)le.facing);
            c->have_self_tile = 1;
        }
    }

    /* The server preloads the spawn map's neighbours right after the primary map,
     * so their LoadMaps arrive in this burst. Fold them into the registry (no MAP
     * event — they are not the current map) so a later edge crossing has their
     * dimensions and connections to place the player with. */
    if (opcode == MMO_GAME_OP_LOAD_MAP) {
        mmo_load_map lm;
        if (mmo_game_read_load_map(c->gbuf, n, &lm) == 0)
            register_map(c, &lm);
        return;
    }

    /* After the self LoadEntity, the burst carries a LoadEntity for every player
     * already standing on the map (the newcomer's presence snapshot), then
     * RenderScreen. Feed those to the model here — apply_presence filters our own
     * id and ignores the NPC and RenderScreen opcodes — so a client that joins an
     * occupied map sees the players who were there before it, not only the ones
     * who arrive after. The spawns surface as events on the first in-game tick. */
    apply_presence(c, opcode, n);

    if (opcode != MMO_GAME_OP_RENDER || n < 1 || c->gbuf[0] == 0)
        return; /* self LoadEntity, NPCs, presence — awaited but not the terminal */

    c->ph = P_IN_GAME;

    /* This same window ends both a fresh join and the arrival leg of a warp. A warp
     * kept the coarse status at IN_GAME throughout (only the fine phase left it), so
     * it emits a WARP carrying the server's placement rather than a second JOINED. */
    if (c->warping) {
        c->warping = 0;
        if (c->have_self_tile) { c->ws.x = c->self_x; c->ws.z = c->self_z; }
        platrevamp_event *e = evq_push(c, PLATREVAMP_EV_WARP);
        if (e) {
            e->warp.region = c->ws.region;
            e->warp.bank = c->ws.bank_id;
            e->warp.map = c->ws.map_id;
            e->warp.x = c->self_x;
            e->warp.z = c->self_z;
            e->warp.dir = c->self_dir;
        }
        return;
    }

    set_status(c, PLATREVAMP_IN_GAME);
    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_JOINED);
    if (e) {
        e->join.playtime = c->join_playtime;
        e->join.reward_points = c->join_reward_points;
        e->join.balance = c->join_balance;
    }
}

/* A positional move addressed to our OWN entity id is the server correcting the
 * local player: it never echoes our accepted steps (only observers get those), so
 * a self-addressed move is always a reject/snap-back. Surface it as a self-correct
 * event and re-anchor the authoritative from-tile, so the next step we send is
 * measured from where the server actually has us rather than from the tile our
 * optimistic prediction reached — otherwise a corrected client would desync every
 * step after. `dir` is the raw server Direction ordinal.
 *
 * The GBA snap-back also carries the server's bank/map (`bank`/`map`; -1 when the
 * variant has none, as the NDS EntityMove does). If they differ from the current
 * map, the correction is really an edge crossing the client mispredicted or missed:
 * catch the map up too and re-announce its scene, so a missed crossing recovers in
 * full rather than leaving the client walking the wrong map's grid. */
static void self_correct(platrevamp_client *c, int bank, int map, int x, int y, int dir)
{
    if (bank >= 0 && (bank != c->ws.bank_id || map != c->ws.map_id)) {
        c->ws.bank_id = bank;
        c->ws.map_id = map;
        const mmo_map_grid *g = find_map(c, bank, map);
        if (g) {
            mmo_load_map lm = { .region_id = c->ws.region, .bank_id = bank,
                                .map_id = map, .is_nds = 0, .weather = g->weather,
                                .lighting = g->lighting, .map_type = g->map_type,
                                .encounter_type = g->encounter_type,
                                .width = g->width, .height = g->height };
            seat_current_scene(c, &lm);
        }
    }

    c->self_x = x;
    c->self_z = y;
    c->have_self_tile = 1;

    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_SELF_CORRECT);
    if (!e)
        return; /* queue full: the host is not draining; drop rather than block */
    e->entity.slot = -1;
    e->entity.localid = -1;
    e->entity.x = x;
    e->entity.z = y;
    e->entity.dir = mmo_game_dir_to_ds((u8)dir);
}

/* Feed one already-decoded presence frame (in c->gbuf, length n) into the
 * reconcile model. A spawn, a step (NDS or GBA variant), a turn and a leave/
 * despawn each map onto one model call; the model's own tick (tick_entities)
 * turns the resulting motion into render events. Only players ride LoadEntity —
 * NPCs come as their own opcode — so every LoadEntity here is a peer. Unknown
 * opcodes are ignored; Phase 4+ consumes the rest of the stream. Directions
 * arrive as server ordinals and are mapped to engine DIR_* at this boundary.
 * Called both in-world and during the join burst, where the newcomer's snapshot
 * of the players already on the map arrives. */
static void apply_presence(platrevamp_client *c, u8 opcode, size_t n)
{
    switch (opcode) {
    case MMO_GAME_OP_LOAD_ENTITY: {
        mmo_load_entity le;
        if (mmo_game_read_load_entity(c->gbuf, n, &le) != 0)
            break;
        if (c->have_self && le.entity_id == c->self_entity_id)
            break; /* our own avatar, not a remote one */
        /* Appearance stays at the engine default: the server sends no gender, a
         * constant-0 mount and only cosmetic skin slots that do not map to the DS
         * models (le.skin_*, le.transportation are decoded but not renderable
         * here). Seating a real appearance waits on the server populating it and
         * on an in-world label path — see SETTLED §15. */
        platrevamp_entity_appearance ap = { 0, 0 };
        platrevamp_entity_spawn(&c->ent, le.entity_id, le.x, le.y,
                             mmo_game_dir_to_ds((u8)le.facing), ap);
        break;
    }
    case MMO_GAME_OP_GBA_MOVE: {
        mmo_gba_move gm;
        if (mmo_game_read_gba_move(c->gbuf, n, &gm) != 0)
            break;
        if (c->have_self && gm.entity_id == c->self_entity_id) {
            self_correct(c, gm.bank_id, gm.map_id, gm.x, gm.y, gm.direction);
            break;
        }
        platrevamp_entity_set_target(&c->ent, gm.entity_id, gm.x, gm.y,
                                  mmo_game_dir_to_ds((u8)gm.direction), gm.movement_mode);
        break;
    }
    case MMO_GAME_OP_ENTITY_MOVE: {
        mmo_entity_move em;
        if (mmo_game_read_entity_move(c->gbuf, n, &em) != 0)
            break;
        if (c->have_self && em.entity_id == c->self_entity_id) {
            self_correct(c, -1, -1, em.x, em.y, em.direction); /* NDS move: no bank/map */
            break;
        }
        platrevamp_entity_set_target(&c->ent, em.entity_id, em.x, em.y,
                                  mmo_game_dir_to_ds((u8)em.direction), -1);
        break;
    }
    case MMO_GAME_OP_ENTITY_TURN: {
        u32 id; int facing;
        if (mmo_game_read_face_turn(c->gbuf, n, &id, &facing) != 0)
            break;
        platrevamp_entity_face(&c->ent, id, mmo_game_dir_to_ds((u8)facing));
        break;
    }
    case MMO_GAME_OP_ENTITY_LEAVE: {
        u32 id;
        if (mmo_game_read_entity_leave(c->gbuf, n, &id) == 0)
            platrevamp_entity_despawn(&c->ent, id);
        break;
    }
    case MMO_GAME_OP_ENTITY_DESPAWN: {
        u32 id;
        if (mmo_game_read_entity_despawn(c->gbuf, n, &id) == 0)
            platrevamp_entity_despawn(&c->ent, id);
        break;
    }
    default:
        break; /* not a presence packet — later phases own it */
    }
}

/* In-world presence: decode one frame and feed it to the reconcile model, unless it
 * is a server-driven warp. A warp opens with a MapTransition and then re-sends the
 * map with reloadPlayer set; the client obeys by dropping the old map's entities,
 * re-requesting its player, and re-running the enter window against the arrival
 * burst (which re-seats the self tile and re-streams the new map's entities). The
 * transition/fade/ack frames in between are consumed to keep the inflater in step
 * but carry nothing the client acts on. */
static void handle_in_game(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 opcode;
    size_t n = recv_game_frame(c, body, blen, &opcode);
    if (n == (size_t)-1) { disconnected(c, "in-game frame failed to decode"); return; }

    if (opcode == MMO_GAME_OP_MAP_TRANSITION) {
        /* The map is changing under us: the server has already left the old map's
         * presence group, so forget its entities (and any queued events for them)
         * before the new map's stream arrives. The self tile is re-seated by the
         * arrival's own LoadEntity, so drop it too. The warp's deleteCache throws
         * the map neighbourhood away, so reset the registry to match. */
        c->warping = 1;
        c->have_self = 0;
        c->have_self_tile = 0;
        platrevamp_client_reset_entities(c);
        map_reg_reset(c);
        return;
    }

    if (c->warping && opcode == MMO_GAME_OP_LOAD_MAP) {
        /* The primary destination map. Seat the placement and scene the server
         * chose, then re-request the player to end the transition — the arrival
         * burst (self LoadEntity, NPCs, peers, RenderScreen(true)) follows in the
         * enter window, exactly as it does on a fresh join. Preloaded neighbour maps
         * arrive after this in the enter window and are folded into the registry
         * there. */
        mmo_load_map lm;
        if (mmo_game_read_load_map(c->gbuf, n, &lm) == 0) {
            c->ws.region = lm.region_id;
            c->ws.bank_id = lm.bank_id;
            c->ws.map_id = lm.map_id;
            register_map(c, &lm);
            seat_current_scene(c, &lm);
        }
        if (send_game_packet(c, MMO_GAME_OP_REQ_PLAYER, NULL, 0,
                             "warp: could not request the player") != 0)
            return;
        c->ph = P_GAME_ENTER;
        arm_deadline(c);
        return;
    }

    /* A LoadMap arriving in-world (not during a warp) is a neighbour the server
     * preloaded after a seamless edge crossing — hold it for the next crossing. */
    if (opcode == MMO_GAME_OP_LOAD_MAP) {
        mmo_load_map lm;
        if (mmo_game_read_load_map(c->gbuf, n, &lm) == 0)
            register_map(c, &lm);
        return;
    }

    /* Weather the server changes under the player, independent of a map load. */
    if (opcode == MMO_GAME_OP_WEATHER_MODE) {
        int mode = 0, enabled = 0;
        if (mmo_game_read_map_weather_mode(c->gbuf, n, &mode, &enabled) == 0) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_WEATHER);
            if (e) { e->weather.source = 0; e->weather.mode = mode;
                     e->weather.enabled = enabled; }
        }
        return;
    }
    if (opcode == MMO_GAME_OP_WEATHER_CONTROL) {
        int effect = 0;
        if (mmo_game_read_weather_control(c->gbuf, n, &effect) == 0) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_WEATHER);
            if (e) { e->weather.source = 1; e->weather.effect = effect; }
        }
        return;
    }

    /* The server opened a battle. The overworld no longer decides encounters, so a
     * wild battle begins here — because the server sent it — rather than from a
     * local grass-step RNG roll. The presence/side frames the server sends first
     * (0x0F, 0x6B) fall through to apply_presence and are ignored; this 0x30 is the
     * one the client acts on. */
    if (opcode == MMO_GAME_OP_BATTLE_FIELD_STATE) {
        mmo_battle_field_state bf;
        if (mmo_game_read_battle_field_state(c->gbuf, n, &bf) == 0) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_ENCOUNTER);
            if (e) { e->encounter.wild = bf.wild;
                     e->encounter.background = bf.background; }
        }
        return;
    }

    /* A story flag the server set or cleared under the player (a script advancing
     * progression). Progression is server-owned: update the store to match, then
     * surface the change so a host can re-evaluate story-conditional content. */
    if (opcode == MMO_GAME_OP_STORY_FLAG) {
        int region = 0, flag_id = 0, enabled = 0;
        if (mmo_game_read_story_flag(c->gbuf, n, &region, &flag_id, &enabled) == 0) {
            story_set_flag(&c->story, flag_id, enabled);
            c->ws.flag_count = c->story.set_flag_count;
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_STORY_FLAG);
            if (e) { e->story.region = region; e->story.flag_id = flag_id;
                     e->story.enabled = enabled; }
        }
        return;
    }

    apply_presence(c, opcode, n);
}

/* Advance the reconcile model one frame and drain its render events into the
 * queue, one client event per model event. Called once per pump while in-game, so
 * the model's frame cadence tracks the host's frame rate. */
static void tick_entities(platrevamp_client *c)
{
    platrevamp_entity_event evs[PLATREVAMP_ENTITY_NETID_CEIL];
    int m = platrevamp_entity_tick(&c->ent, evs, PLATREVAMP_ENTITY_NETID_CEIL);
    for (int i = 0; i < m; i++) {
        platrevamp_entity_event *me = &evs[i];
        platrevamp_event_kind k;
        switch (me->kind) {
        case PLATREVAMP_ENTITY_EV_SPAWN:   k = PLATREVAMP_EV_ENTITY_SPAWN;   break;
        case PLATREVAMP_ENTITY_EV_STEP:    k = PLATREVAMP_EV_ENTITY_STEP;    break;
        case PLATREVAMP_ENTITY_EV_TURN:    k = PLATREVAMP_EV_ENTITY_TURN;    break;
        case PLATREVAMP_ENTITY_EV_DESPAWN: k = PLATREVAMP_EV_ENTITY_DESPAWN; break;
        default: continue;
        }
        platrevamp_event *e = evq_push(c, k);
        if (!e)
            break; /* queue full: the host is not draining; drop rather than block */
        e->entity.slot = me->slot;
        e->entity.localid = me->localid;
        e->entity.x = me->x;
        e->entity.z = me->z;
        e->entity.dir = me->dir;
        e->entity.gender = me->appearance.gender;
        e->entity.version = me->appearance.version;
    }
}

/* Dispatch one whole inbound frame to the handler for the current phase. */
static void dispatch_frame(platrevamp_client *c, const u8 *body, size_t blen)
{
    switch (c->ph) {
    case P_LOGIN_HELLO:
        if (on_server_hello(c, body, blen) == 0)
            send_login_request(c);
        break;
    case P_LOGIN_AUTH:    handle_login_response(c, body, blen); break;
    case P_HANDOFF_LIST:  handle_gs_list(c, body, blen); break;
    case P_HANDOFF_NODES: handle_gs_nodes(c, body, blen); break;
    case P_GAME_HELLO:
        if (on_server_hello(c, body, blen) == 0)
            send_join_packet(c);
        break;
    case P_GAME_JOIN:     handle_join_response(c, body, blen); break;
    case P_GAME_CHARLIST: handle_characters_list(c, body, blen); break;
    case P_GAME_SELECT:   handle_select_window(c, body, blen); break;
    case P_GAME_ENTER:    handle_enter_window(c, body, blen); break;
    case P_IN_GAME:       handle_in_game(c, body, blen); break;
    default:
        /* A frame arriving while held with no consumer yet: ignore it. */
        break;
    }
}

/* --- lifecycle --------------------------------------------------------- */

platrevamp_client *platrevamp_client_new(void)
{
    platrevamp_client *c = calloc(1, sizeof *c);
    if (!c)
        return NULL;
    mmo_net_init(&c->net);
    c->ph = P_IDLE;
    c->status = PLATREVAMP_DISCONNECTED;
    return c;
}

void platrevamp_client_free(platrevamp_client *c)
{
    if (!c)
        return;
    mmo_net_close(&c->net);
    mmo_net_read_reset(&c->acc);
    free(c);
}

/* Copy the caller's config into the client's own storage. */
static void adopt_config(platrevamp_client *c, const platrevamp_config *cfg)
{
    snprintf(c->host, sizeof c->host, "%s", cfg->host ? cfg->host : "127.0.0.1");
    snprintf(c->user, sizeof c->user, "%s", cfg->user ? cfg->user : "");
    snprintf(c->pass, sizeof c->pass, "%s", cfg->pass ? cfg->pass : "");
    c->login_port = cfg->login_port ? cfg->login_port : 2106;
    c->game_port = cfg->game_port;
    c->mode = cfg->mode;
    c->timeout_s = cfg->phase_timeout_s > 0 ? cfg->phase_timeout_s : 10;
    c->evq_head = c->evq_tail = 0;
    /* The library caps at the engine's 8-slot remote band; the fused build's glue
     * culls further against the current map's texture headroom (2.5.9). */
    platrevamp_entity_mgr_init(&c->ent, PLATREVAMP_ENTITY_NETID_CEIL);
    c->have_self = 0;
    c->self_entity_id = 0;
    c->have_self_tile = 0;
    c->self_x = c->self_z = 0;
    c->self_dir = 0;
    c->warping = 0;
    memset(&c->ws, 0, sizeof c->ws);
    memset(&c->story, 0, sizeof c->story);
}

int platrevamp_client_start(platrevamp_client *c, const platrevamp_config *cfg)
{
    if (!c || !cfg)
        return -1;
    adopt_config(c, cfg);
    mmo_net_read_reset(&c->acc);

    if (mmo_net_connect(&c->net, c->host, c->login_port) != 0) {
        fail(c, c->net.errmsg[0] ? c->net.errmsg : "connect failed");
        return -1;
    }
    c->ph = P_LOGIN_CONNECT;
    set_status(c, PLATREVAMP_CONNECTING);
    arm_deadline(c);
    return 0;
}

int platrevamp_client_attach_fd(platrevamp_client *c, int fd, const platrevamp_config *cfg)
{
    if (!c || !cfg || c->ph != P_IDLE)
        return -1;
    adopt_config(c, cfg);
    mmo_net_read_reset(&c->acc);
    mmo_net_attach(&c->net, fd);
    begin_handshake(c, P_LOGIN_HELLO, PLATREVAMP_HANDSHAKING);
    return 0;
}

void platrevamp_client_disconnect(platrevamp_client *c)
{
    if (!c)
        return;
    mmo_net_close(&c->net);
    mmo_net_read_reset(&c->acc);
    c->ph = P_DEAD;
    set_status(c, PLATREVAMP_DISCONNECTED);
}

int platrevamp_client_send_move(platrevamp_client *c, int from_x, int from_z,
                             int dir, int running)
{
    if (!c || c->ph != P_IN_GAME)
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_game_write_movement(&body, (s16)from_x, (s16)from_z,
                            mmo_game_dir_from_ds(dir), running);
    int rc = body.err
                 ? (fail(c, "move: could not frame MovementPacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_MOVEMENT, body.data, body.len,
                                    "move: could not send MovementPacket");
    mmo_wbuf_free(&body);

    /* The move went up with the current map's from-tile; if it stepped off a map
     * edge, predict the seamless crossing the server will run for it (it sends no
     * LoadMap for that path). Done after the send so the wire order matches the
     * server's: it acts on the move, then transitions. */
    if (rc == 0)
        try_edge_crossing(c, from_x, from_z, dir);
    return rc;
}

int platrevamp_client_send_chat(platrevamp_client *c, const char *text)
{
    if (!c || c->ph != P_IN_GAME || !text)
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_game_write_chat(&body, text);
    int rc = body.err
                 ? (fail(c, "chat: could not frame ChatMessageSendPacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_CHAT_SEND, body.data, body.len,
                                    "chat: could not send ChatMessageSendPacket");
    mmo_wbuf_free(&body);
    return rc;
}

int platrevamp_client_self_tile(const platrevamp_client *c, int *x, int *z)
{
    if (!c || !c->have_self_tile)
        return -1;
    if (x) *x = c->self_x;
    if (z) *z = c->self_z;
    return 0;
}

const platrevamp_world_state *platrevamp_client_world_state(const platrevamp_client *c)
{
    if (!c || !c->ws.valid)
        return NULL;
    return &c->ws;
}

const platrevamp_story_store *platrevamp_client_story_store(const platrevamp_client *c)
{
    return c ? &c->story : NULL;
}

int platrevamp_story_flag_is_set(const platrevamp_story_store *s, int flag_id)
{
    if (!s)
        return 0;
    for (int i = 0; i < s->set_flag_count; i++)
        if (s->set_flag[i] == flag_id)
            return 1;
    return 0;
}

int platrevamp_story_var_get(const platrevamp_story_store *s, int var_id, s16 *out)
{
    if (!s)
        return 0;
    int k = var_id >= 0x4000 ? var_id - 0x4000 : var_id;
    if (k < 0 || k >= PLATREVAMP_STORY_VARS || !s->var_present[k])
        return 0;
    if (out)
        *out = s->var[k];
    return 1;
}

int platrevamp_world_flag_bit(const platrevamp_story_store *s, int group, int bit)
{
    if (!s || group < 0 || group >= PLATREVAMP_WORLD_FLAG_GROUPS || bit < 0)
        return -1;
    int byte = bit >> 3;
    if (byte >= s->flag_block_len[group])
        return -1;
    return (s->flag_block[group][byte] >> (bit & 7)) & 1;
}

void platrevamp_client_reset_entities(platrevamp_client *c)
{
    if (!c)
        return;
    platrevamp_entity_reset(&c->ent);

    /* Drop any queued ENTITY_* events: they name avatars in the torn-down object
     * table. Compact the ring in place, keeping every other event in order. */
    int r = c->evq_head, w = c->evq_head;
    while (r != c->evq_tail) {
        platrevamp_event_kind k = c->evq[r].kind;
        if (k != PLATREVAMP_EV_ENTITY_SPAWN && k != PLATREVAMP_EV_ENTITY_STEP &&
            k != PLATREVAMP_EV_ENTITY_TURN && k != PLATREVAMP_EV_ENTITY_DESPAWN) {
            if (w != r)
                c->evq[w] = c->evq[r];
            w = (w + 1) % EVQ_CAP;
        }
        r = (r + 1) % EVQ_CAP;
    }
    c->evq_tail = w;
}

/* Is the phase a bounded wait that a silent server should be able to time out? */
static int is_wait_phase(phase p)
{
    switch (p) {
    case P_LOGIN_CONNECT: case P_LOGIN_HELLO: case P_LOGIN_AUTH:
    case P_HANDOFF_LIST:  case P_HANDOFF_NODES:
    case P_GAME_CONNECT:  case P_GAME_HELLO:  case P_GAME_JOIN:
    case P_GAME_CHARLIST: case P_GAME_SELECT: case P_GAME_ENTER:
        return 1;
    default:
        return 0;
    }
}

void platrevamp_client_pump(platrevamp_client *c)
{
    if (!c || c->ph == P_IDLE || c->ph == P_FAILED || c->ph == P_DEAD)
        return;

    mmo_net_pump(&c->net);

    /* A connecting phase completes when the socket reaches CONNECTED. */
    if (c->ph == P_LOGIN_CONNECT || c->ph == P_GAME_CONNECT) {
        if (c->net.state == MMO_NET_CONNECTED) {
            begin_handshake(c,
                            c->ph == P_LOGIN_CONNECT ? P_LOGIN_HELLO : P_GAME_HELLO,
                            c->ph == P_LOGIN_CONNECT ? PLATREVAMP_HANDSHAKING
                                                     : PLATREVAMP_JOINING_GAME);
        } else if (c->net.state == MMO_NET_ERROR || c->net.state == MMO_NET_CLOSED) {
            fail(c, c->net.errmsg[0] ? c->net.errmsg : "connect failed");
            return;
        }
    }

    /* A dead socket in any live phase ends the session as itself: a drop while
     * connecting/handshaking is a failure to establish; a drop once authed or
     * in-game is the close of a session that was up. */
    if (c->net.state == MMO_NET_CLOSED || c->net.state == MMO_NET_ERROR) {
        const char *why = c->net.errmsg[0] ? c->net.errmsg :
                          (c->net.state == MMO_NET_CLOSED ? "server closed the connection"
                                                          : "connection lost");
        if (c->ph == P_LOGIN_HELD || c->ph == P_IN_GAME)
            disconnected(c, why);
        else if (c->ph != P_FAILED && c->ph != P_DEAD)
            fail(c, why);
        return;
    }

    /* Consume every whole frame that has arrived, stepping the FSM per frame. */
    drain_rx(c);
    for (;;) {
        const u8 *body;
        size_t blen;
        mmo_frame_result fr = next_frame(c, &body, &blen);
        if (fr == MMO_FRAME_SHORT)
            break;
        if (fr == MMO_FRAME_BAD) {
            fail(c, "malformed frame from server");
            return;
        }
        phase before = c->ph;
        dispatch_frame(c, body, blen);
        if (c->ph == P_FAILED || c->ph == P_DEAD)
            return;
        /* A phase that connected out to a new socket has no more frames here. */
        if (c->ph == P_GAME_CONNECT && before != P_GAME_CONNECT)
            return;
    }

    /* Advance the presence model one frame and surface its render events. Ticked
     * here, once per pump, so remote avatars keep interpolating between the sparse
     * server updates rather than only on the frames a packet happens to arrive. */
    if (c->ph == P_IN_GAME)
        tick_entities(c);

    /* A wait that has outlived its budget on a silent-but-live link fails loudly
     * rather than hanging forever. */
    if (is_wait_phase(c->ph) && time(NULL) > c->deadline)
        fail(c, "timed out waiting for the server");
}

int platrevamp_client_poll_event(platrevamp_client *c, platrevamp_event *ev)
{
    if (!c || c->evq_head == c->evq_tail)
        return 0;
    *ev = c->evq[c->evq_head];
    c->evq_head = (c->evq_head + 1) % EVQ_CAP;
    return 1;
}

platrevamp_status platrevamp_client_status(const platrevamp_client *c)
{
    return c ? c->status : PLATREVAMP_DISCONNECTED;
}

const char *platrevamp_status_name(platrevamp_status s)
{
    switch (s) {
    case PLATREVAMP_DISCONNECTED:    return "disconnected";
    case PLATREVAMP_CONNECTING:      return "connecting";
    case PLATREVAMP_HANDSHAKING:     return "handshaking";
    case PLATREVAMP_AUTHENTICATING:  return "authenticating";
    case PLATREVAMP_AUTHED:          return "authed";
    case PLATREVAMP_REQUESTING_GAME: return "requesting game server";
    case PLATREVAMP_JOINING_GAME:    return "joining game";
    case PLATREVAMP_IN_GAME:         return "in game";
    case PLATREVAMP_FAILED:          return "failed";
    }
    return "?";
}
