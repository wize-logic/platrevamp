/* script.c — parse a client-action script into a typed action list.
 *
 * Grammar, one directive per line (see script.h for the model):
 *
 *   # a comment; blank lines ignored
 *   connect                 # start the session FSM toward the CLI's target
 *   await in_game           # pump until a coarse status is reached
 *   await-event warp        # pump until an event of that kind is polled
 *   frames 120              # pump N frames, to let a burst settle
 *   move north              # send one server-validated step (north/south/west/east)
 *   run east                # the same step, sent as a run
 *   sleep 250               # pump for that many milliseconds of wall clock
 *   mark                    # where the next repeat jumps back to
 *   repeat 3                # run mark..repeat 3 more times (0 = until the session ends)
 *   chat /testbattle        # send a chat line (the rest of the line, verbatim)
 *   disconnect              # tear the session down
 *
 * Status and event names are the client.h enums lowercased with the PLATREVAMP_
 * and EV_ prefixes dropped, so the vocabulary has one source of truth. Only the
 * parse lives here; a live client never enters this file. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "script.h"

typedef struct { const char *name; int val; } name_val;

/* status name -> platrevamp_status */
static const name_val kStatus[] = {
    { "disconnected",    PLATREVAMP_DISCONNECTED },
    { "connecting",      PLATREVAMP_CONNECTING },
    { "handshaking",     PLATREVAMP_HANDSHAKING },
    { "authenticating",  PLATREVAMP_AUTHENTICATING },
    { "authed",          PLATREVAMP_AUTHED },
    { "requesting_game", PLATREVAMP_REQUESTING_GAME },
    { "joining_game",    PLATREVAMP_JOINING_GAME },
    { "in_game",         PLATREVAMP_IN_GAME },
    { "failed",          PLATREVAMP_FAILED },
};

/* event name -> platrevamp_event_kind */
static const name_val kEvent[] = {
    { "status",         PLATREVAMP_EV_STATUS },
    { "joined",         PLATREVAMP_EV_JOINED },
    { "failed",         PLATREVAMP_EV_FAILED },
    { "disconnected",   PLATREVAMP_EV_DISCONNECTED },
    { "entity_spawn",   PLATREVAMP_EV_ENTITY_SPAWN },
    { "entity_step",    PLATREVAMP_EV_ENTITY_STEP },
    { "entity_turn",    PLATREVAMP_EV_ENTITY_TURN },
    { "entity_despawn", PLATREVAMP_EV_ENTITY_DESPAWN },
    { "self_correct",   PLATREVAMP_EV_SELF_CORRECT },
    { "warp",           PLATREVAMP_EV_WARP },
    { "map",            PLATREVAMP_EV_MAP },
    { "weather",        PLATREVAMP_EV_WEATHER },
    { "encounter",      PLATREVAMP_EV_ENCOUNTER },
    { "story_flag",     PLATREVAMP_EV_STORY_FLAG },
    { "party",          PLATREVAMP_EV_PARTY },
    { "bag",            PLATREVAMP_EV_BAG },
    { "money",          PLATREVAMP_EV_MONEY },
    { "shop",           PLATREVAMP_EV_SHOP },
    { "chat",           PLATREVAMP_EV_CHAT },
    { "dialog",         PLATREVAMP_EV_DIALOG },
    { "script_move",    PLATREVAMP_EV_SCRIPT_MOVE },
    { "objective",      PLATREVAMP_EV_OBJECTIVE },
    { "friends",        PLATREVAMP_EV_FRIENDS },
    { "guild",          PLATREVAMP_EV_GUILD },
    { "mail",           PLATREVAMP_EV_MAIL },
    { "link",           PLATREVAMP_EV_LINK },
    { "ui",             PLATREVAMP_EV_UI },
    { "sync",           PLATREVAMP_EV_SYNC },
};

/* engine facing DIR_* (NORTH=0/SOUTH=1/WEST=2/EAST=3) */
static const name_val kDir[] = {
    { "north", 0 }, { "south", 1 }, { "west", 2 }, { "east", 3 },
};

