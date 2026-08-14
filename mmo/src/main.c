/* main.c — command-line entry for the native client.
 *
 * The transport, codec and session layers live in the sibling modules; this
 * file wires up a small command line so a session can be driven from a script. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "mmo.h"
#include "net.h"
#include "codec.h"
#include "crypto.h"
#include "session.h"
#include "login.h"
#include "handoff.h"
#include "game.h"

static int usage(const char *argv0)
{
    fprintf(stderr,
        "%s %s\n"
        "usage: %s <command> [options]\n"
        "  version           print version and exit\n"
        "  selftest          run the built-in self-checks\n"
        "  login --host H --port P --user U --pass W\n"
        "                    open an authenticated session and hold it\n"
        "  join  --host H --port P --user U --pass W --gameport G\n"
        "                    authenticate, take a game-server ticket, and join it\n",
        MMO_CLIENT_NAME, MMO_CLIENT_VERSION, argv0);
    return 2;
}

/* Pump a connection at a fixed frame cadence until it settles (connected or
 * dead) or the budget runs out. The socket never blocks; the pacing here stands
 * in for the engine's frame boundary. Returns the terminal state. */
static mmo_net_state drive_until_settled(mmo_net *n, int max_frames, int frame_us)
{
    for (int f = 0; f < max_frames; f++) {
        mmo_net_pump(n);
        if (n->state != MMO_NET_CONNECTING)
            break;
        usleep(frame_us);
    }
    return n->state;
}

/* Establish a connection, retrying a bounded number of times so a refused or
 * dropped connect — a server briefly down or restarting — is survived rather
 * than fatal on the first miss. Returns 0 with `net` CONNECTED, or -1 with the
 * cause of the last attempt printed. */
static int connect_settled(mmo_net *net, const char *host, u16 port,
                           const char *ctx, int attempts)
{
    for (int a = 1; a <= attempts; a++) {
        int last = (a == attempts);
        if (mmo_net_connect(net, host, port) == 0) {
            if (drive_until_settled(net, 300, 16000) == MMO_NET_CONNECTED)
                return 0;
            fprintf(stderr, "%s: connect to %s:%u %s (%s%s%s)\n", ctx, host,
                    (unsigned)port, last ? "failed" : "failed, retrying",
                    mmo_net_state_name(net->state),
                    net->errmsg[0] ? ": " : "", net->errmsg);
        } else {
            fprintf(stderr, "%s: %s%s\n", ctx, net->errmsg,
                    last ? "" : " (retrying)");
        }
        mmo_net_close(net);
        if (!last)
            usleep(500000); /* 0.5s backoff between attempts */
    }
    return -1;
}

/* Surface a failed one-frame read as its true cause — a dropped link, a silent
 * timeout, or a malformed frame — never conflating a teardown with a timeout. */
static void report_read_failure(const char *ctx, mmo_read_result rr,
                                const mmo_net *n)
{
    switch (rr) {
    case MMO_READ_TIMEOUT:
        fprintf(stderr, "%s: timed out waiting for a reply\n", ctx);
        break;
    case MMO_READ_DROPPED:
        if (n->state == MMO_NET_CLOSED)
            fprintf(stderr, "%s: server closed the connection\n", ctx);
        else
            fprintf(stderr, "%s: connection lost (%s)\n", ctx,
                    n->errmsg[0] ? n->errmsg : "reset by peer");
        break;
    case MMO_READ_BAD:
        fprintf(stderr, "%s: malformed frame from server\n", ctx);
        break;
    case MMO_READ_OK:
        break;
    }
}

/* Flush a queued send buffer out onto the socket over one or more pumps. */
static int flush(mmo_net *n, mmo_wbuf *w)
{
    if (w->err || mmo_net_send(n, w->data, w->len) != 0)
        return -1;
    for (int f = 0; f < 60 && mmo_net_available(n) == 0; f++) {
        mmo_net_pump(n);
        usleep(2000);
    }
    return 0;
}

