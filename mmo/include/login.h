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

/* Application opcodes on the login protocol (LoginProtocol). */
#define MMO_LOGIN_OP_REQUEST  0x11
#define MMO_LOGIN_OP_RESPONSE 0x01

/* LoginState ids the client acts on; the full table lives server-side. */
#define MMO_LOGIN_AUTHED           0x00
#define MMO_LOGIN_INVALID_PASSWORD 0x02

/* Write the LoginRequest body (no opcode) for a password login into `body`:
 * the username, manualLogin=true, an empty hwid, PasswordLogin(sha1_hex_pw,
 * stayLoggedIn=false), language "en", client/installation revisions 0, os 0,
 * and an empty hardwareInfoCache. `username` and `sha1_hex_pw` are ASCII. The
 * server ignores every field but username and the password, so the rest are the
 * zeros/empties its own tests send. */
void mmo_login_write_request(mmo_wbuf *body,
                             const char *username,
                             const char *sha1_hex_pw);

/* Read the state byte of a LoginResponse body (opcode already stripped).
 * Returns the LoginState id, or -1 if the body is empty. */
int mmo_login_read_response_state(const u8 *body, size_t n);

#endif /* MMO_LOGIN_H */
