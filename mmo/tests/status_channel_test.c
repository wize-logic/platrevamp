/* status_channel_test.c — the page a session's state is published on, and the
 * sentence the window and the launcher make out of it.
 *
 * The claim worth asserting is not that a struct has fields. It is that TWO
 * NUMBERINGS AGREE. The page carries platrevamp_status (client.h) verbatim rather
 * than a second enum, because a second enum is a thing to forget; that only
 * works while the values are identical, and the day someone inserts a state in
 * the middle of client.h nothing else in this repository would notice — the
 * game would publish 5 for JOINING and two 64-bit programs would caption it
 * SIGNED IN, with every round-trip still passing. This suite is the only place
 * the two headers are compiled together.
 *
 * The rest is the seqlock and the policy. The seqlock matters because the
 * reason is a sentence and half of one failure's words followed by half of the
 * next one's is a sentence that never happened; the policy matters because
 * "which of these states means the session is OVER" is what the launcher acts
 * on, and it is one wrong answer away from tearing every session down a frame
 * after it starts. Both are checked here rather than by starting a game. */

#include <stdio.h>
#include <string.h>

#include "client.h"
#include "status_channel.h"
#include "view_status.h"

static int failures;

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) {                                                             \
            printf("  ok   %s\n", msg);                                         \
        } else {                                                                \
            printf("  FAIL %s\n", msg);                                         \
            failures++;                                                         \
        }                                                                       \
    } while (0)

static void page_init(struct platrevamp_status_shm *s)
{
    memset(s, 0, sizeof *s);
    s->magic = PLATREVAMP_STATUS_MAGIC;
    s->version = PLATREVAMP_STATUS_VERSION;
}

/* The whole point of the file: the page's numbering IS the client's. */
static void test_states_agree(void)
{
    CHECK((uint32_t)PLATREVAMP_DISCONNECTED    == PLATREVAMP_ST_DISCONNECTED &&
          (uint32_t)PLATREVAMP_CONNECTING      == PLATREVAMP_ST_CONNECTING &&
          (uint32_t)PLATREVAMP_HANDSHAKING     == PLATREVAMP_ST_HANDSHAKING &&
          (uint32_t)PLATREVAMP_AUTHENTICATING  == PLATREVAMP_ST_AUTHENTICATING &&
          (uint32_t)PLATREVAMP_AUTHED          == PLATREVAMP_ST_AUTHED &&
          (uint32_t)PLATREVAMP_REQUESTING_GAME == PLATREVAMP_ST_REQUESTING_GAME &&
          (uint32_t)PLATREVAMP_JOINING_GAME    == PLATREVAMP_ST_JOINING_GAME &&
          (uint32_t)PLATREVAMP_IN_GAME         == PLATREVAMP_ST_IN_GAME &&
          (uint32_t)PLATREVAMP_FAILED          == PLATREVAMP_ST_FAILED,
          "the page's states are the client's own, value for value");
    CHECK((uint32_t)PLATREVAMP_FAILED + 1u == PLATREVAMP_ST_N,
          "and nothing has been added to the client's enum without being added "
          "here");
}

static void test_layout(void)
{
    struct platrevamp_status_shm s;

    CHECK(sizeof s == 8u * 4u + PLATREVAMP_STATUS_REASON,
          "the page is eight words and a sentence, with no padding to disagree "
          "about across the -m32 / 64-bit split");
    CHECK(PLATREVAMP_STATUS_REASON >= sizeof ((platrevamp_event *)0)->message,
          "the reason holds the longest message the client can produce");
    page_init(&s);
    CHECK(s.magic == 0x4F4D5354u, "the magic is 'OMST'");
}

static void test_publish_read(void)
{
    struct platrevamp_status_shm s;
    uint32_t state = 99, flags = 99, gen = 99;
    char reason[PLATREVAMP_STATUS_REASON];

    page_init(&s);
    platrevamp_status_publish(&s, PLATREVAMP_ST_CONNECTING,
                           PLATREVAMP_STATUS_F_SESSION, "");
    CHECK(platrevamp_status_read(&s, &state, &flags, &gen, reason) &&
          state == PLATREVAMP_ST_CONNECTING && flags == PLATREVAMP_STATUS_F_SESSION &&
          reason[0] == '\0',
          "a published state reads back as itself");
    CHECK(gen == 1 && (s.seq & 1u) == 0,
          "one publish is one generation, and the lock is left even");

    platrevamp_status_publish(&s, PLATREVAMP_ST_FAILED,
                           PLATREVAMP_STATUS_F_SESSION, "login refused");
    CHECK(platrevamp_status_read(&s, &state, &flags, &gen, reason) &&
          state == PLATREVAMP_ST_FAILED && gen == 2 &&
          strcmp(reason, "login refused") == 0,
          "the failure and its words arrive together");

    /* The same state twice is still two events — a second failure with the same
     * reason must not read as "nothing happened". */
    platrevamp_status_publish(&s, PLATREVAMP_ST_FAILED,
                           PLATREVAMP_STATUS_F_SESSION, "login refused");
    CHECK(platrevamp_status_read(&s, NULL, NULL, &gen, NULL) && gen == 3,
          "a repeated state still counts as a transition");
}