/* Run the plaintext session handshake to ESTABLISHED against the connected
 * server: send ClientHello, await ServerHello, verify it and send ClientReady.
 * Returns 0 on success. */
static int run_handshake(mmo_net *n, mmo_session *sess)
{
    mmo_wbuf out;
    mmo_wbuf_init(&out);
    if (mmo_session_start(sess, &out) != 0) {
        fprintf(stderr, "handshake: %s\n", sess->errmsg);
        mmo_wbuf_free(&out);
        return -1;
    }
    if (flush(n, &out) != 0) {
        fprintf(stderr, "handshake: could not send ClientHello\n");
        mmo_wbuf_free(&out);
        return -1;
    }
    mmo_wbuf_free(&out);

    /* Read one whole ServerHello frame, surfacing a drop or timeout distinctly. */
    mmo_buf acc;
    memset(&acc, 0, sizeof acc);
    const u8 *body;
    size_t blen;
    mmo_read_result rr = mmo_net_read_frame(n, &acc, &body, &blen, 300, 8000);
    if (rr != MMO_READ_OK) {
        report_read_failure("handshake", rr, n);
        mmo_net_read_reset(&acc);
        return -1;
    }

    mmo_wbuf ready;
    mmo_wbuf_init(&ready);
    int rc = mmo_session_on_server_hello(sess, body, blen, &ready);
    mmo_net_read_reset(&acc);
    if (rc != 0) {
        fprintf(stderr, "handshake: %s\n", sess->errmsg);
        mmo_wbuf_free(&ready);
        return -1;
    }
    rc = flush(n, &ready);
    mmo_wbuf_free(&ready);
    if (rc != 0) {
        fprintf(stderr, "handshake: could not send ClientReady\n");
        return -1;
    }
    return 0;
}

/* Authenticate over the now-encrypted session: send a LoginRequest carrying the
 * unsalted SHA-1-hex password and wait for the LoginResponse. Returns 0 on
 * AUTHED, -1 otherwise. */
static int do_login(mmo_net *n, mmo_session *sess,
                    const char *user, const char *pass)
{
    char pwhex[41];
    mmo_sha1_hex(pass, strlen(pass), pwhex);

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_login_write_request(&body, user, pwhex);

    mmo_wbuf frame;
    mmo_wbuf_init(&frame);
    mmo_session_send_app(&sess->crypto, MMO_LOGIN_OP_REQUEST,
                         body.data, body.len, &frame);
    mmo_wbuf_free(&body);
    if (frame.err) {
        fprintf(stderr, "login: could not build LoginRequest\n");
        mmo_wbuf_free(&frame);
        return -1;
    }
    int rc = flush(n, &frame);
    mmo_wbuf_free(&frame);
    if (rc != 0) {
        fprintf(stderr, "login: could not send LoginRequest\n");
        return -1;
    }

    /* Read one whole LoginResponse frame, surfacing a drop or timeout distinctly. */
    mmo_buf acc;
    memset(&acc, 0, sizeof acc);
    const u8 *payload;
    size_t plen;
    mmo_read_result rr = mmo_net_read_frame(n, &acc, &payload, &plen, 300, 8000);
    if (rr != MMO_READ_OK) {
        report_read_failure("login", rr, n);
        mmo_net_read_reset(&acc);
        return -1;
    }

    u8 plain[512];
    size_t n2 = mmo_session_recv_app(&sess->crypto, payload, plen,
                                     plain, sizeof plain);
    mmo_net_read_reset(&acc);
    if (n2 == (size_t)-1) {
        fprintf(stderr, "login: LoginResponse failed checksum/decrypt\n");
        return -1;
    }
    if (n2 < 1 || plain[0] != MMO_LOGIN_OP_RESPONSE) {
        fprintf(stderr, "login: unexpected reply opcode 0x%02x\n",
                n2 ? plain[0] : 0);
        return -1;
    }
    int state = mmo_login_read_response_state(plain + 1, n2 - 1);
    if (state == MMO_LOGIN_AUTHED) {
        printf("authenticated as %s (AUTHED)\n", user);
        return 0;
    }
    fprintf(stderr, "login: rejected, LoginState 0x%02x\n", state);
    return -1;
}

