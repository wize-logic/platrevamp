/* contestq.h -- a link contest's commands, handed over when there is room.
 *
 * The DS delivered at most one packet per console per frame, and a contest keeps
 * its place in line by that spacing alone. A socket has no such spacing: several
 * commands arrive in one frame, or none for ten. One command lost is a contest
 * that never ends, because nobody asks for it again.
 *
 * So what arrives waits here, and is given out only once what it goes into can
 * take it. Three things decide that:
 *
 *   - The opening counts commands. A follower steps on "one or more arrived" and
 *     zeroes the count, so a second one from the same seat waits for the zero.
 *   - A round has one mailbox per seat, so a second message waits for the first
 *     to be taken out.
 *   - Nothing makes the seats start a round together, so a message sent in a
 *     round this client has not reached waits for it, and one from a round it has
 *     left is dropped.
 *
 * Each seat's own order is kept whatever the others are doing.
 */
#ifndef MMO_CONTESTQ_H
#define MMO_CONTESTQ_H

#include <stdint.h>

#define MMO_CONTESTQ_LEN   48
#define MMO_CONTESTQ_SEATS 4
#define MMO_CONTESTQ_DATA  1024

/* The engine's own numbers for the commands that care when they arrive. */
#define MMO_CONTESTQ_CMD_ROUND 24   /* into the sender's mailbox */
#define MMO_CONTESTQ_CMD_DANCE 25   /* a dance step, applied to the round itself */
#define MMO_CONTESTQ_CMD_CLOCK 34   /* the dress-up countdown, every frame */

/* Rounds, from 1 in the order they are played: scoring the dress-up, the dance,
 * the acting and the final scoring. */
#define MMO_CONTESTQ_ROUND_DANCE 2
#define MMO_CONTESTQ_ROUND_LAST  4

typedef struct {
    int cmd;
    int from;       /* the sender's seat */
    int round;      /* the round it was sent in, 0 for not said */
    int len;
    uint8_t data[MMO_CONTESTQ_DATA];
} mmo_contestq_msg;

typedef struct {
    mmo_contestq_msg q[MMO_CONTESTQ_LEN];
    mmo_contestq_msg held[MMO_CONTESTQ_LEN];
    int head, count;
    int n_held;
    int left;       /* what this frame has still to look at */
    int waiting;    /* seats with something held this frame */
    int counted;    /* seats in the count the engine has yet to take */
    int seat_round[MMO_CONTESTQ_SEATS];
    int dropped;
} mmo_contestq;

/* What the engine can take, asked again for every command. */
typedef struct {
    int round;              /* the round this client is in, or was last */
    const uint8_t *mailbox; /* its four "full" flags, NULL when none is running */
    const uint8_t *count;   /* the opening's counter, NULL when there is none */
} mmo_contestq_gate;

void mmo_contestq_reset(mmo_contestq *q);

/* `seat` says it has entered `round`; what it sends from here on is that round's.
 * A seat whose client is too old to say so stays at 0. */
void mmo_contestq_enter(mmo_contestq *q, int seat, int round);

/* One command, its id leading the frame. Returns 0 when it had to be dropped. */
int mmo_contestq_push(mmo_contestq *q, int from, const uint8_t *frame, int len);

/* No room for another, and no room for one more frame's worth. */
int mmo_contestq_full(const mmo_contestq *q);
int mmo_contestq_near_full(const mmo_contestq *q);

int mmo_contestq_has(const mmo_contestq *q, int cmd);

/* One frame: begin, then next until it returns 0. What is pushed in between,
 * by a handler that answers, is left for the frame after. */
void mmo_contestq_begin(mmo_contestq *q);
int mmo_contestq_next(mmo_contestq *q, const mmo_contestq_gate *gate,
                      mmo_contestq_msg *out);

#endif
