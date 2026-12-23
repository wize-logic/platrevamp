/* contestq_test.c -- a link contest survives commands arriving in clumps.
 *
 * Each case plays the engine's own side of it: the opening's counter, a round's
 * mailbox, and seats that enter the rounds at different times. */
#include "contestq.h"

#include <stdio.h>
#include <string.h>

static mmo_contestq q;
static int fails;

static void check(int ok, const char *what)
{
    if (!ok) {
        printf("  FAIL contestq: %s\n", what);
        fails++;
    }
}

static void say(int from, int cmd, int value)
{
    uint8_t f[2] = { (uint8_t)cmd, (uint8_t)value };

    mmo_contestq_push(&q, from, f, 2);
}

/* The leader's four broadcasts landing in one frame: a follower that takes "one
 * or more arrived" as one step has to take four steps. */
static void opening(void)
{
    uint8_t count = 0;
    mmo_contestq_gate gate = { 0, NULL, &count };
    mmo_contestq_msg m;
    int frame, i, steps = 0, order = 1;

    mmo_contestq_reset(&q);
    for (i = 0; i < 4; i++)
        say(0, 29, i);
    for (frame = 0; frame < 20; frame++) {
        mmo_contestq_begin(&q);
        while (mmo_contestq_next(&q, &gate, &m)) {
            order &= m.data[0] == steps;
            count++;
        }
        if (frame % 2 == 1 && count > 0) {
            count = 0;
            steps++;
        }
    }
    check(steps == 4 && order, "four broadcasts in one frame are four steps");

    /* And one from each seat still makes a full count at once. */
    mmo_contestq_reset(&q);
    count = 0;
    for (i = 0; i < 4; i++)
        say(i, 26, i);
    mmo_contestq_begin(&q);
    while (mmo_contestq_next(&q, &gate, &m))
        count++;
    check(count == 4, "one from each seat is counted together");
}

static void mailbox(void)
{
    uint8_t box[4] = { 0 };
    mmo_contestq_gate gate = { 1, box, NULL };
    mmo_contestq_msg m;
    int got[2] = { 0, 0 }, frame, i, order = 1;

    mmo_contestq_reset(&q);
    mmo_contestq_enter(&q, 0, 1);
    mmo_contestq_enter(&q, 1, 1);
    for (i = 0; i < 5; i++) {
        say(0, 24, i);
        say(1, 24, i);
    }
    for (frame = 0; frame < 20; frame++) {
        mmo_contestq_begin(&q);
        while (mmo_contestq_next(&q, &gate, &m)) {
            check(!box[m.from], "a full mailbox is left alone");
            order &= m.data[0] == got[m.from]++;
            box[m.from] = 1;
        }
        /* The engine empties one a frame, the lowest seat first. */
        if (box[0])
            box[0] = 0;
        else
            box[1] = 0;
    }
    check(got[0] == 5 && got[1] == 5 && order,
          "every message comes out, in its seat's order");
}

static void rounds(void)
{
    uint8_t box[4] = { 0 };
    mmo_contestq_gate gate = { 1, box, NULL };
    mmo_contestq_msg m;
    int n = 0;

    /* A quick seat is in the dance while this one is still scoring. */
    mmo_contestq_reset(&q);
    mmo_contestq_enter(&q, 1, 1);
    say(1, 24, 7);
    mmo_contestq_enter(&q, 1, 2);
    say(1, 24, 8);
    say(1, 25, 9);
    mmo_contestq_begin(&q);
    while (mmo_contestq_next(&q, &gate, &m)) {
        check(m.data[0] == 7, "only this round's message is given out");
        box[1] = 1;
        n++;
    }
    check(n == 1, "the next round's messages wait");

    /* Between the rounds there is no mailbox to put anything in. */
    gate.mailbox = NULL;
    mmo_contestq_begin(&q);
    check(!mmo_contestq_next(&q, &gate, &m), "nothing is given out between rounds");

    gate.round = 2;
    gate.mailbox = box;
    box[1] = 0;
    mmo_contestq_begin(&q);
    n = 0;
    while (mmo_contestq_next(&q, &gate, &m)) {
        check(m.data[0] == 8 + n, "they come out in order once it starts");
        box[1] = 1;
        n++;
    }
    check(n == 2, "both of them");

    /* One left over from a round that has ended is not the next round's. */
    say(1, 24, 1);
    gate.round = 3;
    box[1] = 0;
    mmo_contestq_begin(&q);
    check(!mmo_contestq_next(&q, &gate, &m) && q.count == 0,
          "a message from a round that is over is dropped");

    /* A client too old to say its round is taken at its word. */
    say(2, 24, 5);
    mmo_contestq_begin(&q);
    check(mmo_contestq_next(&q, &gate, &m) && m.data[0] == 5,
          "a seat that never names a round is still heard");

    /* A dance step writes into the dance and nothing else. */
    mmo_contestq_reset(&q);
    say(1, 25, 1);
    mmo_contestq_begin(&q);
    check(!mmo_contestq_next(&q, &gate, &m) && q.count == 0,
          "a dance step outside the dance is dropped");
}

static void clock_and_room(void)
{
    mmo_contestq_gate gate = { 0, NULL, NULL };
    mmo_contestq_msg m;
    int i;

    mmo_contestq_reset(&q);
    for (i = 0; i < 200; i++)
        say(0, 34, i);
    say(0, 35, 1);
    check(q.count == 2 && q.dropped == 0, "a stalled client keeps one countdown");
    mmo_contestq_begin(&q);
    check(mmo_contestq_next(&q, &gate, &m) && m.data[0] == 199,
          "and it is the latest");

    /* What a handler sends waits a frame, and behind what is already held. */
    {
        uint8_t box[4] = { 1, 0, 0, 0 };
        mmo_contestq_gate full = { 0, box, NULL };

        mmo_contestq_reset(&q);
        say(0, 24, 1);
        say(1, 24, 1);
        mmo_contestq_begin(&q);
        check(mmo_contestq_next(&q, &full, &m) && m.from == 1, "seat 1 has room");
        say(0, 24, 2);
        check(!mmo_contestq_next(&q, &full, &m), "an answer waits a frame");
        box[0] = 0;
        mmo_contestq_begin(&q);
        check(mmo_contestq_next(&q, &full, &m) && m.data[0] == 1,
              "and comes after what was held");
    }

    mmo_contestq_reset(&q);
    for (i = 0; i < MMO_CONTESTQ_LEN + 3; i++)
        say(0, 24, i);
    check(mmo_contestq_full(&q) && q.dropped == 3, "a full queue says so");
}

int contestq_tests_run(void)
{
    fails = 0;
    opening();
    mailbox();
    rounds();
    clock_and_room();
    printf("contestq: %s\n", fails ? "FAILED" : "all checks passed");
    return fails;
}
