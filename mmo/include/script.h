/* script.h — a text script of client actions, parsed to a typed action list.
 *
 * A session is only reproducible if its input comes from outside the program.
 * The CLI's other commands each bake a fixed sequence of connects, waits and
 * moves into C; this module reads that sequence from a file instead, so the same
 * script drives the same session every run. It is the client-level analog of the
 * base port's frame-addressed PC_INPUT: there the script feeds the keypad, here
 * it feeds the session API (connect / await / move / chat / disconnect).
 *
 * This half is only the parser — pure, no socket, no client — so its output is a
 * known-answer function of its input and can be checked without a server. The
 * executor that walks the list against a live client lives in the CLI front end,
 * where the frame pacing does. */
#ifndef MMO_SCRIPT_H
#define MMO_SCRIPT_H

#include <stddef.h>

#include "client.h"

typedef enum {
    PLATREVAMP_SCRIPT_CONNECT = 0,  /* start the session FSM (target from the CLI) */
    PLATREVAMP_SCRIPT_AWAIT_STATUS, /* pump until .arg (an platrevamp_status) is reached */
    PLATREVAMP_SCRIPT_AWAIT_EVENT,  /* pump until an .arg (platrevamp_event_kind) is polled */
    PLATREVAMP_SCRIPT_FRAMES,       /* pump .arg frames (let a burst settle / pace) */
    PLATREVAMP_SCRIPT_MOVE,         /* send one step; .arg is a facing DIR_* (0..3) */
    PLATREVAMP_SCRIPT_CHAT,         /* send .text as a chat line */
    PLATREVAMP_SCRIPT_DISCONNECT,   /* tear the session down */
    PLATREVAMP_SCRIPT_RUN,          /* send one running step; .arg is a facing DIR_* */
    PLATREVAMP_SCRIPT_SLEEP,        /* pump for .arg milliseconds of wall clock */
    PLATREVAMP_SCRIPT_MARK,         /* where the next `repeat` jumps back to */
    PLATREVAMP_SCRIPT_REPEAT        /* run mark..here .arg more times; 0 = forever */
} platrevamp_script_op;

typedef struct {
    platrevamp_script_op op;
    int  arg;         /* AWAIT_STATUS: platrevamp_status; AWAIT_EVENT: platrevamp_event_kind;
                       * FRAMES: count (>0); MOVE, RUN: facing DIR_* (0..3);
                       * SLEEP: milliseconds (>0); REPEAT: passes (0 = forever) */
    char text[MMO_TEXT_BYTES(MMO_CHAT_TEXT_MAX)]; /* CHAT: the line to send */
    int  line;        /* 1-based source line, for the executor's trace */
} platrevamp_script_action;

#define PLATREVAMP_SCRIPT_MAX 256   /* actions per script; overflow is a parse error */

typedef struct {
    platrevamp_script_action act[PLATREVAMP_SCRIPT_MAX];
    int count;
} platrevamp_script;

/* Parse `len` bytes of script text into *out. Blank lines and lines whose first
 * non-space character is '#' are ignored; a trailing "whitespace + #" comment is
 * stripped from a directive's argument (the base port's PC_INPUT convention),
 * except on a chat line, whose message is taken verbatim and may contain a '#'.
 * Every other line is one directive. Returns 0 on success, or -1 on the first
 * malformed line, writing a "line N: ..." diagnostic into err (NUL-terminated). */
int platrevamp_script_parse(const char *text, size_t len, platrevamp_script *out,
                         char *err, size_t err_sz);

/* The directive verb for a parsed op, for the executor's trace. */
const char *platrevamp_script_op_name(platrevamp_script_op op);

#endif /* MMO_SCRIPT_H */
