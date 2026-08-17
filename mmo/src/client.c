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
#include <strings.h>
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
#include "region.h"
#include "appearance.h"
#include "battle_anim.h"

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
    P_GAME_CREATE,      /* CreateCharacter sent, awaiting the refreshed list */
    P_GAME_PICK,        /* list in hand; the host picks or creates */
    P_CREATED,          /* the server added the character; session held */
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
    int          allow_undrawable_region;
    char         create_name[MMO_CHAR_NAME_MAX + 1];
    int          create_gender;
    int          create_region;
    int          create_skin_region;
    u16          create_skin_mask;
    u16          create_skin_word[MMO_SKIN_SLOTS];
    int          create_name_overflow;
    int          char_count_before;
    char         select_name[MMO_CHAR_NAME_MAX + 1];
    int          select_index;
    int          select_region;
    int          select_how;
    mmo_character_list chars;
    int          have_chars;
    char         create_error[128];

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
    /* The server-owned party (see platrevamp_party), seated from every party
     * container the server sends and never written back. */
    platrevamp_party party;
    /* The server-owned PC (see platrevamp_storage), seated from every PC container.
     * `mon` is allocated on the first one that carries a record and freed with
     * the client; `ct_scratch` holds one packet's worth of decoded records, which
     * is too large to stand on the stack. */
    platrevamp_storage storage;
    /* The server-owned bag (see platrevamp_bag), seated from every 0x40 snapshot
     * and every 0x42 stack update, and never written back. */
    platrevamp_bag bag;
    /* The server-owned mart (see platrevamp_shop), seated from every 0x23
     * catalog and never written back. */
    platrevamp_shop shop;
    mmo_monster *ct_scratch;
    /* Where the session stands between the overworld and a battle. The server
     * drives every transition (see apply_self_presence); the client only owes it
     * the one acknowledgement that says the overworld is back. The field is
     * the live picture the event stream has built; it is reset when a new
     * fight opens. */
    platrevamp_battle_state battle;
    platrevamp_battle_field field;
    platrevamp_battle_anims anims;
    /* The move offer the server is waiting on, held as the event a host reads it
     * from. Only one is ever open — the server sends the next move a level up
     * taught once this one is answered — so a single slot is the whole model.
     * `have_move_learn` is 0 when nothing is owed. */
    platrevamp_event move_learn;
    int have_move_learn;
    /* The evolution the server is waiting on, held the same way. A second prompt
     * replaces the open one rather than queueing behind it: the game client's
     * evolution screen disposes of the one it is showing when a new one arrives. */
    platrevamp_event evolution;
    int have_evolution;
    /* The server-owned breeding surface: the incubator slots it last sent and the
     * last forecast it answered a pairing with. Neither is ever computed here.
     * `hatched` is filled by seat_party with the party slots whose egg flag the
     * server has just cleared, for the live path to raise events from. */
    platrevamp_incubators incubators;
    platrevamp_breeding_forecast forecast;
    int hatched[PLATREVAMP_PARTY_MAX];
    int hatched_count;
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

    platrevamp_event chat_log[PLATREVAMP_CHAT_LOG];
    int           chat_head, chat_count;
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

/* Tear down the login socket and open the game socket for the advertised
 * target. --gameport still overrides the port; the host is what login
 * handed back, not the login host the caller typed. */
