/* login.c — LoginRequest / LoginResponse codecs for the 2106 stream.
 *
 * Field order mirrors the server's LoginRequestPacketCodec; the shape is pinned
 * to the server's own 112-byte fixture in mmo/tests/login_test.c. */
#include "login.h"

void mmo_login_write_request(mmo_wbuf *body,
                             const char *username,
                             const char *sha1_hex_pw)
{
    mmo_put_utf16_nt(body, username);      /* username */
    mmo_put_bool(body, 1);                 /* manualLogin */
    mmo_put_bytes_u8(body, NULL, 0);       /* hwid (empty) */
    mmo_put_u8(body, 0);                   /* methodTag: 0 = PasswordLogin */
    mmo_put_utf16_nt(body, sha1_hex_pw);   /* password: SHA-1 hex string */
    mmo_put_bool(body, 0);                 /* stayLoggedIn */
    mmo_put_utf16_nt(body, "en");          /* language */
    mmo_put_s32le(body, 0);                /* clientRevision */
    mmo_put_s32le(body, 0);                /* installationRevision */
    mmo_put_u8(body, 0);                   /* os */
    mmo_put_bytes_u8(body, NULL, 0);       /* hardwareInfoCache (empty) */
}

int mmo_login_read_response_state(const u8 *body, size_t n)
{
    if (n < 1)
        return -1;
    return body[0];
}
