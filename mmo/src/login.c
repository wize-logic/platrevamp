/* login.c — LoginRequest / LoginResponse codecs for the 2106 stream.
 *
 * Field order mirrors the server's LoginRequestPacketCodec. */
#include "login.h"

#include <stdio.h>
#include <string.h>

#include "crypto.h"

/* Read a machine id from `path` into `buf` with its trailing whitespace cut.
 * Returns its length, or 0 for an unreadable or implausibly short file. */
static size_t read_machine_id(const char *path, char *buf, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    size_t n = fread(buf, 1, cap - 1, f);
    fclose(f);
    while (n && (unsigned char)buf[n - 1] <= ' ')
        n--;
    buf[n] = '\0';
    return n >= 10 ? n : 0;
}

size_t mmo_login_hwid(u8 out[MMO_SHA256_DIGEST])
{
    char id[128];
    size_t n = read_machine_id("/etc/machine-id", id, sizeof id);
    if (!n)
        n = read_machine_id("/var/lib/dbus/machine-id", id, sizeof id);
    if (!n)
        return 0;
    mmo_sha256(id, n, out);
    return MMO_SHA256_DIGEST;
}

void mmo_login_write_request(mmo_wbuf *body,
                             const char *username,
                             const char *sha1_hex_pw)
{
    u8 hwid[MMO_SHA256_DIGEST];
    size_t hwidlen = mmo_login_hwid(hwid);

    mmo_put_utf16_nt(body, username);      /* username */
    mmo_put_bool(body, 1);                 /* manualLogin */
    mmo_put_bytes_u8(body, hwid, hwidlen); /* hwid */
    mmo_put_u8(body, 0);                   /* methodTag: 0 = PasswordLogin */
    mmo_put_utf16_nt(body, sha1_hex_pw);   /* password: SHA-1 hex string */
    mmo_put_bool(body, 0);                 /* stayLoggedIn */
    mmo_put_utf16_nt(body, "en");          /* language */
    mmo_put_s32le(body, MMO_CLIENT_REVISION);  /* clientRevision */
    mmo_put_s32le(body, MMO_CLIENT_REVISION);  /* installationRevision */
    mmo_put_u8(body, MMO_LOGIN_OS_LINUX);  /* os */
    mmo_put_bytes_u8(body, NULL, 0);       /* hardwareInfoCache (empty) */
}

int mmo_login_read_response_state(const u8 *body, size_t n)
{
    if (n < 1)
        return -1;
    return body[0];
}

int mmo_login_explain_refusal(int state, char *buf, size_t n)
{
    const char *why;

    if (!buf || n == 0)
        return -1;
    switch (state) {
    case MMO_LOGIN_INVALID_PASSWORD:
        why = "that name or password was not accepted. "
              "Ask the person running this server for an account.";
        break;
    case MMO_LOGIN_ALREADY_LOGGED_IN:
        why = "that account is already signed in.";
        break;
    case MMO_LOGIN_ACCOUNT_ISSUE:
        why = "that account cannot sign in.";
        break;
    case MMO_LOGIN_SERVER_DOWN:
        why = "the login server is not taking sign-ins.";
        break;
    case MMO_LOGIN_SYSTEM_ERROR:
        why = "the login server reported a system error.";
        break;
    case MMO_LOGIN_INVALID_SAVED_CREDENTIALS:
        why = "saved credentials were not accepted.";
        break;
    default:
        return snprintf(buf, n, "the login server refused (%d).", state);
    }
    return snprintf(buf, n, "%s", why);
}
