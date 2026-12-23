/* contestq.c -- see contestq.h. */
#include "contestq.h"

#include <string.h>

enum { TAKE, HOLD, DISCARD };

void mmo_contestq_reset(mmo_contestq *q)
{
    memset(q, 0, sizeof *q);
}

void mmo_contestq_enter(mmo_contestq *q, int seat, int round)
{
    if (seat >= 0 && seat < MMO_CONTESTQ_SEATS && round > 0
        && round <= MMO_CONTESTQ_ROUND_LAST)
        q->seat_round[seat] = round;
}

int mmo_contestq_full(const mmo_contestq *q)
{
    return q->count + q->n_held >= MMO_CONTESTQ_LEN;
}

int mmo_contestq_near_full(const mmo_contestq *q)
{
    return q->count + q->n_held >= MMO_CONTESTQ_LEN - MMO_CONTESTQ_SEATS;
}

int mmo_contestq_has(const mmo_contestq *q, int cmd)
{
    int i;

    for (i = 0; i < q->count; i++)
        if (q->q[(q->head + i) % MMO_CONTESTQ_LEN].cmd == cmd)
            return 1;
    return 0;
}

int mmo_contestq_push(mmo_contestq *q, int from, const uint8_t *frame, int len)
{
    mmo_contestq_msg *m;

    if (len < 1 || len - 1 > MMO_CONTESTQ_DATA || from < 0
        || from >= MMO_CONTESTQ_SEATS)
        return 0;
    /* The countdown is a state and not an event: only the latest matters, and a
     * client that stops for a second would otherwise find sixty of them queued in
     * front of something that does. */
    if (frame[0] == MMO_CONTESTQ_CMD_CLOCK && q->count > 0) {
        m = &q->q[(q->head + q->count - 1) % MMO_CONTESTQ_LEN];
        if (m->cmd == MMO_CONTESTQ_CMD_CLOCK && m->from == from
            && m->len == len - 1) {
            memcpy(m->data, frame + 1, (size_t)m->len);
            return 1;
        }
    }
    if (mmo_contestq_full(q)) {
        q->dropped++;
        return 0;
    }
    m = &q->q[(q->head + q->count) % MMO_CONTESTQ_LEN];
    m->cmd = frame[0];
    m->from = from;
    m->round = q->seat_round[from];
    m->len = len - 1;
    /* A handler reads as many bytes as its command has, whatever came. */
    memset(m->data, 0, sizeof m->data);
    if (m->len > 0)
        memcpy(m->data, frame + 1, (size_t)m->len);
    q->count++;
    return 1;
}

/* The opening's commands, each of which adds one to the engine's counter. */
static int counts(int cmd)
{
    return (cmd >= 26 && cmd <= 33) || cmd == 36 || cmd == 37;
}

static int room_for(mmo_contestq *q, const mmo_contestq_gate *gate,
                    const mmo_contestq_msg *m)
{
    if (counts(m->cmd)) {
        if (gate->count == NULL)
            return TAKE;
        /* One from each seat is a full count; a second from the same seat is the
         * next step's. */
        if (*gate->count == 0)
            q->counted = 0;
        if (q->counted & (1 << m->from))
            return HOLD;
        q->counted |= 1 << m->from;
        return TAKE;
    }
    if (m->cmd != MMO_CONTESTQ_CMD_ROUND && m->cmd != MMO_CONTESTQ_CMD_DANCE)
        return TAKE;

    if (m->round != 0) {
        if (m->round < gate->round)
            return DISCARD;
        if (m->round > gate->round)
            return HOLD;
    }
    /* This round's, or not said. Both write into the round's own memory, so only
     * while it is known to be running. */
    if (gate->mailbox == NULL)
        return m->round != 0 ? DISCARD : HOLD;
    if (m->cmd == MMO_CONTESTQ_CMD_DANCE)
        return gate->round == MMO_CONTESTQ_ROUND_DANCE ? TAKE : DISCARD;
    return gate->mailbox[m->from] ? HOLD : TAKE;
}

void mmo_contestq_begin(mmo_contestq *q)
{
    q->left = q->count;
    q->waiting = 0;
}

int mmo_contestq_next(mmo_contestq *q, const mmo_contestq_gate *gate,
                      mmo_contestq_msg *out)
{
    while (q->left > 0 && q->count > 0) {
        mmo_contestq_msg *m = &q->q[q->head];
        int room = HOLD;

        q->left--;
        q->head = (q->head + 1) % MMO_CONTESTQ_LEN;
        q->count--;
        if (!(q->waiting & (1 << m->from)))
            room = room_for(q, gate, m);
        if (room == TAKE) {
            *out = *m;
            return 1;
        }
        if (room == HOLD) {
            q->waiting |= 1 << m->from;
            q->held[q->n_held++] = *m;
        }
    }
    /* What has to wait goes back in front of whatever came meanwhile. */
    while (q->n_held > 0) {
        q->head = (q->head + MMO_CONTESTQ_LEN - 1) % MMO_CONTESTQ_LEN;
        q->q[q->head] = q->held[--q->n_held];
        q->count++;
    }
    q->left = 0;
    return 0;
}
