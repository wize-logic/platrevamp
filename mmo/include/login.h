/* login.h — the login server's application packets (2106 stream).
 *
 * These sit above the transport envelope: the session layer enciphers and tags
 * the (opcode || body) this module produces and parses. The minimal flow to
 * reach an authenticated, held session is one round trip:
 *
 *   C->S  0x11 LoginRequest   (PasswordLogin, unsalted SHA-1-hex password)
 *   S->C  0x01 LoginResponse   (state == AUTHED signals success)
 *
 * The server holds the TCP session open after AUTHED with no keepalive of its
 * own on the login stream; the client simply keeps the connection idle. */
#ifndef MMO_LOGIN_H
#define MMO_LOGIN_H

#include <stddef.h>

#include "mmo.h"
#include "codec.h"
#include "crypto.h"

/* Application opcodes on the login protocol (LoginProtocol). */
#define MMO_LOGIN_OP_REQUEST  0x11
#define MMO_LOGIN_OP_RESPONSE 0x01

/* LoginState ids the client acts on; the full table lives server-side. */
#define MMO_LOGIN_AUTHED           0x00
#define MMO_LOGIN_INVALID_PASSWORD 0x02

/* The protocol revision this client speaks, sent as both the client and the
 * installation revision. 31914 is the revision of the client the wire format
 * here is taken from. */
#define MMO_CLIENT_REVISION 31914

/* Platform ids carried by the LoginRequest's `os` byte:
 * WINDOWS 0, LINUX 1, MAC 2, IOS 3, ANDROID 4, UNKNOWN 0xFF. */
#define MMO_LOGIN_OS_LINUX 1

/* SHA-256 of this machine's id, the value the `hwid` field carries. The id is
 * read from /etc/machine-id, or /var/lib/dbus/machine-id where the first is
 * absent, and must be at least 10 characters. Writes MMO_SHA256_DIGEST bytes
 * and returns its length, or 0 (leaving `out` untouched) where no machine id is
 * readable — the caller then sends an empty hwid. */
size_t mmo_login_hwid(u8 out[MMO_SHA256_DIGEST]);

/* Write the LoginRequest body (no opcode) for a password login into `body`:
 * the username, manualLogin=true, this machine's hwid,
 * PasswordLogin(sha1_hex_pw, stayLoggedIn=false), language "en", the client and
 * installation revisions, the os byte and an empty hardwareInfoCache.
 * `username` and `sha1_hex_pw` are ASCII. */
void mmo_login_write_request(mmo_wbuf *body,
                             const char *username,
                             const char *sha1_hex_pw);

/* Read the state byte of a LoginResponse body (opcode already stripped).
 * Returns the LoginState id, or -1 if the body is empty. */
int mmo_login_read_response_state(const u8 *body, size_t n);

#endif /* MMO_LOGIN_H */