static int lookup(const name_val *tab, int n, const char *name)
{
    for (int i = 0; i < n; i++)
        if (strcmp(tab[i].name, name) == 0)
            return tab[i].val;
    return -1;
}
#define LOOKUP(tab, name) lookup((tab), \
    (int)(sizeof(tab) / sizeof(*(tab))), (name))

static void fail(char *err, size_t sz, int line, const char *msg)
{
    if (err && sz)
        snprintf(err, sz, "line %d: %s", line, msg);
}

const char *platrevamp_script_op_name(platrevamp_script_op op)
{
    switch (op) {
    case PLATREVAMP_SCRIPT_CONNECT:      return "connect";
    case PLATREVAMP_SCRIPT_AWAIT_STATUS: return "await";
    case PLATREVAMP_SCRIPT_AWAIT_EVENT:  return "await-event";
    case PLATREVAMP_SCRIPT_FRAMES:       return "frames";
    case PLATREVAMP_SCRIPT_MOVE:         return "move";
    case PLATREVAMP_SCRIPT_CHAT:         return "chat";
    case PLATREVAMP_SCRIPT_DISCONNECT:   return "disconnect";
    case PLATREVAMP_SCRIPT_RUN:          return "run";
    case PLATREVAMP_SCRIPT_SLEEP:        return "sleep";
    case PLATREVAMP_SCRIPT_MARK:         return "mark";
    case PLATREVAMP_SCRIPT_REPEAT:       return "repeat";
    }
    return "?";
}