/* A reader that arrives inside a write must come away with nothing rather than
 * with half a sentence. Simulated by leaving the sequence odd, which is exactly
 * the state a writer is in between its two stores. */
static void test_torn_read_refused(void)
{
    struct platrevamp_status_shm s;
    uint32_t state = 0;
    char reason[PLATREVAMP_STATUS_REASON];

    page_init(&s);
    platrevamp_status_publish(&s, PLATREVAMP_ST_AUTHED, PLATREVAMP_STATUS_F_SESSION,
                           "");
    s.seq |= 1u;                     /* a write is in flight */
    memcpy((void *)s.reason, "half a sen", 10);
    CHECK(!platrevamp_status_read(&s, &state, NULL, NULL, reason),
          "a read that lands inside a write returns nothing at all");

    s.magic = 0;
    CHECK(!platrevamp_status_read(&s, &state, NULL, NULL, reason),
          "a page with no magic is not read");
    s.magic = PLATREVAMP_STATUS_MAGIC;
    s.version = PLATREVAMP_STATUS_VERSION + 1u;
    CHECK(!platrevamp_status_read(&s, &state, NULL, NULL, reason),
          "nor is one whose version is not ours");
}

/* Which states end a session. This is what the launcher acts on: a wrong yes
 * kills a live game, a wrong no leaves a window drawing a world nobody is
 * connected to. */
static void test_over(void)
{
    CHECK(!platrevamp_status_over(PLATREVAMP_ST_DISCONNECTED, 0),
          "a run with no session configured is never 'over'");
    CHECK(!platrevamp_status_over(PLATREVAMP_ST_DISCONNECTED,
                              PLATREVAMP_STATUS_F_SESSION),
          "nor is a session that has not connected yet");
    CHECK(platrevamp_status_over(PLATREVAMP_ST_DISCONNECTED,
                             PLATREVAMP_STATUS_F_SESSION |
                             PLATREVAMP_STATUS_F_WAS_LIVE),
          "a session that was live and is now disconnected is over");
    CHECK(platrevamp_status_over(PLATREVAMP_ST_FAILED, PLATREVAMP_STATUS_F_SESSION),
          "a failure is over whether or not it ever connected");
    CHECK(!platrevamp_status_over(PLATREVAMP_ST_CONNECTING,
                               PLATREVAMP_STATUS_F_SESSION) &&
          !platrevamp_status_over(PLATREVAMP_ST_IN_GAME,
                               PLATREVAMP_STATUS_F_SESSION |
                               PLATREVAMP_STATUS_F_WAS_LIVE),
          "and nothing in flight or in the world is");
}

