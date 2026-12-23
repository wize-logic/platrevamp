/* world_state_test.c -- what a session holds while it is in the world, across
 * the two things that interrupt one: a warp, and a link that drops and is made
 * again. And the queue it is all told to the host through.
 *
 * client.c is compiled in here rather than linked, because what is under test
 * is what happens to a frame after it is decoded, and the only way to that from
 * outside is a server. The bodies fed in are the wire's own: the money one is
 * the committed capture game_test.c reads too. */
#include "../src/client.c"

#include <sys/socket.h>
#include <unistd.h>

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

static const u8 CASH_1900[] = { 0x01, 0x00, 0x6c, 0x07, 0x00, 0x00 };
static const u8 RENDER_ON[] = { 0x01 };

/* A client on one end of a socketpair, as a fresh or a repeated session. */
static int start(platrevamp_client *c)
{
    platrevamp_config cfg;
    int sv[2];

    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0)
        return -1;
    memset(&cfg, 0, sizeof cfg);
    cfg.user = "test";
    cfg.pass = "test";
    cfg.mode = PLATREVAMP_MODE_GAME_JOIN;
    if (platrevamp_client_attach_fd(c, sv[1], &cfg) != 0)
        return -1;
    return sv[0];
}

static void arrive(platrevamp_client *c, u8 opcode, const u8 *body, size_t n)
{
    memcpy(c->gbuf, body, n);
    apply_enter_window(c, opcode, n);
}

static int drain(platrevamp_client *c, platrevamp_event_kind kind)
{
    platrevamp_event ev;
    int seen = 0;

    while (platrevamp_client_poll_event(c, &ev))
        seen += ev.kind == kind;
    return seen;
}

static void test_warp_keeps_news(void)
{
    platrevamp_client *c = platrevamp_client_new();
    int peer = start(c);

    printf("a warp does not lose what the server says during it:\n");
    c->ph = P_GAME_ENTER;
    c->warping = 1;
    c->status = PLATREVAMP_IN_GAME;
    drain(c, PLATREVAMP_EV_WARP);

    c->ws.money = 500;
    arrive(c, MMO_GAME_OP_LOCAL_CHAR_DELTA, CASH_1900, sizeof CASH_1900);
    CHECK(c->ws.money == 1900, "money paid in while the map loads is counted");
    CHECK(c->ph == P_GAME_ENTER && c->warping, "and the warp is still under way");

    arrive(c, MMO_GAME_OP_RENDER, RENDER_ON, sizeof RENDER_ON);
    CHECK(c->ph == P_IN_GAME && !c->warping, "the screen coming up ends it");
    CHECK(drain(c, PLATREVAMP_EV_WARP) == 1, "with one WARP for the host");

    close(peer);
    platrevamp_client_free(c);
}

static void test_join_seats_the_block(void)
{
    platrevamp_client *c = platrevamp_client_new();
    int peer = start(c);

    printf("a join seats state that arrives after the map does:\n");
    c->ph = P_GAME_ENTER;
    arrive(c, MMO_GAME_OP_LOCAL_CHAR_DELTA, CASH_1900, sizeof CASH_1900);
    CHECK(c->ws.money == 1900, "money in the join's last window is held");
    arrive(c, MMO_GAME_OP_RENDER, RENDER_ON, sizeof RENDER_ON);
    CHECK(drain(c, PLATREVAMP_EV_JOINED) == 1, "and JOINED follows it");

    close(peer);
    platrevamp_client_free(c);
}

static void test_rejoin_starts_clean(void)
{
    platrevamp_client *c = platrevamp_client_new();
    int peer = start(c), again;

    printf("a session made again is not still in the old one's battle:\n");
    c->battle = PLATREVAMP_BATTLE_ACTIVE;
    c->field.valid = 1;
    memset(&c->link, 1, sizeof c->link);
    memset(&c->contest, 1, sizeof c->contest);
    c->contest_count = 3;
    c->script_state.seated = 1;
    close(peer);

    /* What platrevamp_client_start does before it dials again. */
    mmo_net_close(&c->net);
    c->ph = P_IDLE;
    again = start(c);
    CHECK(again >= 0, "the client starts a second session");
    CHECK(c->battle == PLATREVAMP_BATTLE_NONE && !c->field.valid, "the battle is over");
    {
        platrevamp_link none;

        memset(&none, 0, sizeof none);
        CHECK(memcmp(&c->link, &none, sizeof none) == 0, "the player group is empty");
    }
    CHECK(c->contest_count == 0, "the contest's queue is empty");
    CHECK(!c->script_state.seated, "the story waits to be seated again");

    close(again);
    platrevamp_client_free(c);
}

static void test_crowd_waits_its_turn(void)
{
    platrevamp_client *c = platrevamp_client_new();
    platrevamp_entity_appearance ap;
    int peer = start(c), first, total, i;

    printf("a crowd that arrives at once is all told to the host:\n");
    memset(&ap, 0, sizeof ap);
    platrevamp_entity_mgr_init(&c->ent, PLATREVAMP_ENTITY_NETID_CEIL);
    for (i = 0; i < PLATREVAMP_ENTITY_NETID_CEIL; i++)
        platrevamp_entity_spawn(&c->ent, 1000u + (u32)i, i % 8, i / 8, 0, ap);
    drain(c, PLATREVAMP_EV_STATUS);

    /* A frame already busy with everything else the server sent. */
    for (i = 0; i < 60; i++)
        evq_push(c, PLATREVAMP_EV_WEATHER);
    tick_entities(c);
    CHECK(evq_push(c, PLATREVAMP_EV_WARP) != NULL, "a warp still fits behind them");
    first = drain(c, PLATREVAMP_EV_ENTITY_SPAWN);
    CHECK(first < PLATREVAMP_ENTITY_NETID_CEIL, "the busy frame did not carry them all");

    total = first;
    for (i = 0; i < 4; i++) {
        tick_entities(c);
        total += drain(c, PLATREVAMP_EV_ENTITY_SPAWN);
    }
    CHECK(total == PLATREVAMP_ENTITY_NETID_CEIL, "the frames after it bring the rest");
    CHECK(c->evq_dropped == 0, "and nothing was dropped");

    evq_push(c, PLATREVAMP_EV_ENTITY_PLACE);
    evq_push(c, PLATREVAMP_EV_WARP);
    platrevamp_client_reset_entities(c);
    CHECK(drain(c, PLATREVAMP_EV_ENTITY_PLACE) == 0, "a map torn down takes its queued peers");

    close(peer);
    platrevamp_client_free(c);
}

int world_state_tests_run(void)
{
    failures = 0;
    test_warp_keeps_news();
    test_join_seats_the_block();
    test_rejoin_starts_clean();
    test_crowd_waits_its_turn();
    printf("%s\n", failures ? "world state: FAILED" : "world state: all checks passed");
    return failures;
}
