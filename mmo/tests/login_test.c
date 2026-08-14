/* login_test.c — the LoginRequest encoder against the server's own fixture.
 *
 * The oracle is the 112-byte LoginRequest body the server's Kotlin codec emits
 * for user "test", password "test" (see the login-flow byte notes). This suite
 * builds that body through mmo_login_write_request, deriving the password field
 * from mmo_sha1_hex rather than a pre-baked constant, so it pins the whole
 * client path — password hash, field order, string/int encodings — to bytes the
 * server produced. The transport envelope around it is proven live against the
 * running server, not here. */
#include <stdio.h>
#include <string.h>

#include "login.h"
#include "crypto.h"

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

static size_t unhex(const char *hex, u8 *out, size_t cap)
{
    size_t n = 0;
    for (const char *p = hex; p[0] && p[1] && n < cap; p += 2) {
        unsigned byte;
        sscanf(p, "%2x", &byte);
        out[n++] = (u8)byte;
    }
    return n;
}

/* The server's LoginRequest body for user "test" / password "test". */
static const char *LOGIN_REQ_HEX =
    "740065007300740000000100006100390034006100380066006500350063006300"
    "620031003900620061003600310063003400630030003800370033006400330039"
    "00310065003900380037003900380032006600620062006400330000000065006e"
    "00000000000000000000000000";

static void test_login_request(void)
{
    printf("login request (server fixture, user/pass \"test\"):\n");

    u8 expect[256];
    size_t elen = unhex(LOGIN_REQ_HEX, expect, sizeof expect);
    CHECK(elen == 112, "fixture is 112 bytes");

    char pwhex[41];
    mmo_sha1_hex("test", 4, pwhex);

    mmo_wbuf w;
    mmo_wbuf_init(&w);
    mmo_login_write_request(&w, "test", pwhex);

    CHECK(!w.err, "encoder reported no error");
    CHECK(w.len == elen, "encoded length matches the fixture");
    CHECK(w.len == elen && memcmp(w.data, expect, elen) == 0,
          "encoded LoginRequest matches the server fixture byte for byte");
    mmo_wbuf_free(&w);
}

static void test_response_state(void)
{
    printf("login response state:\n");

    /* AUTHED body = state 0x00 then an empty UTF-16 string (00 00). */
    const u8 authed[] = { 0x00, 0x00, 0x00 };
    CHECK(mmo_login_read_response_state(authed, sizeof authed) == MMO_LOGIN_AUTHED,
          "AUTHED body decodes to state 0x00");

    /* INVALID_PASSWORD body = state 0x02, no trailer. */
    const u8 bad[] = { MMO_LOGIN_INVALID_PASSWORD };
    CHECK(mmo_login_read_response_state(bad, sizeof bad) == MMO_LOGIN_INVALID_PASSWORD,
          "INVALID_PASSWORD body decodes to state 0x02");

    CHECK(mmo_login_read_response_state(NULL, 0) == -1,
          "empty body is rejected");
}

int login_tests_run(void)
{
    failures = 0;
    test_login_request();
    test_response_state();

    if (failures)
        printf("login: %d check(s) FAILED\n", failures);
    else
        printf("login: all checks passed\n");
    return failures;
}
