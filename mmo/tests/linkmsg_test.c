/* linkmsg_test.c -- the check a duel's inbound messages pass before the engine
 * sees one. The oracles are the engine's own layouts: BattleMessageInfo and
 * CommandClearMsg (include/battle/message_defs.h) and enum BattleCommand. */
#include <stdio.h>
#include <string.h>

#include "linkmsg.h"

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

/* A message with `size` in its header and `body` really behind it. */
static int ok(int to, int battler, int size, int body, int b0, int b1, int from)
{
    u8 m[600];

    memset(m, 0, sizeof m);
    m[0] = (u8)to;
    m[1] = (u8)battler;
    m[2] = (u8)size;
    m[3] = (u8)(size >> 8);
    m[4] = (u8)b0;
    m[5] = (u8)b1;
    return mmo_link_message_ok(m, MMO_LINK_MSG_HEADER + body, from);
}

int linkmsg_tests_run(void)
{
    u8 zero[4] = { 0 };

    failures = 0;
    printf("a duel's messages are checked before the engine reads them:\n");

    CHECK(ok(MMO_LINK_TO_CLIENT, 1, 40, 40, 4, 0, 0), "the computing side's command passes");
    CHECK(ok(MMO_LINK_TO_CLIENT, 0, 1, 1, 66, 0, 0), "the last command in the table passes");
    CHECK(ok(MMO_LINK_TO_CLIENT, 0, 255, 255, 20, 0, 0), "the widest body the engine sends passes");
    CHECK(ok(MMO_LINK_TO_SERVER, 1, 4, 4, 1, 0, 1), "the presenting side's answer passes");
    CHECK(ok(MMO_LINK_TO_QUEUE, 0, 2, 2, 20, 1, 1), "a finished command passes");

    CHECK(!ok(MMO_LINK_TO_CLIENT, 0, 1, 1, 67, 0, 0), "a command past the table is refused");
    CHECK(!ok(MMO_LINK_TO_CLIENT, 0, 4, 4, 20, 0, 1), "a command from the side that only presents is refused");
    CHECK(!ok(MMO_LINK_TO_CLIENT, 2, 4, 4, 20, 0, 0), "a battler a duel has not got is refused");
    CHECK(!ok(MMO_LINK_TO_SERVER, 255, 4, 4, 1, 0, 1), "a battler past the answer buffers is refused");
    CHECK(!ok(MMO_LINK_TO_SERVER, 1, 0xFFFF, 4, 1, 0, 1), "a size past the bytes that came is refused");
    CHECK(!ok(MMO_LINK_TO_SERVER, 1, 2, 4, 1, 0, 1), "a size short of the bytes that came is refused");
    CHECK(!ok(MMO_LINK_TO_SERVER, 1, 300, 300, 1, 0, 1), "a body past the engine's buffer is refused");
    CHECK(!ok(MMO_LINK_TO_QUEUE, 0, 2, 2, 20, 9, 1), "a net id nobody has is refused");
    CHECK(!ok(MMO_LINK_TO_QUEUE, 0, 2, 2, 20, 0, 1), "one side finishing the other's command is refused");
    CHECK(!ok(MMO_LINK_TO_QUEUE, 0, 1, 1, 20, 1, 1), "half a finished-command message is refused");
    CHECK(!ok(3, 0, 4, 4, 1, 0, 0), "a recipient the engine has not got is refused");
    CHECK(!mmo_link_message_ok(zero, 3, 0), "less than a header is refused");
    CHECK(!mmo_link_message_ok(zero, 4, 0), "a header with no body is refused");

    printf("%s\n", failures ? "linkmsg: FAILED" : "linkmsg: all checks passed");
    return failures;
}
