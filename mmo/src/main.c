/* main.c — command-line front end for the native client.
 *
 * The whole session — connect, handshake, login, the game-server handoff and
 * join — lives in the linkable netcode library (client.h) as a non-blocking FSM.
 * This file is one of its two front ends (the self-test binary is the other): it
 * parses a command line, drives the client with a pump/poll loop whose only job
 * is pacing, and prints what the event stream reports. The pacing sleep here
 * stands in for the engine's frame boundary; the library itself never sleeps. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "mmo.h"
#include "client.h"

/* Hold this many idle frames after AUTHED before declaring the login session
 * held — the login stream has no keepalive, so a held session is just the idle
 * connection staying up (~2s at the 2ms pacing below). */
#define LOGIN_HOLD_FRAMES 1000

/* A hard backstop so a wedged loop cannot spin forever; the library's own
 * per-step deadlines fail a stuck session long before this. */
#define MAX_FRAMES 120000

static int usage(const char *argv0)
{
    fprintf(stderr,
        "%s %s\n"
        "usage: %s <command> [options]\n"
        "  version           print version and exit\n"
        "  login --host H --port P --user U --pass W\n"
        "                    open an authenticated session and hold it\n"
        "  join  --host H --port P --user U --pass W --gameport G\n"
        "                    authenticate, take a game-server ticket, and join it\n",
        MMO_CLIENT_NAME, MMO_CLIENT_VERSION, argv0);
    return 2;
}

/* Drive a client to a terminal outcome, narrating the event stream. Returns 0 on
 * success (session held for login, IN_GAME for join), 1 on any failure. */
static int drive(const platrevamp_config *cfg)
{
    platrevamp_client *c = platrevamp_client_new();
    if (!c) {
        fprintf(stderr, "error: out of memory\n");
        return 1;
    }

    int rc = 1;
    int held = 0;
    platrevamp_client_start(c, cfg);

    for (int f = 0; f < MAX_FRAMES; f++) {
        platrevamp_client_pump(c);

        platrevamp_event ev;
        while (platrevamp_client_poll_event(c, &ev)) {
            switch (ev.kind) {
            case PLATREVAMP_EV_STATUS:
                printf("-> %s\n", platrevamp_status_name(ev.status));
                break;
            case PLATREVAMP_EV_JOINED:
                printf("joined the game (playtime %d, reward points %d, "
                       "balance %d)\n", ev.join.playtime, ev.join.reward_points,
                       ev.join.balance);
                rc = 0;
                goto done;
            case PLATREVAMP_EV_FAILED:
                fprintf(stderr, "error: %s\n", ev.message);
                goto done;
            case PLATREVAMP_EV_DISCONNECTED:
                fprintf(stderr, "session ended: %s\n", ev.message);
                goto done;
            }
        }

        /* Login-hold success: once authed, hold the idle session a while and
         * report it held if it stays up. */
        if (cfg->mode == PLATREVAMP_MODE_LOGIN_HOLD &&
            platrevamp_client_status(c) == PLATREVAMP_AUTHED && ++held >= LOGIN_HOLD_FRAMES) {
            printf("session held (idle, still connected)\n");
            rc = 0;
            goto done;
        }

        usleep(2000);
    }
    fprintf(stderr, "error: gave up waiting for the session to settle\n");

done:
    platrevamp_client_disconnect(c);
    platrevamp_client_free(c);
    return rc;
}

/* Shared option parsing for the login/join commands. */
static void parse_opts(int argc, char **argv, platrevamp_config *cfg)
{
    for (int i = 0; i < argc; i++) {
        int has_next = (i + 1 < argc);
        if (strcmp(argv[i], "--host") == 0 && has_next)
            cfg->host = argv[++i];
        else if (strcmp(argv[i], "--port") == 0 && has_next)
            cfg->login_port = (u16)atoi(argv[++i]);
        else if (strcmp(argv[i], "--user") == 0 && has_next)
            cfg->user = argv[++i];
        else if (strcmp(argv[i], "--pass") == 0 && has_next)
            cfg->pass = argv[++i];
        else if (strcmp(argv[i], "--gameport") == 0 && has_next)
            cfg->game_port = (u16)atoi(argv[++i]);
    }
}

static int cmd_login(int argc, char **argv)
{
    platrevamp_config cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.host = "127.0.0.1";
    cfg.user = "test";
    cfg.pass = "test";
    cfg.login_port = 2106;
    cfg.mode = PLATREVAMP_MODE_LOGIN_HOLD;
    parse_opts(argc, argv, &cfg);
    return drive(&cfg);
}

static int cmd_join(int argc, char **argv)
{
    platrevamp_config cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.host = "127.0.0.1";
    cfg.user = "test";
    cfg.pass = "test";
    cfg.login_port = 2106;
    cfg.mode = PLATREVAMP_MODE_GAME_JOIN;
    parse_opts(argc, argv, &cfg);
    return drive(&cfg);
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
