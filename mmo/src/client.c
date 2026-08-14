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
    P_IN_GAME,          /* JoinResponse accepted */
    P_FAILED,           /* terminal failure */
    P_DEAD              /* terminal, torn down */
} phase;

#define EVQ_CAP 32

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

static void handle_join_response(platrevamp_client *c, const u8 *body, size_t blen)
{
    u8 opcode, gbody[2048];
    size_t n = mmo_game_recv(&c->sess.crypto, &c->gstream, body, blen,
                             &opcode, gbody, sizeof gbody);
    if (n == (size_t)-1) { fail(c, "join: JoinResponse failed checksum/decrypt"); return; }
    if (opcode != MMO_GAME_OP_JOIN_RSP) { fail(c, "join: unexpected game opcode"); return; }
    mmo_join_response jr;
    if (mmo_game_read_join_response(gbody, n, &jr) != 0) {
        fail(c, "join: malformed JoinResponse"); return;
    }
    if (!jr.can_join) { fail(c, "join: server rejected the join"); return; }

    c->ph = P_IN_GAME;
    set_status(c, PLATREVAMP_IN_GAME);
    platrevamp_event *e = evq_push(c, PLATREVAMP_EV_JOINED);
    if (e) {
        e->join.playtime = jr.playtime;
        e->join.reward_points = jr.reward_points;
        e->join.balance = jr.balance;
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
    default:
        /* A frame arriving while held/in-game with no consumer yet: ignore it
         * (Phase 3 adds the in-world consumer). */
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

/* Is the phase a bounded wait that a silent server should be able to time out? */
static int is_wait_phase(phase p)
{
    switch (p) {
    case P_LOGIN_CONNECT: case P_LOGIN_HELLO: case P_LOGIN_AUTH:
    case P_HANDOFF_LIST:  case P_HANDOFF_NODES:
    case P_GAME_CONNECT:  case P_GAME_HELLO:  case P_GAME_JOIN:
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