static void test_captions(void)
{
    uint32_t i;
    int all_named = 1;

    for (i = 0; i < PLATREVAMP_ST_N; i++) {
        const char *c = platrevamp_status_caption(i, PLATREVAMP_STATUS_F_SESSION);

        if (c == NULL || c[0] == '\0' || strcmp(c, "UNKNOWN") == 0)
            all_named = 0;
    }
    CHECK(all_named, "every state a session can be in has words for a player");
    CHECK(strcmp(platrevamp_status_caption(PLATREVAMP_ST_DISCONNECTED, 0),
                 "NOT CONNECTED") == 0,
          "a run with no server is 'not connected', not 'disconnected'");
    CHECK(strcmp(platrevamp_status_caption(PLATREVAMP_ST_DISCONNECTED,
                                        PLATREVAMP_STATUS_F_SESSION),
                 "DISCONNECTED") == 0 &&
          strcmp(platrevamp_status_caption(PLATREVAMP_ST_DISCONNECTED,
                                        PLATREVAMP_STATUS_F_SESSION |
                                        PLATREVAMP_STATUS_F_WAS_LIVE),
                 "CONNECTION LOST") == 0,
          "a link that broke under a live session says so, and a session "
          "that is merely not up does not");
    CHECK(strcmp(platrevamp_status_caption(PLATREVAMP_ST_CONNECTING,
                                        PLATREVAMP_STATUS_F_SESSION |
                                        PLATREVAMP_STATUS_F_WAS_LIVE |
                                        PLATREVAMP_STATUS_F_REJOIN),
                 "RECONNECTING") == 0 &&
          strcmp(platrevamp_status_caption(PLATREVAMP_ST_DISCONNECTED,
                                        PLATREVAMP_STATUS_F_SESSION |
                                        PLATREVAMP_STATUS_F_WAS_LIVE |
                                        PLATREVAMP_STATUS_F_REJOIN),
                 "RECONNECTING") == 0,
          "a rejoin campaign is one word through every state it flaps "
          "through");
    CHECK(!platrevamp_status_over(PLATREVAMP_ST_DISCONNECTED,
                               PLATREVAMP_STATUS_F_SESSION |
                               PLATREVAMP_STATUS_F_WAS_LIVE |
                               PLATREVAMP_STATUS_F_REJOIN) &&
          !platrevamp_status_over(PLATREVAMP_ST_FAILED,
                               PLATREVAMP_STATUS_F_SESSION |
                               PLATREVAMP_STATUS_F_WAS_LIVE |
                               PLATREVAMP_STATUS_F_REJOIN),
          "a campaign between attempts is not an ended session, or the "
          "launcher would kill the game for it");
    CHECK(strcmp(platrevamp_status_caption(PLATREVAMP_ST_IN_GAME,
                                        PLATREVAMP_STATUS_F_SESSION |
                                        PLATREVAMP_STATUS_F_WAS_LIVE |
                                        PLATREVAMP_STATUS_F_REJOIN),
                 "ONLINE") == 0,
          "and a campaign that reached the world never captions it "
          "RECONNECTING");
    CHECK(strcmp(platrevamp_status_caption(PLATREVAMP_ST_FAILED,
                                        PLATREVAMP_STATUS_F_SESSION),
                 "SERVER SAID NO") == 0 &&
          strcmp(platrevamp_status_caption(PLATREVAMP_ST_FAILED,
                                        PLATREVAMP_STATUS_F_SESSION |
                                        PLATREVAMP_STATUS_F_WAS_LIVE),
                 "CONNECTION LOST") == 0,
          "a refusal and a broken link are the same state and different "
          "sentences");
}

/* What the window puts over the picture, without a window. */
static void test_banner_policy(void)
{
    struct view_status st;
    char line[64], detail[PLATREVAMP_STATUS_REASON];
    uint32_t colour = 0;

    view_status_init(&st);
    CHECK(!view_status_banner(&st, 0, line, sizeof line, detail, sizeof detail,
                              &colour),
          "nothing is drawn before anything has been read");

    st.any = 1;
    st.flags = PLATREVAMP_STATUS_F_SESSION;
    st.state = PLATREVAMP_ST_CONNECTING;
    CHECK(view_status_banner(&st, 60000, line, sizeof line, detail,
                             sizeof detail, &colour) &&
          strcmp(line, "CONNECTING") == 0,
          "a connect that is still trying stays on screen however long it takes");

    st.state = PLATREVAMP_ST_IN_GAME;
    st.flags |= PLATREVAMP_STATUS_F_WAS_LIVE;
    CHECK(view_status_banner(&st, 0, line, sizeof line, detail, sizeof detail,
                             &colour),
          "arriving in the world is said");
    CHECK(!view_status_banner(&st, PLATREVAMP_VIEW_STATUS_SETTLED_MS, line,
                              sizeof line, detail, sizeof detail, &colour),
          "and then gets out of the way of the game");

    st.state = PLATREVAMP_ST_JOINING_GAME;
    CHECK(view_status_banner(&st, 0, line, sizeof line, detail, sizeof detail,
                             &colour) &&
          strcmp(line, "JOINING") == 0,
          "arriving at the character list is said");
    CHECK(!view_status_banner(&st, PLATREVAMP_VIEW_STATUS_SETTLED_MS, line,
                              sizeof line, detail, sizeof detail, &colour),
          "and then gets out of the way of the lobby");

    st.state = PLATREVAMP_ST_FAILED;
    snprintf(st.reason, sizeof st.reason, "connect: Connection refused");
    CHECK(view_status_banner(&st, 60000, line, sizeof line, detail,
                             sizeof detail, &colour) &&
          strcmp(line, "CONNECTION LOST") == 0 &&
          strcmp(detail, "connect: Connection refused") == 0 &&
          colour == 0xFF5050u,
          "a session that ended stays up, in red, with the reason under it");

    st.flags = 0;
    CHECK(!view_status_banner(&st, 0, line, sizeof line, detail, sizeof detail,
                              &colour),
          "and a run with no session is never captioned at all");
}

int status_channel_tests_run(void)
{
    failures = 0;
    printf("status channel:\n");
    test_states_agree();
    test_layout();
    test_publish_read();
    test_torn_read_refused();
    test_over();
    test_captions();
    test_banner_policy();
    if (failures == 0) printf("status channel: all checks passed\n");
    else printf("status channel: %d check(s) FAILED\n", failures);
    return failures;
}