static void connect_game_server(platrevamp_client *c)
{
    char game_host[64];
    char why[128];

    mmo_net_close(&c->net);
    mmo_net_read_reset(&c->acc);
    if (mmo_handoff_pick_host(&c->nodes, c->host, game_host, sizeof game_host,
                              why, sizeof why) != 0) {
        fail(c, why[0] ? why : "handoff: no game-server address");
        return;
    }
    u16 port = c->game_port ? c->game_port
                            : (c->nodes.node_port ? c->nodes.node_port
                                                  : c->nodes.port);
    if (mmo_net_connect(&c->net, game_host, port) != 0) {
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
    if (state != MMO_LOGIN_AUTHED) {
        char why[128];
        mmo_login_explain_refusal(state, why, sizeof why);
        fail(c, why);
        return;
    }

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

/* Fill `out` from the session's create fields. Returns 0, or -1 after failing
 * the session when a choice cannot go on the wire. */
static int fill_create_request(platrevamp_client *c, mmo_create_character *out)
{
    memset(out, 0, sizeof *out);
    out->name = c->create_name;
    out->gender = c->create_gender;
    out->starting_region = c->create_region < 0
                               ? mmo_region_default()
                               : c->create_region;
    out->appearance.region_selection_index =
        c->create_skin_region < 0 ? out->starting_region : c->create_skin_region;

    if (c->create_name_overflow) {
        fail(c, "create: a name is longer than 32 characters");
        return -1;
    }
    if (c->create_name[0] == '\0') {
        fail(c, "create: a name is required");
        return -1;
    }
    if (c->create_gender != 0 && c->create_gender != 1) {
        fail(c, "create: gender is 0 (male) or 1 (female)");
        return -1;
    }
    if (!c->allow_undrawable_region &&
        !mmo_region_is_selectable(out->starting_region)) {
        char why[128];
        if (mmo_region_explain_undrawable(out->starting_region, why, sizeof why) < 0)
            snprintf(why, sizeof why, "a character cannot be made in %s.",
                     mmo_region_name(out->starting_region));
        fail(c, why);
        return -1;
    }

    for (int i = 0; i < MMO_SKIN_SLOTS; i++) {
        if ((c->create_skin_mask & (u16)(1u << i)) == 0)
            continue;
        out->appearance.slot[i].present = 1;
        out->appearance.slot[i].type =
            (u16)(c->create_skin_word[i] & MMO_SKIN_TYPE_MASK);
        out->appearance.slot[i].color =
            (u8)((c->create_skin_word[i] >> MMO_SKIN_COLOR_SHIFT) &
                 MMO_SKIN_COLOR_MASK);
    }
    return 0;
}

static void send_create_character(platrevamp_client *c)
{
    mmo_create_character req;
    if (fill_create_request(c, &req) != 0)
        return;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    if (mmo_game_write_create_character(&body, &req) != 0) {
        mmo_wbuf_free(&body);
        fail(c, "create: could not encode the character");
        return;
    }
    int rc = send_game_packet(c, MMO_GAME_OP_CREATE_CHAR, body.data, body.len,
                              "create: could not send CreateCharacter");
    mmo_wbuf_free(&body);
    if (rc != 0)
        return;
    c->ph = P_GAME_CREATE;
    arm_deadline(c);
}

static void fire_characters(platrevamp_client *c, const mmo_character_ref *ref)
{
    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_CHARACTERS);

    if (!e)
        return;
    e->character.count = ref->count;
    e->character.id = ref->id;
    snprintf(e->character.name, sizeof e->character.name, "%s",
             c->create_name);
    e->character.gender = c->create_gender;
    e->character.region = c->create_region < 0
                              ? mmo_region_default()
                              : c->create_region;
    if (c->have_chars && c->chars.held > 0) {
        int i, newest = c->chars.held - 1;

        e->character.id = c->chars.entry[newest].id;
        for (i = 0; i < c->chars.held; i++) {
            if (c->create_name[0] != '\0'
                && strcasecmp(c->chars.entry[i].name, c->create_name) == 0) {
                e->character.id = c->chars.entry[i].id;
                break;
            }
        }
    }
}

static int store_character_list(platrevamp_client *c, const u8 *plain, size_t n,
                                int count)
{
    mmo_character_list list;

    memset(&list, 0, sizeof list);
    if (count > 0 && mmo_game_read_character_list(plain, n, &list) != 0)
        return -1;
    c->chars = list;
    c->have_chars = 1;
    return 0;
}

static int send_select_character(platrevamp_client *c, int pick)
{
    mmo_wbuf sel;

    if (pick < 0 || pick >= c->chars.held)
        return -1;
    c->ws.character_id = c->chars.entry[pick].id;
    snprintf(c->ws.name, sizeof c->ws.name, "%s", c->chars.entry[pick].name);
    if (c->chars.entry[pick].gender == 0 || c->chars.entry[pick].gender == 1)
        c->ws.gender = c->chars.entry[pick].gender;

    mmo_wbuf_init(&sel);
    mmo_game_write_select_character(&sel, c->chars.entry[pick].id, 0);
    {
        int rc = send_game_packet(c, MMO_GAME_OP_SELECT_CHAR, sel.data, sel.len,
                                  "join: could not select a character");
        mmo_wbuf_free(&sel);
        if (rc != 0)
            return -1;
    }
    c->ph = P_GAME_SELECT;
    arm_deadline(c);
    return 0;
}

/* The character list. Join walks every entry and picks by name, index, region
 * or — with none of those — the first row of the now-ordered list. An empty
 * list means this account has nothing to join as. Create treats empty as the
 * normal first state, submits CreateCharacter, and waits for the list to come
 * back longer than it was. A HOLD join seats the list and waits for the host. */
static void handle_characters_list(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 opcode;
    size_t n = recv_game_frame(c, body, blen, &opcode);
    if (n == (size_t)-1) { fail(c, "join: CharactersList failed checksum/decrypt"); return; }
    if (opcode != MMO_GAME_OP_CHARS_LIST) { fail(c, "join: expected the character list"); return; }

    mmo_character_ref ref;
    if (mmo_game_read_first_character(c->gbuf, n, &ref) != 0) {
        fail(c, "join: malformed CharactersList");
        return;
    }

    if (c->ph == P_GAME_CREATE) {
        if (ref.count <= c->char_count_before) {
            const char *why = !mmo_region_is_selectable(c->create_region < 0
                                                            ? mmo_region_default()
                                                            : c->create_region)
                                  ? "create: the server did not add a character in that region"
                                  : "create: the server did not add a character";
            if (c->select_how == PLATREVAMP_SELECT_HOLD) {
                snprintf(c->create_error, sizeof c->create_error, "%s", why);
                c->ph = P_GAME_PICK;
                fire_characters(c, &ref);
                return;
            }
            fail(c, why);
            return;
        }
        c->create_error[0] = '\0';
        if (store_character_list(c, c->gbuf, n, ref.count) != 0) {
            fail(c, "create: could not walk the new character list");
            return;
        }
        fire_characters(c, &ref);
        c->ph = (c->select_how == PLATREVAMP_SELECT_HOLD) ? P_GAME_PICK : P_CREATED;
        return;
    }

    if (c->mode == PLATREVAMP_MODE_CREATE_CHAR) {
        c->char_count_before = ref.count;
        send_create_character(c);
        return;
    }

    if (c->select_how == PLATREVAMP_SELECT_HOLD) {
        if (store_character_list(c, c->gbuf, n, ref.count) != 0) {
            fail(c, "join: could not walk the character list");
            return;
        }
        c->create_error[0] = '\0';
        fire_characters(c, &ref);
        c->ph = P_GAME_PICK;
        return;
    }

    if (ref.count == 0) {
        fail(c, "join: this account has no character yet");
        return;
    }

    if (c->select_how == PLATREVAMP_SELECT_MANY) {
        fail(c, "join: say one of --character, --index or --region");
        return;
    }
    if (c->select_how == PLATREVAMP_SELECT_BAD) {
        fail(c, "join: unknown region");
        return;
    }

    if (store_character_list(c, c->gbuf, n, ref.count) != 0) {
        fail(c, "join: could not walk the character list");
        return;
    }

    char pick_err[96];
    const char *want_name =
        c->select_how == PLATREVAMP_SELECT_NAME ? c->select_name : NULL;
    int want_index =
        c->select_how == PLATREVAMP_SELECT_INDEX ? c->select_index : -1;
    int want_region =
        c->select_how == PLATREVAMP_SELECT_REGION ? c->select_region : -1;
    int pick = mmo_game_pick_character(&c->chars, want_name, want_index,
                                       want_region, pick_err, sizeof pick_err);
    if (pick < 0) {
        char msg[128];
        snprintf(msg, sizeof msg, "join: %s",
                 pick_err[0] ? pick_err : "could not pick a character");
        fail(c, msg);
        return;
    }

    /* The row we asked to be. SelectedCharacter (s2c 0x04) confirms the same
     * CharacterInfo once the server accepts; until then this is who we are. */
    send_select_character(c, pick);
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

/* Fold one monster into `d`, crossing the id map on the way: the species is the
 * only field a Gen-3 id makes unreadable, and an unmapped one is counted rather
 * than guessed. The party and the PC hold the same record, so both seat one
 * through here. */
static void seat_mon(platrevamp_party_mon *d, const mmo_monster *m)
{
    const char *why = NULL;
    memset(d, 0, sizeof *d);
    d->id = m->id;
    d->dex_id = m->dex_id;
    d->species = mmo_id_species_from_server(m->dex_id, &why);
    d->slot = m->slot;
    d->level = m->level;
    d->hp = m->hp;
    d->xp = m->xp;
    d->egg = m->egg;
    snprintf(d->nickname, sizeof d->nickname, "%s", m->nickname);
    snprintf(d->ot, sizeof d->ot, "%s", m->ot);
    for (int i = 0; i < 4; i++) {
        d->move_id[i] = m->move_id[i];
        d->move_pp[i] = m->move_pp[i];
        d->move_pp_up[i] = m->move_pp_up[i];
        /* An empty slot is 0 on the wire and stays 0; a move the id map has no
         * verified engine correspondence for is counted, not drawn as some other
         * move. */
        d->move[i] = 0;
        if (m->move_id[i]) {
            why = NULL;
            d->move[i] = mmo_id_move_from_server(m->move_id[i], &why);
            if (d->move[i] == MMO_ID_NONE)
                d->move_unmapped++;
        }
    }
    for (int i = 0; i < 6; i++) {
        d->ev[i] = m->ev[i];
        d->iv[i] = m->iv[i];
    }
    d->nature = m->nature;
    d->friendship = m->friendship;
    d->form = m->form;
    d->shiny = (m->rarity & (MMO_RARITY_SHINY | MMO_RARITY_SECRET_SHINY)) != 0;
    d->ability_slot = m->ability_slot;
    d->ability_unrenderable = m->ability_slot == MMO_ABILITY_SLOT_HIDDEN;
}

/* Recount what the engine cannot draw, over the party as it now stands. Counted
 * rather than tracked as members are seated: a merge rewrites one slot in place,
 * and a count kept incrementally through that drifts. */
static void party_count_unmapped(platrevamp_party *p)
{
    p->untranslatable = 0;
    p->unmapped_moves = 0;
    p->hidden_abilities = 0;
    for (int i = 0; i < p->count; i++) {
        if (p->mon[i].species == MMO_ID_NONE)
            p->untranslatable++;
        p->unmapped_moves += p->mon[i].move_unmapped;
        p->hidden_abilities += p->mon[i].ability_unrenderable;
    }
}

/* Apply a party container to the party the client holds, the way the game client
 * applies one: a delete empties the container, `hasChange` replaces it before the
 * records land, and without that flag each record is merged into what is already
 * there, keyed by the monster's own id. Returns 1 if the party changed shape.
 *
 * The party is only ever the server's. Nothing is computed here and nothing is
 * read back from the engine's save: this and the containers that follow it are
 * where the party comes from, in the world-state block and on every later change
 * the server makes. */
static int seat_party(platrevamp_client *c, size_t n)
{
    mmo_pokemon_container ct;
    mmo_monster mons[PLATREVAMP_PARTY_MAX];
    platrevamp_party *p = &c->party;

    if (mmo_game_read_pokemon_container(c->gbuf, n, &ct, mons,
                                        PLATREVAMP_PARTY_MAX) != 0) {
        p->malformed++;
        p->valid = 1;
        return 0;
    }
    if (ct.container != MMO_CONTAINER_PARTY)
        return 0;                         /* a PC or box container: not the party */

    /* Which members were eggs before this container was applied. A hatch is the
     * server clearing that flag on a monster the client already held, and it
     * usually arrives on a container that replaces the party outright, so the
     * comparison has to be against a snapshot rather than against what is left. */
    s64 was_egg[PLATREVAMP_PARTY_MAX];
    int was_egg_count = 0;
    for (int i = 0; i < p->count; i++)
        if (p->mon[i].egg)
            was_egg[was_egg_count++] = p->mon[i].id;
    c->hatched_count = 0;

    p->valid = 1;
    p->trailing = ct.trailing;
    if (ct.deleted) {
        p->count = 0;
        p->total = 0;
        party_count_unmapped(p);
        return 1;
    }
    if (ct.has_change)
        p->count = 0;
    p->total = ct.total;
    for (int i = 0; i < ct.count; i++) {
        int slot = -1;
        for (int j = 0; j < p->count; j++) {
            if (p->mon[j].id == mons[i].id) {
                slot = j;
                break;
            }
        }
        if (slot < 0) {
            if (p->count >= PLATREVAMP_PARTY_MAX)
                continue;                 /* the engine's party cap; count kept above */
            slot = p->count++;
        }
        seat_mon(&p->mon[slot], &mons[i]);
    }
    for (int i = 0; i < p->count; i++) {
        if (p->mon[i].egg)
            continue;
        for (int j = 0; j < was_egg_count; j++) {
            if (was_egg[j] == p->mon[i].id) {
                c->hatched[c->hatched_count++] = i;
                break;
            }
        }
    }
    party_count_unmapped(p);
    /* The party summary in the world-state snapshot is this party, so a host that
     * reads either sees the same thing. */
    c->ws.party_count = p->count;
    c->ws.party_untranslatable = p->untranslatable;
    for (int i = 0; i < PLATREVAMP_PARTY_MAX; i++)
        c->ws.party_species[i] = i < p->count ? p->mon[i].species : 0;
    return 1;
}

/* Fold one already-decoded stack into `d`, crossing the id map on the way: an
 * unmapped item is counted rather than guessed. */
static void seat_bag_stack(platrevamp_bag_stack *d, const mmo_item_stack *s)
{
    const char *why = NULL;
    d->object_id = s->object_id;
    d->item_id = s->item_id;
    d->quantity = s->quantity;
    d->engine_id = mmo_id_item_from_server(s->item_id, &why);
}

static void bag_count_unmapped(platrevamp_bag *b)
{
    b->untranslatable = 0;
    for (int i = 0; i < b->count; i++)
        if (b->stack[i].engine_id == MMO_ID_NONE)
            b->untranslatable++;
}

static void bag_sync_ws(platrevamp_client *c)
{
    c->ws.item_count = c->bag.total;
    c->ws.item_untranslatable = c->bag.untranslatable;
}

/* Find a held stack by the id the update keys on. Object id wins when the
 * wire carried one; otherwise the item id, which is how a snapshot with
 * entity 0 still merges. */
static int bag_find(const platrevamp_bag *b, s64 object_id, u16 item_id)
{
    for (int i = 0; i < b->count; i++) {
        if (object_id != 0 && b->stack[i].object_id == object_id)
            return i;
        if (object_id == 0 && b->stack[i].item_id == item_id)
            return i;
    }
    return -1;
}

static void bag_remove_at(platrevamp_bag *b, int at)
{
    if (at < 0 || at >= b->count)
        return;
    if (at + 1 < b->count)
        b->stack[at] = b->stack[b->count - 1];
    b->count--;
}

/* Apply an ItemStacks snapshot (0x40) to the bag the client holds. replace
 * wipes it first, the way itemStacksPacket is written; without that flag
 * each stack is merged by object id. Quantity 0 removes. Returns 1 if the
 * bag is the server's picture after this packet. */
static int seat_bag_snapshot(platrevamp_client *c, size_t n)
{
    mmo_item_stack scratch[PLATREVAMP_BAG_MAX];
    int total = 0, replace = 0;
    int got = mmo_game_read_item_stacks(c->gbuf, n, scratch, PLATREVAMP_BAG_MAX,
                                        &total, &replace);
    platrevamp_bag *b = &c->bag;

    if (got < 0) {
        b->malformed++;
        b->valid = 1;
        return 0;
    }
    b->valid = 1;
    b->total = total;
    if (replace) {
        b->count = 0;
        b->dropped = 0;
    }
    if (total > got)
        b->dropped += total - got;
    for (int i = 0; i < got; i++) {
        if (scratch[i].quantity <= 0) {
            bag_remove_at(b, bag_find(b, scratch[i].object_id, scratch[i].item_id));
            continue;
        }
        int at = replace ? -1 : bag_find(b, scratch[i].object_id, scratch[i].item_id);
        if (at < 0) {
            if (b->count >= PLATREVAMP_BAG_MAX) {
                b->dropped++;
                continue;
            }
            at = b->count++;
        }
        seat_bag_stack(&b->stack[at], &scratch[i]);
    }
    bag_count_unmapped(b);
    bag_sync_ws(c);
    return 1;
}

/* Apply a single-stack update (0x42). A body that is a battle-side add
 * rather than an item stack is left alone. Quantity 0 removes. */
static int seat_bag_update(platrevamp_client *c, size_t n)
{
    mmo_item_stack one;
    int rc = mmo_game_read_item_stack_update(c->gbuf, n, &one);
    platrevamp_bag *b = &c->bag;

    if (rc < 0) {
        b->malformed++;
        b->valid = 1;
        return 0;
    }
    if (rc == 0)
        return 0;
    b->valid = 1;
    if (one.quantity <= 0) {
        bag_remove_at(b, bag_find(b, one.object_id, one.item_id));
    } else {
        int at = bag_find(b, one.object_id, one.item_id);
        if (at < 0) {
            if (b->count >= PLATREVAMP_BAG_MAX) {
                b->dropped++;
                bag_count_unmapped(b);
                b->total = b->count;
                bag_sync_ws(c);
                return 1;
            }
            at = b->count++;
        }
        seat_bag_stack(&b->stack[at], &one);
    }
    b->total = b->count;
    bag_count_unmapped(b);
    bag_sync_ws(c);
    return 1;
}

/* Apply a mart catalog (s2c 0x23). A close clears the shelf; an open
 * replaces it. */
static int seat_shop(platrevamp_client *c, size_t n)
{
    mmo_shop_item scratch[PLATREVAMP_SHOP_MAX];
    mmo_shop_catalog cat;
    platrevamp_shop *s = &c->shop;
    int i;

    if (mmo_game_read_shop_catalog(c->gbuf, n, &cat, scratch, PLATREVAMP_SHOP_MAX) != 0) {
        s->malformed++;
        s->valid = 1;
        return 0;
    }
    s->valid = 1;
    s->open = cat.open;
    s->kind = cat.kind;
    s->flags = cat.flags;
    s->currency_kind = cat.currency_kind;
    s->npc_entity_id = cat.has_npc ? cat.npc_entity_id : 0;
    s->total = cat.total;
    s->dropped = cat.open && cat.total > PLATREVAMP_SHOP_MAX
                     ? cat.total - PLATREVAMP_SHOP_MAX : 0;
    s->count = 0;
    s->untranslatable = 0;
    if (!cat.open) {
        memset(s->item, 0, sizeof s->item);
        return 1;
    }
    s->count = cat.count;
    for (i = 0; i < s->count; i++) {
        const char *why = NULL;
        s->item[i].item_id = scratch[i].item_id;
        s->item[i].stock = scratch[i].stock;
        s->item[i].price = scratch[i].price;
        s->item[i].engine_id = mmo_id_item_from_server(scratch[i].item_id, &why);
        if (s->item[i].engine_id == MMO_ID_NONE)
            s->untranslatable++;
    }
    return 1;
}

/* The most records one container packet carries: the count is a byte. A PC of
 * 660 therefore arrives in several, the first replacing the container and the
 * rest merging into it. */
#define STORAGE_RECORDS_PER_PACKET 255

/* Apply a PC container to the storage the client holds, on the same terms the
 * party is applied on: a delete empties it, `hasChange` replaces it before the
 * records land, and without that flag each record is merged in, keyed by the
 * monster's own id. Entries are kept in slot order, so a caller reading the list
 * reads the boxes left to right. Returns 1 if the PC changed. */
static int seat_storage(platrevamp_client *c, size_t n)
{
    mmo_pokemon_container ct;
    platrevamp_storage *s = &c->storage;

    if (!c->ct_scratch) {
        c->ct_scratch = calloc(STORAGE_RECORDS_PER_PACKET, sizeof *c->ct_scratch);
        if (!c->ct_scratch)
            return 0;
    }
    if (mmo_game_read_pokemon_container(c->gbuf, n, &ct, c->ct_scratch,
                                        STORAGE_RECORDS_PER_PACKET) != 0) {
        s->malformed++;
        s->valid = 1;
        return 0;
    }
    if (ct.container != MMO_CONTAINER_PC)
        return 0;                         /* the party or a box: not the PC */

    s->valid = 1;
    s->trailing = ct.trailing;
    if (ct.deleted) {
        s->count = 0;
        s->total = 0;
        return 1;
    }
    if (!s->mon) {
        s->mon = calloc(PLATREVAMP_STORAGE_MAX, sizeof *s->mon);
        if (!s->mon) {
            s->malformed++;
            return 0;
        }
    }
    if (ct.has_change) {
        s->count = 0;
        s->dropped = 0;
    }
    s->total = ct.total;
    for (int i = 0; i < ct.count; i++) {
        int at = -1;
        for (int j = 0; j < s->count; j++) {
            if (s->mon[j].id == c->ct_scratch[i].id) {
                at = j;
                break;
            }
        }
        if (at < 0) {
            if (s->count >= PLATREVAMP_STORAGE_MAX) {
                s->dropped++;
                continue;
            }
            at = s->count++;
        }
        seat_mon(&s->mon[at], &c->ct_scratch[i]);
    }
    /* Slot order, so the list reads the way the boxes are drawn. Insertion sort:
     * a merge touches a handful of entries in an already-ordered list. */
    for (int i = 1; i < s->count; i++) {
        platrevamp_party_mon held = s->mon[i];
        int j = i - 1;
        while (j >= 0 && s->mon[j].slot > held.slot) {
            s->mon[j + 1] = s->mon[j];
            j--;
        }
        s->mon[j + 1] = held;
    }
    return 1;
}

/* Apply the incubator slots the server sent. Wear is the server's count, not a
 * local tally: the client holds what it was last told. */
static int seat_incubators(platrevamp_client *c, size_t n)
{
    mmo_incubators in;

    if (mmo_game_read_incubators(c->gbuf, n, &in) != 0)
        return 0;
    c->incubators.valid = 1;
    c->incubators.total = in.total;
    c->incubators.count = in.count;
    for (int i = 0; i < in.count; i++) {
        c->incubators.slot[i].id = in.slot[i].id;
        c->incubators.slot[i].uses_left = in.slot[i].uses_left;
    }
    return 1;
}

/* Apply a breeding forecast. Every number in it is the server's arithmetic; the
 * ids cross the 4.1 map so a host can draw them, and nothing else is touched. */
static int seat_forecast(platrevamp_client *c, size_t n)
{
    mmo_breeding_forecast f;
    platrevamp_breeding_forecast *out = &c->forecast;

    if (mmo_game_read_breeding_forecast(c->gbuf, n, &f) != 0)
        return 0;

    memset(out, 0, sizeof *out);
    out->valid = 1;
    out->parent[0] = f.parent[0];
    out->parent[1] = f.parent[1];
    out->has_preview = f.has_preview;
    if (!f.has_preview)
        return 1;

    const char *why = NULL;
    out->species = f.species;
    out->engine_species = mmo_id_species_from_server((u16)f.species, &why);
    if (out->engine_species == MMO_ID_NONE)
        out->engine_species = 0;
    out->form = f.form;
    out->stat_count = f.stat_count;
    for (int i = 0; i < f.stat_count; i++) {
        out->stat[i].guaranteed = f.stat[i].guaranteed;
        out->stat[i].item_id = f.stat[i].item_id;
        out->stat[i].outcome_count = f.stat[i].outcome_count;
        for (int j = 0; j < f.stat[i].outcome_count; j++) {
            out->stat[i].outcome[j].value = f.stat[i].outcome[j].value;
            out->stat[i].outcome[j].chance = f.stat[i].outcome[j].chance;
            out->stat[i].outcome[j].label = f.stat[i].outcome[j].label;
        }
    }
    out->shininess_count = f.shininess_count;
    for (int i = 0; i < f.shininess_count; i++)
        out->shininess[i] = f.shininess[i];
    out->move_count = f.move_count;
    for (int i = 0; i < f.move_count; i++) {
        out->move_id[i] = f.move_id[i];
        out->move_source[i] = f.move_source[i];
        u16 ds = f.move_id[i] > 0
                     ? mmo_id_move_from_server((u16)f.move_id[i], &why)
                     : MMO_ID_NONE;
        out->move[i] = ds == MMO_ID_NONE ? 0 : ds;
    }
    out->ot = f.ot;
    out->nature = f.nature;
    out->gender_selectable = f.gender_selectable;
    out->gender_cost[0] = f.gender_cost[0];
    out->gender_cost[1] = f.gender_cost[1];
    return 1;
}

/* Fold one already-decoded world-state frame (in c->gbuf, length n) into the
 * session's world-state snapshot. The block carries the server's authoritative
 * overworld state; the packets with state a host seats are read here, and Gen-3
 * ids cross the 4.1 id map at this boundary. The WorldFlagTableReset leads the
 * block and resets the progression store, into which the story flags and the
 * LocalPlayerState variables are then seated. The seven PokemonContainer packets
 * (whose party species already ride LocalPlayerState) are consumed by
 * recv_game_frame to keep the inflater in step. SelectedCharacter seats the
 * name, gender and id the save will show. An unmapped id is counted, never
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
    case MMO_GAME_OP_POKEMON_CONTAINER:
        seat_party(c, n);
        seat_storage(c, n);
        break;
    case MMO_GAME_OP_EGG_INCUBATORS:
        seat_incubators(c, n);
        break;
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
        /* The species list here is a summary of a party the client does not have
         * yet. The party container carries the party itself and arrives later in
         * the same block, so this only fills the summary until it does — once the
         * party is held, the container is what the summary reflects. */
        if (!c->party.valid) {
            c->ws.party_count = ps.party_count;
            c->ws.party_untranslatable = 0;
            for (int i = 0; i < ps.party_count; i++) {
                const char *why = NULL;
                u16 sp = mmo_id_species_from_server(ps.party_dex[i], &why);
                c->ws.party_species[i] = sp;
                if (sp == MMO_ID_NONE)
                    c->ws.party_untranslatable++;
            }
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
    case MMO_GAME_OP_SELECT_CHAR: {
        mmo_character ch;

        if (mmo_game_read_selected_character(c->gbuf, n, &ch) != 0)
            break;
        if (ch.id != 0)
            c->ws.character_id = ch.id;
        if (ch.name[0] != '\0')
            snprintf(c->ws.name, sizeof c->ws.name, "%s", ch.name);
        if (ch.gender == 0 || ch.gender == 1)
            c->ws.gender = ch.gender;
        break;
    }
    case MMO_GAME_OP_ITEM_STACKS:
        seat_bag_snapshot(c, n);
        break;
    case MMO_GAME_OP_ITEM_STACK_UPDATE:
        seat_bag_update(c, n);
        break;
    case MMO_GAME_OP_LOCAL_CHAR_DELTA: {
        mmo_local_character_delta d;
        if (mmo_game_read_local_character_delta(c->gbuf, n, &d) == 0 && d.has_money)
            c->ws.money = d.money;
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
static void apply_chat(platrevamp_client *c, u8 opcode, size_t n);

static void handle_select_window(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 opcode;
    size_t n = recv_game_frame(c, body, blen, &opcode);
    if (n == (size_t)-1) { fail(c, "join: world-state frame failed to decode"); return; }

    seat_world_state(c, opcode, n);
    apply_chat(c, opcode, n);

    if (opcode != MMO_GAME_OP_LOAD_MAP)
        return; /* part of the block, not the trigger */

    /* LoadMap closes the block: the snapshot is complete and a host may seat it.
     * The LoadMap is the authoritative placement — read its region/bank/map from
     * the header, which is where the bank id (absent from LocalPlayerState) comes
     * from — and its scene (weather/lighting/map type), which a host renders from
     * server state. This is a fresh map set, so start the registry from it. */
    mmo_load_map lm;
    if (mmo_game_read_load_map(c->gbuf, n, &lm) == 0) {
        /* The server may place a character in a world this build has no maps
         * for — every account that predates one-world Sinnoh has such a
         * character. There is nothing to draw, so say which region it is and
         * what is missing rather than joining onto an empty screen. */
        if (!mmo_region_is_drawable(lm.region_id) && !c->allow_undrawable_region) {
            char why[128];
            mmo_region_explain_undrawable(lm.region_id, why, sizeof why);
            fail(c, why);
            return;
        }
        c->ws.region = lm.region_id;
        c->ws.bank_id = lm.bank_id;
        c->ws.map_id = lm.map_id;
        map_reg_reset(c);
        c->map_region = lm.region_id;
        register_map(c, &lm);
        seat_current_scene(c, &lm);
    }
    c->ws.valid = 1;
    /* LocalPlayerState already named the spawn tile. Use it as the from-tile
     * until the self LoadEntity arrives — and still use it if that packet is
     * dropped. Field z is the server's y. */
    if (!c->have_self_tile) {
        c->self_x = c->ws.x;
        c->self_z = c->ws.y;
        c->have_self_tile = 1;
    }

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

    /* SelectedCharacter follows the world-state LoadMap, so it lands in this
     * window. Seat it the same way the select window would. */
    if (opcode == MMO_GAME_OP_SELECT_CHAR)
        seat_world_state(c, opcode, n);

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
    apply_chat(c, opcode, n);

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
        /* Gender picks the trainer model. A kept SkinSet that names a catalog
         * body (type >= 512) is seated as that object-event sprite; anything
         * else in the SkinSet is recorded and not drawn. A prefix, when the
         * packet carries one, is drawn ahead of the name in brackets and with
         * no space — the shape the game client itself composes. */
        platrevamp_entity_appearance ap;
        int body_gfx;

        memset(&ap, 0, sizeof ap);
        ap.gender = (uint8_t)(le.gender & 1);
        ap.skins = le.appearance;
        body_gfx = mmo_appearance_resolve(ap.gender, &le.appearance);
        if (body_gfx != mmo_appearance_gender_gfx(ap.gender)) {
            ap.has_body = 1;
            ap.gfx = body_gfx;
        }
        if (le.name_prefix[0] != '\0')
            snprintf(ap.name, sizeof ap.name, "[%s]%s", le.name_prefix, le.name);
        else
            snprintf(ap.name, sizeof ap.name, "%s", le.name);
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
    case MMO_GAME_OP_ENTITY_SNAP: {
        mmo_entity_snap sn;
        if (mmo_game_read_entity_snap(c->gbuf, n, &sn) != 0)
            break;
        if (c->have_self && sn.entity_id == c->self_entity_id) {
            self_correct(c, sn.bank_id, sn.map_id, sn.x, sn.y, sn.direction);
            break;
        }
        /* The game client drops the entity's queued walk and places it. The
         * model has no teleport, so a remote pose is seated as a target and
         * walked to — right for the one-tile hops a cutscene uses, visibly
         * wrong for a long reposition. */
        platrevamp_entity_set_target(&c->ent, sn.entity_id, sn.x, sn.y,
                                  mmo_game_dir_to_ds((u8)sn.direction),
                                  sn.movement_mode);
        break;
    }
    case MMO_GAME_OP_ENTITY_TURN: {
        u32 id; int facing;
        if (mmo_game_read_face_turn(c->gbuf, n, &id, &facing) != 0)
            break;
        if (facing == -1) {
            if (c->have_self_tile)
                platrevamp_entity_face_toward(&c->ent, id, c->self_x, c->self_z);
        } else if (facing >= 0 && facing <= 3) {
            platrevamp_entity_face(&c->ent, id, mmo_game_dir_to_ds((u8)facing));
        }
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

static platrevamp_battle_field *field_of(platrevamp_client *c, u32 entity_id)
{
    int i;
    if (entity_id == 0)
        return NULL;
    for (i = 0; i < c->field.n_mons; i++)
        if (c->field.mon[i].entity_id == entity_id)
            return &c->field;
    if (c->field.n_mons >= PLATREVAMP_BATTLE_MONS)
        return &c->field;
    i = c->field.n_mons++;
    memset(&c->field.mon[i], 0, sizeof c->field.mon[i]);
    c->field.mon[i].entity_id = entity_id;
    c->field.mon[i].hp = -1;
    c->field.mon[i].max_hp = -1;
    c->field.mon[i].faint = -1;
    return &c->field;
}

static int field_index(platrevamp_client *c, u32 entity_id)
{
    int i;
    if (!field_of(c, entity_id))
        return -1;
    for (i = 0; i < c->field.n_mons; i++)
        if (c->field.mon[i].entity_id == entity_id)
            return i;
    return -1;
}

static void apply_delta_to_field(platrevamp_client *c, const mmo_battle_entity_delta *d)
{
    int i = field_index(c, d->entity_id);
    if (i < 0)
        return;
    if (d->hp >= 0)
        c->field.mon[i].hp = d->hp;
    if (d->faint >= 0)
        c->field.mon[i].faint = d->faint;
    if (d->species >= 0)
        c->field.mon[i].species = d->species;
    if (d->xp_level >= 0)
        c->field.mon[i].level = d->xp_level;
    if (d->level >= 0)
        c->field.mon[i].level = d->level;
    if (d->xp >= 0)
        c->field.mon[i].xp = d->xp;
    if (d->have_stats) {
        c->field.mon[i].have_stats = 1;
        memcpy(c->field.mon[i].stats, d->stats, sizeof d->stats);
        /* A level-up is stats without an experience group. A catch
         * delta carries both on a brand-new entity. */
        if (!(d->mask & MMO_BATTLE_DELTA_EXPERIENCE))
            c->field.leveled = 1;
    }
}

static void apply_move_to_field(platrevamp_client *c, const mmo_battle_move_event *mv)
{
    int t, s, i;
    field_of(c, mv->source_entity);
    for (t = 0; t < mv->n_targets; t++) {
        field_of(c, mv->target[t].entity_id);
        for (s = 0; s < mv->target[t].n_subs; s++) {
            const mmo_battle_sub_event *sub = &mv->target[t].sub[s];
            u32 id = mv->target[t].entity_id;
            if (sub->type != MMO_BATTLE_SUB_HP)
                continue;
            i = field_index(c, id);
            if (i >= 0) {
                c->field.mon[i].hp = sub->hp;
                if (sub->hp < 1)
                    c->field.mon[i].faint = 1;
            }
        }
    }
}

static void apply_switch_to_field(platrevamp_client *c, const mmo_battle_switch_in *sw)
{
    int i;
    if (sw->entity_id == 0)
        return;
    i = field_index(c, sw->entity_id);
    if (i < 0)
        return;
    c->field.mon[i].species = sw->species;
    c->field.mon[i].level = sw->level;
    if (sw->full_block) {
        c->field.mon[i].hp = sw->hp;
        c->field.mon[i].max_hp = sw->max_hp;
    }
}

static void apply_battle_event(platrevamp_client *c, u8 opcode, size_t n)
{
    platrevamp_event *e;
    platrevamp_event ev;
    memset(&ev, 0, sizeof ev);
    ev.kind = PLATREVAMP_EV_BATTLE_EVENT;
    ev.battle.opcode = opcode;

    switch (opcode) {
    case MMO_GAME_OP_BATTLE_ENTITY_DELTA: {
        mmo_battle_entity_delta d;
        if (mmo_game_read_battle_entity_delta(c->gbuf, n, &d) != 0)
            return;
        apply_delta_to_field(c, &d);
        ev.battle.entity_id = d.entity_id;
        ev.battle.kind = (int)d.mask;
        ev.battle.hp = d.hp;
        break;
    }
    case MMO_GAME_OP_BATTLE_MOVE_EVENT: {
        mmo_battle_move_event mv;
        if (mmo_game_read_battle_move_event(c->gbuf, n, &mv) != 0)
            return;
        apply_move_to_field(c, &mv);
        ev.battle.entity_id = mv.source_entity;
        ev.battle.move = mv.source_move;
        ev.battle.kind = mv.kind;
        ev.battle.n_targets = mv.n_targets;
        if (mv.n_targets > 0 && mv.target[0].n_subs > 0
            && mv.target[0].sub[0].type == MMO_BATTLE_SUB_HP)
            ev.battle.hp = mv.target[0].sub[0].hp;
        c->anims.n = mmo_battle_map_move(&mv, c->anims.cmd,
                                         MMO_BATTLE_ANIM_MAX);
        if (c->anims.n < 0)
            c->anims.n = 0;
        if (c->anims.n > MMO_BATTLE_ANIM_MAX)
            c->anims.n = MMO_BATTLE_ANIM_MAX;
        break;
    }
    case MMO_GAME_OP_BATTLE_SWITCH_IN: {
        mmo_battle_switch_in sw;
        if (mmo_game_read_battle_switch_in(c->gbuf, n, &sw) != 0)
            return;
        apply_switch_to_field(c, &sw);
        c->field.switch_owed = 0;
        ev.battle.entity_id = sw.entity_id;
        ev.battle.kind = sw.new_slot;
        ev.battle.hp = sw.hp;
        c->anims.n = mmo_battle_map_switch(&sw, c->anims.cmd,
                                           MMO_BATTLE_ANIM_MAX);
        if (c->anims.n < 0)
            c->anims.n = 0;
        break;
    }
    case MMO_GAME_OP_BATTLE_SLOT_FLAG: {
        mmo_battle_slot_flag fl;
        if (mmo_game_read_battle_slot_flag(c->gbuf, n, &fl) != 0)
            return;
        ev.battle.kind = fl.immediate;
        ev.battle.hp = fl.slot;
        if (!fl.immediate) {
            c->field.switch_owed = 1;
            c->anims.n = mmo_battle_map_switch_prompt(c->anims.cmd,
                                                      MMO_BATTLE_ANIM_MAX);
            if (c->anims.n < 0)
                c->anims.n = 0;
        } else {
            c->field.switch_owed = 0;
        }
        break;
    }
    case MMO_GAME_OP_BATTLE_LIST_EVENT: {
        mmo_battle_list_event le;
        if (mmo_game_read_battle_list_event(c->gbuf, n, &le) != 0)
            return;
        ev.battle.kind = le.sub_kind;
        ev.battle.hp = le.value;
        if (le.sub_kind == MMO_BATTLE_LIST_CATCH) {
            c->field.caught = 1;
            c->field.caught_item = le.value;
            ev.battle.entity_id = c->field.caught_id;
            c->anims.n = mmo_battle_map_catch(le.value, c->field.caught_id,
                                              c->anims.cmd,
                                              MMO_BATTLE_ANIM_MAX);
            if (c->anims.n < 0)
                c->anims.n = 0;
        }
        break;
    }
    case MMO_GAME_OP_SOCIAL_LIST_ADD: {
        mmo_monster mon;
        if (mmo_game_read_monster(c->gbuf, n, &mon) != 0)
            return;
        c->field.caught_id = (u32)mon.id;
        c->field.caught_species = mon.dex_id;
        ev.battle.entity_id = (u32)mon.id;
        ev.battle.kind = mon.dex_id;
        ev.battle.hp = mon.hp;
        break;
    }
    case MMO_GAME_OP_BATTLE_STAT_COUNTERS: {
        mmo_battle_stat_counters sc;
        if (mmo_game_read_battle_stat_counters(c->gbuf, n, &sc) != 0)
            return;
        c->field.xp_gained = sc.base;
        ev.battle.entity_id = sc.entity_id;
        ev.battle.kind = sc.base;
        c->anims.n = mmo_battle_map_reward(sc.entity_id, sc.base,
                                           c->field.leveled, c->anims.cmd,
                                           MMO_BATTLE_ANIM_MAX);
        if (c->anims.n < 0)
            c->anims.n = 0;
        break;
    }
    case MMO_GAME_OP_BATTLE_BULK_STATE: {
        mmo_battle_bulk_state bs;
        if (mmo_game_read_battle_bulk_state(c->gbuf, n, &bs) != 0)
            return;
        c->field.ended = 1;
        c->field.prize = bs.prize;
        ev.battle.kind = bs.phase;
        ev.battle.hp = bs.prize;
        break;
    }
    case MMO_GAME_OP_BATTLE_QUEUED_EVENT: {
        mmo_battle_queued q;
        if (mmo_game_read_battle_queued(c->gbuf, n, &q) != 0)
            return;
        c->field.prompt = q.flag;
        ev.battle.kind = q.value;
        break;
    }
    case MMO_GAME_OP_BATTLE_SLOT_EVENT: {
        mmo_battle_slot_event sl;
        if (mmo_game_read_battle_slot_event(c->gbuf, n, &sl) != 0)
            return;
        ev.battle.kind = sl.event_type;
        break;
    }
    default:
        return;
    }

    c->field.n_events++;
    e = evq_push(c, PLATREVAMP_EV_BATTLE_EVENT);
    if (e)
        e->battle = ev.battle;
}

/* The battle scene's two doors, both of them the server's to open.
 *
 * The way in is the presence the server sends the player before it describes the
 * fight, and the way out is the same packet with the overworld status on it. The
 * retail client keys its own teardown on its battle scene draining rather than on
 * one packet, so there is nothing to copy there; presence is the only frame the
 * server sends this player alone on both paths out of a battle — a flee and a
 * finish — and its layout is the retail client's own reader. The alternative was
 * the bulk state (0x31), which is broadcast to the whole battle rather than to
 * the player, and whose flag byte our server composes out of a constant blob, so
 * keying on it would mean inventing a meaning for a byte nothing has established.
 *
 * The way out is also owed an acknowledgement: the server holds the finished
 * battle open — its rewards unspent and the next encounter refused — until the
 * client says it is back on the map, which it does with an empty MapLoadedAck.
 * That is the retail client's own answer, taken from a session of it: five wild
 * battles, five empty 0x33s, and none after a plain map load. It goes as soon as
 * the presence lands, because this client's overworld is never torn down and so
 * is never not ready; a host with a battle scene to unload wants the event. */
static void apply_self_presence(platrevamp_client *c, int status)
{
    if (status == MMO_PRESENCE_IN_BATTLE) {
        if (c->battle == PLATREVAMP_BATTLE_NONE) {
            c->battle = PLATREVAMP_BATTLE_ENTERING;
            memset(&c->field, 0, sizeof c->field);
            memset(&c->anims, 0, sizeof c->anims);
        }
        return;
    }
    if (status != MMO_PRESENCE_OVERWORLD || c->battle == PLATREVAMP_BATTLE_NONE)
        return;

    c->battle = PLATREVAMP_BATTLE_NONE;
    if (send_game_packet(c, MMO_GAME_OP_MAP_LOADED_ACK, NULL, 0,
                         "battle: could not acknowledge the overworld") != 0)
        return;
    evq_push(c, PLATREVAMP_EV_BATTLE_END);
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

    apply_chat(c, opcode, n);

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

    /* Which scene the server holds an entity in. For the local player it is the
     * battle scene's door, both ways; for anyone else it is a peer's state, which
     * nothing here draws yet. */
    if (opcode == MMO_GAME_OP_ENTITY_PRESENCE) {
        mmo_entity_presence pr;
        if (mmo_game_read_entity_presence(c->gbuf, n, &pr) == 0 &&
            c->have_self && pr.entity_id == c->self_entity_id)
            apply_self_presence(c, pr.status);
        return;
    }

    /* The server opened a battle. The overworld no longer decides encounters, so a
     * wild battle begins here — because the server sent it — rather than from a
     * local grass-step RNG roll. The side frame the server sends alongside (0x6B)
     * falls through to apply_presence and is ignored; this 0x30 is the one that
     * describes the fight, and it is what puts the scene up. */
    if (opcode == MMO_GAME_OP_BATTLE_FIELD_STATE) {
        mmo_battle_field_state bf;
        if (mmo_game_read_battle_field_state(c->gbuf, n, &bf) == 0) {
            c->battle = PLATREVAMP_BATTLE_ACTIVE;
            memset(&c->field, 0, sizeof c->field);
            c->field.valid = 1;
            c->anims.n = 0;
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_ENCOUNTER);
            if (e) { e->encounter.wild = bf.wild;
                     e->encounter.background = bf.background; }
        }
        return;
    }

    /* The ordered event stream that drives the presenter. A body this side
     * cannot walk is dropped rather than guessed: the inflater stays in step
     * either way, and a later packet with a known shape still lands. */
    if (opcode == MMO_GAME_OP_BATTLE_ENTITY_DELTA
        || opcode == MMO_GAME_OP_BATTLE_MOVE_EVENT
        || opcode == MMO_GAME_OP_BATTLE_SWITCH_IN
        || opcode == MMO_GAME_OP_BATTLE_STAT_COUNTERS
        || opcode == MMO_GAME_OP_BATTLE_BULK_STATE
        || opcode == MMO_GAME_OP_BATTLE_QUEUED_EVENT
        || opcode == MMO_GAME_OP_BATTLE_SLOT_EVENT
        || opcode == MMO_GAME_OP_BATTLE_SLOT_FLAG
        || opcode == MMO_GAME_OP_BATTLE_LIST_EVENT
        || (opcode == MMO_GAME_OP_SOCIAL_LIST_ADD
            && c->battle == PLATREVAMP_BATTLE_ACTIVE)) {
        apply_battle_event(c, opcode, n);
        return;
    }

    /* The server changed a monster container under the player — a heal at a
     * Center, a caught monster, a level. The party is the server's, so the client
     * takes what it is sent and tells the host to redraw. */
    if (opcode == MMO_GAME_OP_POKEMON_CONTAINER) {
        if (seat_party(c, n)) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_PARTY);
            if (e) { e->party.count = c->party.count;
                     e->party.total = c->party.total; }
            /* An egg the server has stopped calling an egg has hatched. The
             * client did not count a step or decide anything: the flag came off
             * the record it was sent. */
            for (int i = 0; i < c->hatched_count; i++) {
                const platrevamp_party_mon *m = &c->party.mon[c->hatched[i]];
                platrevamp_event *h = evq_push(c, PLATREVAMP_EV_EGG_HATCH);
                if (!h)
                    break;
                h->hatch.monster_id = m->id;
                h->hatch.party_index = c->hatched[i];
                h->hatch.species = m->dex_id;
                h->hatch.engine_species = m->species;
            }
        }
        if (seat_storage(c, n)) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_STORAGE);
            if (e) { e->storage.count = c->storage.count;
                     e->storage.total = c->storage.total; }
        }
        return;
    }

    /* The server replaced the bag, or changed one stack. The bag is the
     * server's, so the client takes what it is sent and tells the host to
     * redraw. A 0x42 that is a battle-side add (no item tag) is left alone. */
    if (opcode == MMO_GAME_OP_ITEM_STACKS) {
        if (seat_bag_snapshot(c, n)) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_BAG);
            if (e) { e->bag.count = c->bag.count;
                     e->bag.total = c->bag.total; }
        }
        return;
    }
    if (opcode == MMO_GAME_OP_ITEM_STACK_UPDATE) {
        if (seat_bag_update(c, n)) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_BAG);
            if (e) { e->bag.count = c->bag.count;
                     e->bag.total = c->bag.total; }
        }
        return;
    }

    /* The server opened or closed a mart. The shelf is the server's, so
     * the client takes what it is sent. Buy and sell are intents; the
     * bag and cash that follow a settlement are what then change. */
    if (opcode == MMO_GAME_OP_SHOP_CATALOG) {
        if (seat_shop(c, n)) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_SHOP);
            if (e) {
                e->shop.open = c->shop.open;
                e->shop.count = c->shop.count;
                e->shop.total = c->shop.total;
            }
        }
        return;
    }

    /* The server set the cash balance. The number is absolute, not a delta
     * to add: shop settlement and a blackout both send the balance after
     * the change. The join's LocalPlayerState already seated it; this is
     * a live replacement. */
    if (opcode == MMO_GAME_OP_LOCAL_CHAR_DELTA) {
        mmo_local_character_delta d;
        if (mmo_game_read_local_character_delta(c->gbuf, n, &d) == 0 && d.has_money) {
            c->ws.money = d.money;
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_MONEY);
            if (e)
                e->money.money = d.money;
        }
        return;
    }

    /* The server answered a pairing. Which egg two parents make is entirely the
     * server's arithmetic — this holds the answer and tells the host to draw it. */
    if (opcode == MMO_GAME_OP_BREEDING_FORECAST) {
        if (seat_forecast(c, n)) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_BREEDING_FORECAST);
            if (e) {
                e->breeding.has_preview = c->forecast.has_preview;
                e->breeding.species = c->forecast.species;
                e->breeding.gender_selectable = c->forecast.gender_selectable;
            }
        }
        return;
    }

    /* The incubator slots and what is left of each one's wear. */
    if (opcode == MMO_GAME_OP_EGG_INCUBATORS) {
        if (seat_incubators(c, n)) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_EGG_INCUBATORS);
            if (e) { e->incubators.count = c->incubators.count;
                     e->incubators.total = c->incubators.total; }
        }
        return;
    }

    /* A party monster gained a move. A slot means the server already put it
     * there; no slot means the moveset was full and it is waiting for an answer,
     * which is the one case the client has to hold on to. */
    if (opcode == MMO_GAME_OP_MOVE_LEARN_PROMPT) {
        mmo_move_learn ml;
        if (mmo_game_read_move_learn(c->gbuf, n, &ml) == 0) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_MOVE_LEARN);
            platrevamp_event ev;
            memset(&ev, 0, sizeof ev);
            ev.kind = PLATREVAMP_EV_MOVE_LEARN;
            ev.move_learn.monster_id = ml.monster_id;
            ev.move_learn.slot = ml.slot;
            ev.move_learn.move_id = ml.move_id;
            ev.move_learn.engine_move_id = -1;
            if (ml.move_id > 0) {
                const char *why = NULL;
                u16 ds = mmo_id_move_from_server((u16)ml.move_id, &why);
                if (ds != MMO_ID_NONE)
                    ev.move_learn.engine_move_id = (int)ds;
            }
            ev.move_learn.party_index = -1;
            for (int i = 0; i < c->party.count; i++) {
                if (c->party.mon[i].id == ml.monster_id) {
                    ev.move_learn.party_index = i;
                    break;
                }
            }
            if (ml.slot == MMO_MOVE_LEARN_NO_SLOT) {
                c->move_learn = ev;
                c->have_move_learn = 1;
            }
            if (e)
                *e = ev;
        }
        return;
    }

    /* The server has decided a monster evolves. Nothing about the species is
     * decided here and nothing is applied to the party: what the client holds
     * keeps the species it had until the container comes back. The prompt is held
     * because the server is waiting for an answer. */
    if (opcode == MMO_GAME_OP_EVOLUTION_PROMPT) {
        mmo_evolution ev0;
        if (mmo_game_read_evolution(c->gbuf, n, &ev0) == 0) {
            platrevamp_event *e = evq_push(c, PLATREVAMP_EV_EVOLUTION);
            platrevamp_event ev;
            memset(&ev, 0, sizeof ev);
            ev.kind = PLATREVAMP_EV_EVOLUTION;
            ev.evolution.monster_id = ev0.monster_id;
            ev.evolution.species = ev0.species;
            ev.evolution.cancelable = ev0.cancelable;
            if (ev0.species > 0) {
                const char *why = NULL;
                u16 ds = mmo_id_species_from_server((u16)ev0.species, &why);
                if (ds != MMO_ID_NONE)
                    ev.evolution.engine_species = ds;
            }
            /* The game client resolves the id against every container, so the PC
             * is searched too rather than assuming a party monster. */
            ev.evolution.party_index = -1;
            ev.evolution.storage_index = -1;
            for (int i = 0; i < c->party.count; i++) {
                if (c->party.mon[i].id == ev0.monster_id) {
                    ev.evolution.party_index = i;
                    ev.evolution.from_species = c->party.mon[i].dex_id;
                    break;
                }
            }
            if (ev.evolution.party_index < 0 && c->storage.mon) {
                for (int i = 0; i < c->storage.count; i++) {
                    if (c->storage.mon[i].id == ev0.monster_id) {
                        ev.evolution.storage_index = i;
                        ev.evolution.from_species = c->storage.mon[i].dex_id;
                        break;
                    }
                }
            }
            c->evolution = ev;
            c->have_evolution = 1;
            if (e)
                *e = ev;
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

/* A ChatMessage the server delivered — a player line, a join notice, a
 * command reply. Seat it in the ring and surface it; a window draws from
 * the event and the ring. */
static void apply_chat(platrevamp_client *c, u8 opcode, size_t n)
{
    mmo_chat ch;
    platrevamp_event *e;
    int slot;

    if (opcode != MMO_GAME_OP_CHAT)
        return;
    if (mmo_game_read_chat(c->gbuf, n, &ch) != 0)
        return;

    if (c->chat_count < PLATREVAMP_CHAT_LOG) {
        slot = (c->chat_head + c->chat_count) % PLATREVAMP_CHAT_LOG;
        c->chat_count++;
    } else {
        slot = c->chat_head;
        c->chat_head = (c->chat_head + 1) % PLATREVAMP_CHAT_LOG;
    }
    e = &c->chat_log[slot];
    memset(e, 0, sizeof *e);
    e->kind = PLATREVAMP_EV_CHAT;
    e->chat.type = ch.type;
    e->chat.language = ch.language;
    e->chat.sender_id = ch.sender_id;
    snprintf(e->chat.sender, sizeof e->chat.sender, "%s", ch.sender);
    snprintf(e->chat.text, sizeof e->chat.text, "%s", ch.text);

    e = evq_push(c, PLATREVAMP_EV_CHAT);
    if (e)
        e->chat = c->chat_log[slot].chat;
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
        e->entity.has_body = me->appearance.has_body;
        e->entity.gfx = me->appearance.gfx;
        memcpy(e->entity.name, me->appearance.name, sizeof e->entity.name);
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
    case P_GAME_CREATE:   handle_characters_list(c, body, blen); break;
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
    free(c->storage.mon);
    free(c->ct_scratch);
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
    c->allow_undrawable_region = cfg->allow_undrawable_region;
    snprintf(c->create_name, sizeof c->create_name,
             "%s", cfg->create_name ? cfg->create_name : "");
    c->create_name_overflow =
        cfg->create_name && strlen(cfg->create_name) > MMO_CHAR_NAME_MAX;
    c->create_gender = cfg->create_gender;
    c->create_region = cfg->create_region;
    c->create_skin_region = cfg->create_skin_region;
    c->create_skin_mask = cfg->create_skin_mask;
    memcpy(c->create_skin_word, cfg->create_skin_word, sizeof c->create_skin_word);
    c->char_count_before = -1;
    snprintf(c->select_name, sizeof c->select_name,
             "%s", cfg->select_name ? cfg->select_name : "");
    c->select_index = cfg->select_index;
    c->select_region = cfg->select_region;
    c->select_how = cfg->select_how;
    memset(&c->chars, 0, sizeof c->chars);
    c->have_chars = 0;
    c->create_error[0] = '\0';
    c->evq_head = c->evq_tail = 0;
    c->chat_head = c->chat_count = 0;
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
    memset(&c->party, 0, sizeof c->party);
    memset(&c->bag, 0, sizeof c->bag);
    memset(&c->shop, 0, sizeof c->shop);
    memset(&c->move_learn, 0, sizeof c->move_learn);
    c->have_move_learn = 0;
    memset(&c->evolution, 0, sizeof c->evolution);
    c->have_evolution = 0;
    memset(&c->incubators, 0, sizeof c->incubators);
    memset(&c->forecast, 0, sizeof c->forecast);
    c->hatched_count = 0;
    /* Keep the PC's allocation across a restart and drop only what it held: the
     * next session refills it from the world-state block. */
    platrevamp_party_mon *held = c->storage.mon;
    memset(&c->storage, 0, sizeof c->storage);
    c->storage.mon = held;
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

    /* The server never echoes an accepted step, so the from-tile has to move
     * here or the next send is a desync. One tile in `dir`; a ledge hop that
     * lands two tiles away heals on the snap-back. An off-edge step then
     * predicts the crossing the server will run (it sends no LoadMap). */
    if (rc == 0) {
        int nx = from_x, nz = from_z;

        switch (dir) {
        case 0: nz--; break; /* NORTH */
        case 1: nz++; break; /* SOUTH */
        case 2: nx--; break; /* WEST */
        case 3: nx++; break; /* EAST */
        default: break;
        }
        c->self_x = nx;
        c->self_z = nz;
        c->self_dir = dir;
        c->have_self_tile = 1;
        try_edge_crossing(c, from_x, from_z, dir);
    }
    return rc;
}

int platrevamp_client_send_face(platrevamp_client *c, int dir)
{
    if (!c || c->ph != P_IN_GAME)
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_game_write_face(&body, mmo_game_dir_from_ds(dir));
    int rc = body.err
                 ? (fail(c, "face: could not frame FaceDirectionPacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_FACE, body.data, body.len,
                                    "face: could not send FaceDirectionPacket");
    mmo_wbuf_free(&body);
    if (rc == 0)
        c->self_dir = dir;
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

/* The slot range a container addresses. Both come from the game client: it sizes
 * container 0 at 660 and container 1 at the party's six. */
static int container_slots(int container)
{
    if (container == PLATREVAMP_CONTAINER_PC)
        return PLATREVAMP_STORAGE_MAX;
    if (container == PLATREVAMP_CONTAINER_PARTY)
        return PLATREVAMP_PARTY_MAX;
    return 0;
}

int platrevamp_client_move_pokemon(platrevamp_client *c, int from_container,
                                int from_slot, int to_container, int to_slot)
{
    if (!c || c->ph != P_IN_GAME)
        return -1;
    if (from_slot < 0 || from_slot >= container_slots(from_container))
        return -1;
    if (to_slot < 0 || to_slot >= container_slots(to_container))
        return -1;

    mmo_pokemon_move mv;
    mv.from_container = (u8)from_container;
    mv.from_slot = (s16)from_slot;
    mv.to_container = (u8)to_container;
    mv.to_slot = (s16)to_slot;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    int rc = mmo_game_write_pokemon_move(&body, &mv, 1);
    if (rc == 0)
        rc = body.err
                 ? (fail(c, "storage: could not frame PokemonMovePacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_POKEMON_MOVE, body.data,
                                    body.len,
                                    "storage: could not send PokemonMovePacket");
    mmo_wbuf_free(&body);
    return rc;
}

platrevamp_battle_state platrevamp_client_battle_state(const platrevamp_client *c)
{
    return c ? c->battle : PLATREVAMP_BATTLE_NONE;
}

const platrevamp_battle_field *platrevamp_client_battle_field(const platrevamp_client *c)
{
    return c ? &c->field : NULL;
}

const platrevamp_battle_anims *platrevamp_client_battle_anims(const platrevamp_client *c)
{
    return c ? &c->anims : NULL;
}

int platrevamp_client_battle_select(platrevamp_client *c, const mmo_battle_select *sel)
{
    if (!c || !sel || c->ph != P_IN_GAME || c->battle != PLATREVAMP_BATTLE_ACTIVE)
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    if (mmo_game_write_battle_select(&body, sel) != 0) {
        mmo_wbuf_free(&body);
        return -1;
    }
    int rc = body.err
                 ? (fail(c, "battle: could not frame BattleActionSelectPacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_BATTLE_ACTION_SELECT, body.data,
                                    body.len,
                                    "battle: could not send BattleActionSelectPacket");
    mmo_wbuf_free(&body);
    return rc;
}

int platrevamp_client_battle_run(platrevamp_client *c)
{
    mmo_battle_select sel;

    memset(&sel, 0, sizeof sel);
    sel.action = MMO_BATTLE_ACTION_RUN;
    return platrevamp_client_battle_select(c, &sel);
}

const platrevamp_event *platrevamp_client_move_learn_pending(const platrevamp_client *c)
{
    if (!c || !c->have_move_learn)
        return NULL;
    return &c->move_learn;
}

int platrevamp_client_reply_move_learn(platrevamp_client *c, int slot)
{
    if (!c || c->ph != P_IN_GAME || !c->have_move_learn)
        return -1;
    if (slot != PLATREVAMP_MOVE_LEARN_NO_SLOT &&
        (slot < 0 || slot >= PLATREVAMP_MOVE_SLOTS))
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    int rc = mmo_game_write_move_learn_reply(&body, c->move_learn.move_learn.monster_id,
                                             slot, c->move_learn.move_learn.move_id);
    if (rc == 0)
        rc = body.err
                 ? (fail(c, "move learn: could not frame MoveLearnReplyPacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_MOVE_LEARN_REPLY, body.data,
                                    body.len,
                                    "move learn: could not send MoveLearnReplyPacket");
    mmo_wbuf_free(&body);
    /* The offer is spent either way: a refused send has torn the session down,
     * and a sent one is the server's to answer. */
    if (rc == 0)
        c->have_move_learn = 0;
    return rc;
}

const platrevamp_event *platrevamp_client_evolution_pending(const platrevamp_client *c)
{
    if (!c || !c->have_evolution)
        return NULL;
    return &c->evolution;
}

int platrevamp_client_reply_evolution(platrevamp_client *c, int accept)
{
    if (!c || c->ph != P_IN_GAME || !c->have_evolution)
        return -1;
    /* Whether the player may stop it is the server's call, carried on the prompt.
     * The game client hides its own cancel button on a prompt without it, so a
     * decline is one this side would never compose. */
    if (!accept && !c->evolution.evolution.cancelable)
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    int rc = mmo_game_write_evolution_reply(&body,
                                            c->evolution.evolution.monster_id,
                                            accept);
    if (rc == 0)
        rc = body.err
                 ? (fail(c, "evolution: could not frame "
                            "EvolutionPromptResponsePacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_EVOLUTION_REPLY, body.data,
                                    body.len,
                                    "evolution: could not send "
                                    "EvolutionPromptResponsePacket");
    mmo_wbuf_free(&body);
    if (rc == 0)
        c->have_evolution = 0;
    return rc;
}

const platrevamp_incubators *platrevamp_client_incubators(const platrevamp_client *c)
{
    return c ? &c->incubators : NULL;
}

const platrevamp_breeding_forecast *
platrevamp_client_breeding_forecast(const platrevamp_client *c)
{
    return c ? &c->forecast : NULL;
}

int platrevamp_client_breeding_preview(platrevamp_client *c, s64 own_id,
                                    s64 partner_id, int gender)
{
    if (!c || c->ph != P_IN_GAME)
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    int rc = mmo_game_write_breeding_assign(&body, own_id, partner_id, gender);
    if (rc == 0)
        rc = body.err
                 ? (fail(c, "breeding: could not frame AssignBreedingSlotPacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_BREEDING_ASSIGN, body.data,
                                    body.len,
                                    "breeding: could not send AssignBreedingSlotPacket");
    mmo_wbuf_free(&body);
    return rc;
}

int platrevamp_client_breeding_submit(platrevamp_client *c, int session, s64 own_id,
                                   s64 partner_id, int gender, int item_key)
{
    if (!c || c->ph != P_IN_GAME)
        return -1;

    s64 parents[MMO_BREED_PARENTS];
    parents[0] = own_id;
    parents[1] = partner_id;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    int rc = mmo_game_write_breeding_submit(&body, session, parents, gender,
                                            item_key);
    if (rc == 0)
        rc = body.err
                 ? (fail(c, "breeding: could not frame SubmitBreedingPartyPacket"), -1)
                 : send_game_packet(c, MMO_GAME_OP_BREEDING_SUBMIT, body.data,
                                    body.len,
                                    "breeding: could not send SubmitBreedingPartyPacket");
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

const platrevamp_party *platrevamp_client_party(const platrevamp_client *c)
{
    return c ? &c->party : NULL;
}

const platrevamp_storage *platrevamp_client_storage(const platrevamp_client *c)
{
    return c ? &c->storage : NULL;
}

const platrevamp_bag *platrevamp_client_bag(const platrevamp_client *c)
{
    return c ? &c->bag : NULL;
}

const platrevamp_shop *platrevamp_client_shop(const platrevamp_client *c)
{
    return c ? &c->shop : NULL;
}

int platrevamp_client_shop_buy(platrevamp_client *c, s16 item_id, s16 quantity)
{
    if (!c || c->ph != P_IN_GAME)
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_game_write_shop_buy(&body, item_id, quantity);
    int rc = body.err
                 ? (fail(c, "shop: could not frame buy"), -1)
                 : send_game_packet(c, MMO_GAME_OP_SHOP_BUY, body.data, body.len,
                                    "shop: could not send buy");
    mmo_wbuf_free(&body);
    return rc;
}

int platrevamp_client_shop_sell(platrevamp_client *c, s64 item_entity_id,
                             s16 quantity)
{
    if (!c || c->ph != P_IN_GAME)
        return -1;

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_game_write_shop_sell(&body, item_entity_id, quantity);
    int rc = body.err
                 ? (fail(c, "shop: could not frame sell"), -1)
                 : send_game_packet(c, MMO_GAME_OP_SHOP_SELL, body.data, body.len,
                                    "shop: could not send sell");
    mmo_wbuf_free(&body);
    return rc;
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

int platrevamp_client_live_entities(const platrevamp_client *c, platrevamp_event *out, int max_out)
{
    platrevamp_entity_event evs[PLATREVAMP_ENTITY_NETID_CEIL];
    int n, i;

    if (!c || !out || max_out <= 0)
        return 0;
    n = platrevamp_entity_snapshot(&c->ent, evs, PLATREVAMP_ENTITY_NETID_CEIL);
    if (n > max_out)
        n = max_out;
    for (i = 0; i < n; i++) {
        memset(&out[i], 0, sizeof out[i]);
        out[i].kind = PLATREVAMP_EV_ENTITY_SPAWN;
        out[i].entity.slot = evs[i].slot;
        out[i].entity.localid = evs[i].localid;
        out[i].entity.x = evs[i].x;
        out[i].entity.z = evs[i].z;
        out[i].entity.dir = evs[i].dir;
        out[i].entity.gender = evs[i].appearance.gender;
        out[i].entity.version = evs[i].appearance.version;
        out[i].entity.has_body = evs[i].appearance.has_body;
        out[i].entity.gfx = evs[i].appearance.gfx;
        memcpy(out[i].entity.name, evs[i].appearance.name,
               sizeof out[i].entity.name);
    }
    return n;
}

const mmo_character_list *platrevamp_client_characters(const platrevamp_client *c)
{
    static const mmo_character_list empty;
    return c ? &c->chars : &empty;
}

int platrevamp_client_picking(const platrevamp_client *c)
{
    return c && c->ph == P_GAME_PICK;
}

int platrevamp_client_pick_character(platrevamp_client *c, int index)
{
    if (!c || c->ph != P_GAME_PICK)
        return -1;
    return send_select_character(c, index);
}

int platrevamp_client_create_character(platrevamp_client *c,
                                    const mmo_create_character *in)
{
    int i;

    if (!c || c->ph != P_GAME_PICK || !in || !in->name)
        return -1;
    if (in->name[0] == '\0' || strlen(in->name) > MMO_CHAR_NAME_MAX)
        return -1;
    snprintf(c->create_name, sizeof c->create_name, "%s", in->name);
    c->create_name_overflow = 0;
    c->create_gender = in->gender;
    c->create_region = in->starting_region;
    c->create_skin_region = in->appearance.region_selection_index;
    c->create_skin_mask = 0;
    memset(c->create_skin_word, 0, sizeof c->create_skin_word);
    for (i = 0; i < MMO_SKIN_SLOTS; i++) {
        if (!in->appearance.slot[i].present)
            continue;
        c->create_skin_mask |= (u16)(1u << i);
        c->create_skin_word[i] = (u16)((in->appearance.slot[i].type
                                        & MMO_SKIN_TYPE_MASK)
                                       | ((in->appearance.slot[i].color
                                           & MMO_SKIN_COLOR_MASK)
                                          << MMO_SKIN_COLOR_SHIFT));
    }
    c->create_error[0] = '\0';
    send_create_character(c);
    return (c->ph == P_GAME_CREATE) ? 0 : -1;
}

const char *platrevamp_client_create_error(const platrevamp_client *c)
{
    if (!c || c->create_error[0] == '\0')
        return NULL;
    return c->create_error;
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
    case P_GAME_CHARLIST: case P_GAME_CREATE:
    case P_GAME_SELECT: case P_GAME_ENTER:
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
        if (c->ph == P_LOGIN_HELD || c->ph == P_CREATED || c->ph == P_GAME_PICK
            || c->ph == P_IN_GAME)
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

int platrevamp_client_chat(const platrevamp_client *c, platrevamp_event *out, int max_out)
{
    int n, i;

    if (!c || !out || max_out <= 0)
        return 0;
    n = c->chat_count;
    if (n > max_out)
        n = max_out;
    for (i = 0; i < n; i++)
        out[i] = c->chat_log[(c->chat_head + i) % PLATREVAMP_CHAT_LOG];
    return n;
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
