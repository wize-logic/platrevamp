/* client.h — the netcode's public C API, for a host that already owns main().
 *
 * Everything under mmo/src except main.c compiles into libplatrevamp.a; this header
 * is its whole surface. The engine (which owns its own boot and frame loop) links
 * the archive and drives a session through four calls — start, pump, poll_event,
 * disconnect — none of which ever block or sleep. `pump` does exactly one
 * non-blocking socket poll and a bounded amount of frame decoding, so it fits
 * inside an engine frame: a dead or silent server costs a dropped frame, never a
 * freeze. State the caller wants to show or react to arrives as an event queue it
 * drains each frame; the coarse status is there for a connection indicator.
 *
 * The FSM this drives is the whole Phase-2 sequence — TCP connect, the P-256
 * session handshake, authenticated login, the game-server handoff, and the game
 * transport's JoinPacket — reusing the codecs in net/session/login/handoff/game.
 * It is the single source of truth for that flow; the CLI (main.c) is a thin
 * front end over it, and so is the test double. */
#ifndef MMO_CLIENT_H
#define MMO_CLIENT_H

#include <stddef.h>

#include "mmo.h"

/* Coarse session status, ordered by progress and suitable to show on screen. */
typedef enum {
    PLATREVAMP_DISCONNECTED = 0, /* no live session (start not called, or torn down) */
    PLATREVAMP_CONNECTING,       /* TCP connect to the login server in flight */
    PLATREVAMP_HANDSHAKING,      /* the P-256 session handshake is running */
    PLATREVAMP_AUTHENTICATING,   /* LoginRequest sent, awaiting LoginResponse */
    PLATREVAMP_AUTHED,           /* logged in; the login session is held idle */
    PLATREVAMP_REQUESTING_GAME,  /* asking the login server for a game-server ticket */
    PLATREVAMP_JOINING_GAME,     /* connecting/handshaking/joining the game server */
    PLATREVAMP_IN_GAME,          /* JoinResponse accepted; standing in the game */
    PLATREVAMP_FAILED            /* terminal failure; see the PLATREVAMP_EV_FAILED event */
} platrevamp_status;

/* How far a session should drive. */
typedef enum {
    PLATREVAMP_MODE_LOGIN_HOLD = 0, /* reach AUTHED and hold the idle login session */
    PLATREVAMP_MODE_GAME_JOIN       /* go all the way to IN_GAME */
} platrevamp_mode;

/* A session target. Strings are copied on start(); the caller need not keep them. */
typedef struct {
    const char  *host;            /* login-server host (also the game host) */
    u16          login_port;      /* login TCP port; 0 -> 2106 */
    u16          game_port;       /* game TCP port; 0 -> whatever the login server advertises */
    const char  *user;            /* account name (ASCII) */
    const char  *pass;            /* account password (ASCII, hashed before send) */
    platrevamp_mode mode;
    int          phase_timeout_s; /* per-step wall-clock budget; 0 -> 10s */
} platrevamp_config;

typedef enum {
    PLATREVAMP_EV_STATUS = 0,     /* the coarse status changed; .status is the new value */
    PLATREVAMP_EV_JOINED,         /* reached IN_GAME; .join carries the JoinResponse */
    PLATREVAMP_EV_FAILED,         /* terminal failure; .message says why */
    PLATREVAMP_EV_DISCONNECTED    /* a live (authed/in-game) session was closed by the peer */
} platrevamp_event_kind;

typedef struct {
    platrevamp_event_kind kind;
    platrevamp_status     status;        /* valid for PLATREVAMP_EV_STATUS */
    char               message[128];  /* valid for PLATREVAMP_EV_FAILED / _DISCONNECTED */
    struct {
        s32 playtime;
        s32 reward_points;
        s32 balance;
    } join;                           /* valid for PLATREVAMP_EV_JOINED */
} platrevamp_event;

typedef struct platrevamp_client platrevamp_client;

/* Allocate an idle client, or NULL on out-of-memory. */
platrevamp_client *platrevamp_client_new(void);

/* Tear down any live session and free the client. */
void platrevamp_client_free(platrevamp_client *c);

/* Begin the session described by cfg (copied). Non-blocking: it kicks off the
 * connect and returns 0. Returns -1 only if the connect could not even be
 * started, in which case the status is already FAILED and an PLATREVAMP_EV_FAILED
 * event is queued. */
int platrevamp_client_start(platrevamp_client *c, const platrevamp_config *cfg);

/* Advance the session by one frame's worth of I/O. Never blocks, never sleeps.
 * Call once per frame; it is a no-op on a terminal (DISCONNECTED/FAILED) client. */
void platrevamp_client_pump(platrevamp_client *c);

/* Dequeue one pending event into *ev. Returns 1 if one was written, 0 if the
 * queue is empty. Drain it in a loop each frame after pumping. */
int platrevamp_client_poll_event(platrevamp_client *c, platrevamp_event *ev);

/* The current coarse status, for a connection indicator. */
platrevamp_status platrevamp_client_status(const platrevamp_client *c);

/* Close the session (TCP FIN) and return the client to DISCONNECTED. Safe to
 * call at any time; a fresh start() reuses the same handle. */
void platrevamp_client_disconnect(platrevamp_client *c);

/* A human-readable name for a status, for logs and the on-screen indicator. */
const char *platrevamp_status_name(platrevamp_status s);

/* Adopt an already-connected socket as the login stream and begin the handshake,
 * skipping the TCP connect. For tests that drive the FSM over a socketpair, and
 * for a host that opens its own socket. cfg is copied as in start(); its host and
 * ports are unused. Returns 0, or -1 if the client is not idle. */
int platrevamp_client_attach_fd(platrevamp_client *c, int fd, const platrevamp_config *cfg);

#endif /* MMO_CLIENT_H */