static int cmd_login(int argc, char **argv)
{
    const char *host = "127.0.0.1";
    const char *user = "test", *pass = "test";
    u16 port = 2106;

    for (int i = 0; i < argc; i++) {
        int has_next = (i + 1 < argc);
        if (strcmp(argv[i], "--host") == 0 && has_next)
            host = argv[++i];
        else if (strcmp(argv[i], "--port") == 0 && has_next)
            port = (u16)atoi(argv[++i]);
        else if (strcmp(argv[i], "--user") == 0 && has_next)
            user = argv[++i];
        else if (strcmp(argv[i], "--pass") == 0 && has_next)
            pass = argv[++i];
    }

    mmo_net net;
    if (connect_settled(&net, host, port, "login", 3) != 0)
        return 1;
    printf("connected to %s:%u\n", host, (unsigned)port);

    int rc = 1;
    mmo_session sess;
    if (run_handshake(&net, &sess) == 0) {
        printf("session established (server signature verified, "
               "checksum size %u)\n", (unsigned)sess.crypto.checksum_size);
        if (do_login(&net, &sess, user, pass) == 0) {
            /* Hold the session: the login stream has no keepalive of its own, so
             * a held session is simply the connection staying up while idle. Pump
             * for ~2s and surface whichever way it ends — held, closed by the
             * server's idle timeout, or lost to an error — as itself. */
            for (int f = 0; f < 200 && net.state == MMO_NET_CONNECTED; f++) {
                mmo_net_pump(&net);
                usleep(10000);
            }
            if (net.state == MMO_NET_CONNECTED) {
                printf("session held (idle, still connected)\n");
                rc = 0;
            } else if (net.state == MMO_NET_CLOSED) {
                fprintf(stderr, "login: server closed the idle session\n");
            } else {
                fprintf(stderr, "login: idle session lost (%s)\n",
                        net.errmsg[0] ? net.errmsg : mmo_net_state_name(net.state));
            }
        }
    }

    mmo_net_close(&net);
    return rc;
}

/* Send one application packet on an established stream and read exactly one
 * reply frame back, deciphering it into `plain` (opcode || body). Returns the
 * plaintext length, or (size_t)-1 having already surfaced the cause under `ctx`
 * — a send failure, a dropped link, a timeout, or a checksum failure. Used for
 * the login stream's request/reply handoff steps. */
static size_t app_rpc(mmo_net *n, mmo_session *sess, u8 opcode,
                      const u8 *body, size_t bodylen, u8 *plain, size_t cap,
                      const char *ctx)
{
    mmo_wbuf frame;
    mmo_wbuf_init(&frame);
    mmo_session_send_app(&sess->crypto, opcode, body, bodylen, &frame);
    if (frame.err) {
        mmo_wbuf_free(&frame);
        fprintf(stderr, "%s: could not build request\n", ctx);
        return (size_t)-1;
    }
    int rc = flush(n, &frame);
    mmo_wbuf_free(&frame);
    if (rc != 0) {
        fprintf(stderr, "%s: could not send request\n", ctx);
        return (size_t)-1;
    }

    mmo_buf acc;
    memset(&acc, 0, sizeof acc);
    const u8 *payload;
    size_t plen;
    mmo_read_result rr = mmo_net_read_frame(n, &acc, &payload, &plen, 300, 8000);
    if (rr != MMO_READ_OK) {
        report_read_failure(ctx, rr, n);
        mmo_net_read_reset(&acc);
        return (size_t)-1;
    }
    size_t pn = mmo_session_recv_app(&sess->crypto, payload, plen, plain, cap);
    mmo_net_read_reset(&acc);
    if (pn == (size_t)-1)
        fprintf(stderr, "%s: reply failed checksum/decrypt\n", ctx);
    return pn;
}

/* The login-stream handoff: ask for the server list, pick the first joinable
 * one, and request a ticket onto it. Fills `nodes` (userId, token, port) on
 * success. Returns 0, or -1 with a message printed. */
