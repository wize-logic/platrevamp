#include "own_player.h"

#include <stdio.h>
#include <string.h>

static int failures;

/* Four steps, and the third a tick longer than the others' two. */
static int ticks(const void *of, int step)
{
    (void)of;
    return step == 2 ? 3 : 2;
}

/* The step after each tick, `!` once it has stopped. */
static void plays(const char *what, enum own_play_mode mode, int again, int speed, const char *want)
{
    const struct own_timeline line = { mode, 4, again, ticks, NULL };
    struct own_player p = { .speed = speed * OWN_TICK };
    char got[64] = { 0 };

    own_player_start(&p, &line);
    for (size_t i = 0; i < strlen(want); i++) {
        got[i] = p.playing ? '0' + p.step : '!';
        own_player_advance(&p, &line, OWN_TICK);
    }
    if (strcmp(got, want) != 0) {
        printf("  FAIL %s: wanted %s, got %s\n", what, want, got);
        failures++;
    }
}

#define CHECK(x) \
    do { \
        if (!(x)) { \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
            failures++; \
        } \
    } while (0)

/* A step of no length is passed through, first or last, and never shown. */
static int gaps(const void *of, int step)
{
    (void)of;
    return step == 0 || step == 3 ? 0 : 2;
}

static void test_no_length(void)
{
    const struct own_timeline line = { OWN_PLAY_ONCE, 4, 0, gaps, NULL };
    struct own_player p = { .speed = OWN_TICK };

    own_player_start(&p, &line);
    CHECK(p.step == 1 && p.shown == 1);
    own_player_advance(&p, &line, 2 * OWN_TICK);
    CHECK(p.step == 2 && p.shown == 2);
    own_player_advance(&p, &line, 2 * OWN_TICK);
    CHECK(p.step == 3 && p.shown == 2 && !p.playing);
}

int main(void)
{
    const struct own_timeline once = { OWN_PLAY_ONCE, 4, 0, ticks, NULL };
    const struct own_timeline loop = { OWN_PLAY_LOOP, 4, 1, ticks, NULL };
    struct own_player p = { .speed = OWN_TICK };

    plays("once", OWN_PLAY_ONCE, 0, 1, "001122233!!");
    plays("over and over", OWN_PLAY_LOOP, 0, 1, "0011222330011");
    plays("from the step it goes back to", OWN_PLAY_LOOP, 1, 1, "112223311222");
    plays("to and back", OWN_PLAY_ROUND_ONCE, 0, 1, "001122233332221100!");
    plays("to and fro", OWN_PLAY_ROUND_LOOP, 0, 1, "0011222333322211000011");
    plays("the other way", OWN_PLAY_LOOP, 0, -1, "3322211003322");
    plays("twice as fast", OWN_PLAY_LOOP, 0, 2, "012230122");

    own_player_start(&p, &once);
    CHECK(!own_player_advance(&p, &once, OWN_TICK) && p.time == OWN_TICK);
    CHECK(own_player_advance(&p, &once, 5 * OWN_TICK) && p.step == 2 && p.time == 2 * OWN_TICK);
    CHECK(own_player_advance(&p, &once, 50 * OWN_TICK) && p.step == 3 && !p.playing);
    CHECK(!own_player_advance(&p, &once, 50 * OWN_TICK));
    own_player_rewind(&p, &once);
    CHECK(p.step == 0 && p.time == 0 && !p.playing);

    /* More than once round in one go. */
    p = (struct own_player) { .speed = OWN_TICK };
    own_player_start(&p, &loop);
    own_player_advance(&p, &loop, 7 * OWN_TICK);
    CHECK(p.step == 1 && p.playing);

    test_no_length();
    printf("own_player: %s\n", failures ? "FAILED" : "all checks passed");
    return failures != 0;
}
