/* login_test.c — the LoginRequest encoder against the retail client's bytes.
 *
 * The oracle is the 144-byte LoginRequest the real 31914 client sent for user
 * "test", password "test". Only one field of it is not fixed by the format: the
 * hwid, which is a digest of the machine the client runs on. So the body is
 * pinned in two halves either side of that field, and the client's own hwid is
 * spliced between them — every other byte, including the password hash, the
 * field order and both revisions, has to match retail exactly. The transport
 * envelope around it is proven live against the running server, not here. */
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

/* The retail LoginRequest for user "test" / password "test", up to the hwid:
 * the username and manualLogin. The capture clears manualLogin where the client
 * sets it, so that one byte is the client's own value, not retail's. */
/* provenance: retail | LOGIN_REQ_HEAD_HEX — head of login/c2s/11/login_request_31914.bin, manualLogin aside */
static const char *LOGIN_REQ_HEAD_HEX = "7400650073007400000001";

/* The same capture from the method tag on: PasswordLogin(SHA-1 hex of "test"),
 * stayLoggedIn clear, language "en", both revisions 31914, os LINUX and an
 * empty hardwareInfoCache. */
/* provenance: retail | LOGIN_REQ_TAIL_HEX — tail of login/c2s/11/login_request_31914.bin from the method tag */
static const char *LOGIN_REQ_TAIL_HEX =
    "0061003900340061003800660065003500630063006200310039006200610036"
    "0031006300340063003000380037003300640033003900310065003900380037"
    "003900380032006600620062006400330000000065006e000000aa7c0000aa7c"
    "00000100";

static void test_login_request(void)
{
    printf("login request (retail capture, user/pass \"test\"):\n");

    /* expect = head || u8 hwid length || hwid || tail. */
    u8 expect[256];
    size_t elen = unhex(LOGIN_REQ_HEAD_HEX, expect, sizeof expect);
    CHECK(elen == 11, "the pinned head is the username and manualLogin");

    u8 hwid[MMO_SHA256_DIGEST];
    size_t hwidlen = mmo_login_hwid(hwid);
    CHECK(hwidlen == 0 || hwidlen == MMO_SHA256_DIGEST,
          "the hwid is a SHA-256 digest, or absent on a host with no machine id");
    expect[elen++] = (u8)hwidlen;
    memcpy(expect + elen, hwid, hwidlen);
    elen += hwidlen;
    elen += unhex(LOGIN_REQ_TAIL_HEX, expect + elen, sizeof expect - elen);
    CHECK(hwidlen == 0 || elen == 144, "the expected body is retail's 144 bytes");

    char pwhex[41];
    mmo_sha1_hex("test", 4, pwhex);

    mmo_wbuf w;
    mmo_wbuf_init(&w);
    mmo_login_write_request(&w, "test", pwhex);

    CHECK(!w.err, "encoder reported no error");
    CHECK(w.len == elen, "encoded length matches the expected body");
    CHECK(w.len == elen && memcmp(w.data, expect, elen) == 0,
          "encoded LoginRequest matches retail byte for byte around the hwid");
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