static int do_handoff(mmo_net *n, mmo_session *sess, mmo_gs_nodes *nodes)
{
    u8 plain[2048];

    /* RequestGameServerList (0x02) -> GameServerList (0x22). */
    mmo_wbuf req;
    mmo_wbuf_init(&req);
    mmo_handoff_write_reqlist(&req);
    size_t pn = app_rpc(n, sess, MMO_LOGIN_OP_REQ_GS_LIST, req.data, req.len,
                        plain, sizeof plain, "join");
    mmo_wbuf_free(&req);
    if (pn == (size_t)-1)
        return -1; /* app_rpc already surfaced the transport cause */
    if (pn < 1 || plain[0] != MMO_LOGIN_OP_GS_LIST) {
        fprintf(stderr, "join: expected GameServerList, got opcode 0x%02x\n",
                pn ? plain[0] : 0);
        return -1;
    }
    mmo_gameserver server;
    if (mmo_handoff_read_serverlist(plain + 1, pn - 1, &server) != 0 || !server.found) {
        fprintf(stderr, "join: no joinable game server advertised\n");
        return -1;
    }
    printf("game server list: joining '%s' (id %u)\n", server.name,
           (unsigned)server.id);

    /* JoinGameServer(id) (0x03) -> GameServerNodes (0x03). */
    mmo_wbuf join;
    mmo_wbuf_init(&join);
    mmo_handoff_write_join(&join, server.id);
    pn = app_rpc(n, sess, MMO_LOGIN_OP_JOIN_GS, join.data, join.len,
                 plain, sizeof plain, "join");
    mmo_wbuf_free(&join);
    if (pn == (size_t)-1)
        return -1; /* app_rpc already surfaced the transport cause */
    if (pn < 1 || plain[0] != MMO_LOGIN_OP_GS_NODES) {
        fprintf(stderr, "join: expected GameServerNodes, got opcode 0x%02x\n",
                pn ? plain[0] : 0);
        return -1;
    }
    if (mmo_handoff_read_nodes(plain + 1, pn - 1, nodes) != 0) {
        fprintf(stderr, "join: malformed GameServerNodes\n");
        return -1;
    }
    if (nodes->login_state != MMO_LOGIN_AUTHED) {
        fprintf(stderr, "join: ticket refused, LoginState 0x%02x\n",
                nodes->login_state);
        return -1;
    }
    printf("game ticket: userId %d, %zu-byte token, port %u\n",
           nodes->user_id, nodes->token_len, (unsigned)nodes->port);
    return 0;
}

/* Connect the game server, run the transport handshake, and send a JoinPacket
 * carrying the login-issued ticket; a canJoin JoinResponse is the oracle that
 * the whole game envelope (CRC-16 + compression) round-trips. Returns 0. */
