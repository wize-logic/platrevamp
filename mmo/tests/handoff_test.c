/* handoff_test.c — the login-stream game-server handoff codecs.
 *
 * The parse vectors are built from the server's GameServerListPacketCodec and
 * GameServerNodesPacketCodec field order (an independent construction, not the
 * codec under test), covering the one-joinable-server list, an AUTHED
 * GameServerNodes carrying the userId/token/port a JoinPacket needs, and a
 * non-AUTHED reply that stops at the state byte. */
#include <stdio.h>
#include <string.h>

#include "handoff.h"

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

static void test_join_request(void)
{
    printf("JoinGameServer request body:\n");
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    mmo_handoff_write_join(&b, 0x07);
    CHECK(!b.err && b.len == 1 && b.data[0] == 0x07,
          "JoinGameServer is a single game-server-id byte");
    mmo_wbuf_free(&b);

    mmo_wbuf e;
    mmo_wbuf_init(&e);
    mmo_handoff_write_reqlist(&e);
    CHECK(!e.err && e.len == 0, "RequestGameServerList body is empty");
    mmo_wbuf_free(&e);
}

static void test_serverlist(void)
{
    printf("GameServerList decode (first joinable server):\n");
    /* count=1, leading id, then one server: id=0, name "PlatRevamp", players,
     * joinable=1. Mirrors GameServerListPacketCodec. */
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    mmo_put_u8(&b, 1);          /* count */
    mmo_put_u8(&b, 0);          /* leading first-id */
    mmo_put_u8(&b, 0);          /* server id */
    mmo_put_utf16_nt(&b, "PlatRevamp");
    mmo_put_u16le(&b, 0);       /* currentPlayers */
    mmo_put_u16le(&b, 1);       /* maxPlayers */
    mmo_put_bool(&b, 1);        /* joinable */

    mmo_gameserver gs;
    int rc = mmo_handoff_read_serverlist(b.data, b.len, &gs);
    CHECK(rc == 0 && gs.found && gs.id == 0, "found the joinable server id 0");
    CHECK(strcmp(gs.name, "PlatRevamp") == 0, "decoded the server name");
    mmo_wbuf_free(&b);

    /* Empty list: count 0 then two trailing zero bytes. */
    mmo_wbuf e;
    mmo_wbuf_init(&e);
    mmo_put_u8(&e, 0);
    mmo_put_u8(&e, 0);
    mmo_put_u8(&e, 0);
    rc = mmo_handoff_read_serverlist(e.data, e.len, &gs);
    CHECK(rc == 0 && !gs.found, "empty list reports no joinable server");
    mmo_wbuf_free(&e);
}

static void test_nodes(void)
{
    printf("GameServerNodes decode (AUTHED ticket):\n");
    u8 token[32];
    for (int i = 0; i < 32; i++)
        token[i] = (u8)(0x40 + i);

    mmo_wbuf b;
    mmo_wbuf_init(&b);
    mmo_put_u8(&b, 0x00);            /* loginState AUTHED */
    mmo_put_s32le(&b, 4242);         /* userId */
    mmo_put_bytes_u8(&b, token, 32); /* sessionToken */
    mmo_put_u8(&b, 0);               /* gameServerId */
    u8 addr[4] = { 127, 0, 0, 1 };
    mmo_put_bytes_u8(&b, addr, 4);   /* localAddress */
    mmo_put_utf16_nt(&b, "localhost");
    mmo_put_s32le(&b, 7777);         /* port */
    /* (node list would follow; the decoder does not need it) */

    mmo_gs_nodes nodes;
    int rc = mmo_handoff_read_nodes(b.data, b.len, &nodes);
    CHECK(rc == 0 && nodes.login_state == 0x00, "AUTHED state parsed");
    CHECK(nodes.user_id == 4242, "decoded the userId");
    CHECK(nodes.token_len == 32 && memcmp(nodes.token, token, 32) == 0,
          "decoded the 32-byte session token");
    CHECK(nodes.port == 7777, "decoded the game server port 7777");
    mmo_wbuf_free(&b);

    /* A non-AUTHED reply (NO_GS_AVAILABLE = 0x06) stops at the state byte. */
    u8 no_gs[1] = { 0x06 };
    rc = mmo_handoff_read_nodes(no_gs, 1, &nodes);
    CHECK(rc == 0 && nodes.login_state == 0x06 && nodes.token_len == 0,
          "non-AUTHED reply reports only the state");
}

/* provenance: provisional | handoff_tests_run — built from the server's handoff codecs */
int handoff_tests_run(void)
{
    failures = 0;
    test_join_request();
    test_serverlist();
    test_nodes();

    if (failures)
        printf("handoff: %d check(s) FAILED\n", failures);
    else
        printf("handoff: all checks passed\n");
    return failures;
}