int platrevamp_script_parse(const char *text, size_t len, platrevamp_script *out,
                         char *err, size_t err_sz)
{
    out->count = 0;

    size_t i = 0;
    int lineno = 0;
    while (i < len) {
        /* Slice out one line [i, eol). */
        size_t eol = i;
        while (eol < len && text[eol] != '\n')
            eol++;
        size_t raw_start = i, raw_end = eol;
        i = (eol < len) ? eol + 1 : eol;
        lineno++;

        /* Trim a trailing '\r' and surrounding blanks. */
        if (raw_end > raw_start && text[raw_end - 1] == '\r')
            raw_end--;
        size_t s = raw_start, e = raw_end;
        while (s < e && (text[s] == ' ' || text[s] == '\t'))
            s++;
        while (e > s && (text[e - 1] == ' ' || text[e - 1] == '\t'))
            e--;

        if (s == e || text[s] == '#')
            continue;               /* blank or whole-line comment */

        /* Copy the trimmed line into a bounded scratch buffer. It has to hold
         * the longest thing a line can carry -- a chat message at the wire's
         * cap, which counts characters and so runs to three times as many
         * bytes -- with the verb in front of it. */
        char buf[MMO_TEXT_BYTES(MMO_CHAT_TEXT_MAX) + 32];
        size_t n = e - s;
        if (n >= sizeof buf) {
            fail(err, err_sz, lineno, "line too long");
            return -1;
        }
        memcpy(buf, text + s, n);
        buf[n] = '\0';

        /* Verb is the first whitespace-delimited token; `rest` is what follows,
         * already left-trimmed, for the arg or the chat text. */
        char *verb = buf;
        char *rest = buf;
        while (*rest && *rest != ' ' && *rest != '\t')
            rest++;
        if (*rest) {
            *rest++ = '\0';
            while (*rest == ' ' || *rest == '\t')
                rest++;
        }
        /* Strip a trailing "whitespace + #" inline comment from the argument,
         * the base port's PC_INPUT convention — but never from a chat message,
         * whose payload is verbatim and may itself contain a '#'. */
        if (strcmp(verb, "chat") != 0) {
            char *h = rest;
            while (*h) {
                if (*h == '#' && (h == rest || h[-1] == ' ' || h[-1] == '\t')) {
                    *h = '\0';
                    break;
                }
                h++;
            }
            char *t = rest + strlen(rest);
            while (t > rest && (t[-1] == ' ' || t[-1] == '\t'))
                *--t = '\0';
        }
        int have_rest = (*rest != '\0');

        if (out->count >= PLATREVAMP_SCRIPT_MAX) {
            fail(err, err_sz, lineno, "too many directives");
            return -1;
        }
        platrevamp_script_action *a = &out->act[out->count];
        memset(a, 0, sizeof *a);
        a->line = lineno;

        if (strcmp(verb, "connect") == 0) {
            a->op = PLATREVAMP_SCRIPT_CONNECT;
        } else if (strcmp(verb, "disconnect") == 0) {
            a->op = PLATREVAMP_SCRIPT_DISCONNECT;
        } else if (strcmp(verb, "await") == 0) {
            if (!have_rest) { fail(err, err_sz, lineno, "await needs a status"); return -1; }
            int v = LOOKUP(kStatus, rest);
            if (v < 0) { fail(err, err_sz, lineno, "unknown status"); return -1; }
            a->op = PLATREVAMP_SCRIPT_AWAIT_STATUS;
            a->arg = v;
        } else if (strcmp(verb, "await-event") == 0) {
            if (!have_rest) { fail(err, err_sz, lineno, "await-event needs a kind"); return -1; }
            int v = LOOKUP(kEvent, rest);
            if (v < 0) { fail(err, err_sz, lineno, "unknown event kind"); return -1; }
            a->op = PLATREVAMP_SCRIPT_AWAIT_EVENT;
            a->arg = v;
        } else if (strcmp(verb, "frames") == 0) {
            if (!have_rest) { fail(err, err_sz, lineno, "frames needs a count"); return -1; }
            char *end = NULL;
            long v = strtol(rest, &end, 10);
            if (end == rest || *end != '\0' || v <= 0) {
                fail(err, err_sz, lineno, "frames needs a positive count");
                return -1;
            }
            a->op = PLATREVAMP_SCRIPT_FRAMES;
            a->arg = (int)v;
        } else if (strcmp(verb, "move") == 0 || strcmp(verb, "run") == 0) {
            if (!have_rest) { fail(err, err_sz, lineno, "a step needs a direction"); return -1; }
            int v = LOOKUP(kDir, rest);
            if (v < 0) { fail(err, err_sz, lineno, "unknown direction"); return -1; }
            a->op = verb[0] == 'm' ? PLATREVAMP_SCRIPT_MOVE : PLATREVAMP_SCRIPT_RUN;
            a->arg = v;
        } else if (strcmp(verb, "sleep") == 0 || strcmp(verb, "repeat") == 0) {
            int is_sleep = verb[0] == 's';
            if (!have_rest) {
                fail(err, err_sz, lineno, is_sleep ? "sleep needs milliseconds" : "repeat needs a count");
                return -1;
            }
            char *end = NULL;
            long v = strtol(rest, &end, 10);
            if (end == rest || *end != '\0' || v < (is_sleep ? 1 : 0) || v > 3600000) {
                fail(err, err_sz, lineno, is_sleep ? "sleep needs a positive count of milliseconds"
                                                   : "repeat needs a count of 0 or more");
                return -1;
            }
            a->op = is_sleep ? PLATREVAMP_SCRIPT_SLEEP : PLATREVAMP_SCRIPT_REPEAT;
            a->arg = (int)v;
        } else if (strcmp(verb, "mark") == 0) {
            a->op = PLATREVAMP_SCRIPT_MARK;
        } else if (strcmp(verb, "chat") == 0) {
            if (!have_rest) { fail(err, err_sz, lineno, "chat needs a message"); return -1; }
            if (strlen(rest) >= sizeof a->text) {
                fail(err, err_sz, lineno, "chat message too long");
                return -1;
            }
            a->op = PLATREVAMP_SCRIPT_CHAT;
            strcpy(a->text, rest);
        } else {
            fail(err, err_sz, lineno, "unknown directive");
            return -1;
        }
        out->count++;
    }

    return 0;
}