static int do_game_join(const char *host, u16 port, const mmo_gs_nodes *nodes)
{
    mmo_net net;
    if (connect_settled(&net, host, port, "join", 3) != 0)
        return -1;
    printf("connected to game server %s:%u\n", host, (unsigned)port);

    mmo_session sess;
    if (run_handshake(&net, &sess) != 0) {
        mmo_net_close(&net);
        return -1;
    }
    printf("game session established (checksum size %u)\n",
           (unsigned)sess.crypto.checksum_size);

    mmo_game_stream gstream;
    mmo_game_stream_init(&gstream);

    mmo_wbuf body;
    mmo_wbuf_init(&body);
    mmo_game_write_join(&body, nodes->user_id, nodes->token, nodes->token_len);

    mmo_wbuf frame;
    mmo_wbuf_init(&frame);
    mmo_game_send(&sess.crypto, MMO_GAME_OP_JOIN, body.data, body.len, &frame);
    mmo_wbuf_free(&body);
    if (frame.err) {
        fprintf(stderr, "join: could not build JoinPacket\n");
        mmo_wbuf_free(&frame);
        mmo_net_close(&net);
        return -1;
    }
    int rc = flush(&net, &frame);
    mmo_wbuf_free(&frame);
    if (rc != 0) {
        fprintf(stderr, "join: could not send JoinPacket\n");
        mmo_net_close(&net);
        return -1;
    }

    /* Read one JoinResponse frame, surfacing a drop or timeout distinctly. */
    mmo_buf acc;
    memset(&acc, 0, sizeof acc);
    const u8 *payload;
    size_t plen;
    mmo_read_result rr = mmo_net_read_frame(&net, &acc, &payload, &plen, 400, 8000);
    if (rr != MMO_READ_OK) {
        report_read_failure("join", rr, &net);
        mmo_net_read_reset(&acc);
        mmo_net_close(&net);
        return -1;
    }

    u8 opcode, gbody[2048];
    size_t gn = mmo_game_recv(&sess.crypto, &gstream, payload, plen,
                              &opcode, gbody, sizeof gbody);
    mmo_net_read_reset(&acc);

    int result = -1;
    if (gn == (size_t)-1) {
        fprintf(stderr, "join: JoinResponse failed checksum/decrypt\n");
    } else if (opcode != MMO_GAME_OP_JOIN_RSP) {
        fprintf(stderr, "join: unexpected game opcode 0x%02x\n", opcode);
    } else {
        mmo_join_response jr;
        if (mmo_game_read_join_response(gbody, gn, &jr) != 0) {
            fprintf(stderr, "join: malformed JoinResponse\n");
        } else if (!jr.can_join) {
            fprintf(stderr, "join: server rejected the join\n");
        } else {
            printf("joined the game (playtime %d, reward points %d, balance %d)\n",
                   jr.playtime, jr.reward_points, jr.balance);
            result = 0;
        }
    }

    mmo_net_close(&net); /* clean TCP teardown either way */
    return result;
}

static int cmd_join(int argc, char **argv)
{
    const char *host = "127.0.0.1";
    const char *user = "test", *pass = "test";
    u16 port = 2106;
    u16 gameport = 0;   /* 0 = use the port the login server advertises */

    for (int i = 0; i < argc; i++) {
        int has_next = (i + 1 < argc);
        if (strcmp(argv[i], "--host") == 0 && has_next)
            host = argv[++i];
        else if (strcmp(argv[i], "--port") == 0 && has_next)
            port = (u16)atoi(argv[++i]);
        else if (strcmp(argv[i], "--user") == 0 && has_next)
            user = argv[++i];
        else if (strcmp(argv[i], "--pass") == 0 && has_next)
            pass = argv[++i];
        else if (strcmp(argv[i], "--gameport") == 0 && has_next)
            gameport = (u16)atoi(argv[++i]);
    }

    mmo_net net;
    if (connect_settled(&net, host, port, "join", 3) != 0)
        return 1;
    printf("connected to %s:%u\n", host, (unsigned)port);

    mmo_session sess;
    mmo_gs_nodes nodes;
    int ok = 0;
    if (run_handshake(&net, &sess) == 0 &&
        do_login(&net, &sess, user, pass) == 0 &&
        do_handoff(&net, &sess, &nodes) == 0)
        ok = 1;
    mmo_net_close(&net);   /* the login stream's job is done */
    if (!ok)
        return 1;

    /* The advertised loopback port is what a dev client dials; --gameport
     * overrides it (e.g. a forwarded port). */
    u16 dial = gameport ? gameport : nodes.port;
    return do_game_join(host, dial, &nodes) == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return usage(argv[0]);

    if (strcmp(argv[1], "version") == 0) {
        printf("%s %s\n", MMO_CLIENT_NAME, MMO_CLIENT_VERSION);
        return 0;
    }

    if (strcmp(argv[1], "login") == 0)
        return cmd_login(argc - 2, argv + 2);

    if (strcmp(argv[1], "join") == 0)
        return cmd_join(argc - 2, argv + 2);

    fprintf(stderr, "%s: command '%s' is not implemented yet\n", argv[0], argv[1]);
    return usage(argv[0]);
}
