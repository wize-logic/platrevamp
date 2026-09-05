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
/* s2c, and it arrives before the response it belongs to: the remember me
 * token, as a base64 string beside the display name. */
#define MMO_LOGIN_OP_CREDENTIALS 0x07

/* The token is written with a one-byte length, so this is the ceiling the
 * wire imposes rather than one we chose. */
#define MMO_LOGIN_TOKEN_MAX 255

/* LoginState ids the client acts on; the full table lives server-side. */
#define MMO_LOGIN_AUTHED                      0x00
#define MMO_LOGIN_SYSTEM_ERROR                0x01
#define MMO_LOGIN_INVALID_PASSWORD            0x02
#define MMO_LOGIN_ALREADY_LOGGED_IN           0x07
#define MMO_LOGIN_SERVER_DOWN                 0x08
#define MMO_LOGIN_ACCOUNT_ISSUE               0x09
#define MMO_LOGIN_INVALID_SAVED_CREDENTIALS   0x1e
#define MMO_LOGIN_CLIENT_OUT_OF_DATE          0x22

/* The protocol revision this client speaks, sent as the client revision and as
 * the installation revision of a tree that does not say what it is. 31914 is
 * the revision of the client the wire format here is taken from.
 * origin: retail | MMO_CLIENT_REVISION — the retail client's own build revision */
#define MMO_CLIENT_REVISION 31914

/* What the installation revision says, which is what a login server compares
 * against its update floor: the number the front door read out of the
 * install's revision.txt, or MMO_CLIENT_REVISION where there is no such tree
 * to read (a build directory, a client driven from a checkout).
 *
 * The retail client fills the same field from the same file and keeps the
 * compiled-in revision where the file reads LOWER, because both numbers are in
 * its one revision series. Ours are not: the compiled-in one is the wire
 * format's provenance and the installed one is a commit count, so "lower" is
 * where every real answer lives and the rule here is "present at all". */
int mmo_login_installation_revision(void);

/* Platform ids carried by the LoginRequest's `os` byte:
 * WINDOWS 0, LINUX 1, MAC 2, IOS 3, ANDROID 4, UNKNOWN 0xFF. The one this
 * build sends is the host it was compiled for, which is what the server's own
 * Platform enum is numbered for. */
#define MMO_LOGIN_OS_WINDOWS 0
#define MMO_LOGIN_OS_LINUX   1
#define MMO_LOGIN_OS_MACOS   2

/* SHA-256 of this machine's id, the value the `hwid` field carries. The id is
 * whatever this host calls one -- /etc/machine-id (or dbus's copy) on Linux,
 * the installer's MachineGuid on Windows -- and must be at least 10
 * characters. Writes MMO_SHA256_DIGEST bytes
 * and returns its length, or 0 (leaving `out` untouched) where no machine id is
 * readable — the caller then sends an empty hwid. */
size_t mmo_login_hwid(u8 out[MMO_SHA256_DIGEST]);

/* Write the LoginRequest body (no opcode) for a password login into `body`:
 * the username, manualLogin=true, this machine's hwid,
 * PasswordLogin(sha1_hex_pw, stayLoggedIn), language "en", the client and
 * installation revisions, the os byte and an empty hardwareInfoCache.
 * `username` and `sha1_hex_pw` are ASCII. With `stay_logged_in` the server
 * answers with a credentials packet before the response. */
void mmo_login_write_request(mmo_wbuf *body,
                             const char *username,
                             const char *sha1_hex_pw,
                             int stay_logged_in);

/*
 * The same request with a remember me token in place of the password, which is
 * what a second session sends. The server checks it against the account's
 * token epoch, so one raised epoch ends every saved session at once, and
 * answers INVALID_SAVED_CREDENTIALS for a token it will not take. It issues a
 * fresh one on every accepted token, so a player who keeps playing never types
 * a password again and a stolen token still ages out.
 */
void mmo_login_write_token_request(mmo_wbuf *body,
                                   const char *username,
                                   const u8 *token, size_t tokenlen);

/*
 * Read a SentCredentials body (opcode already stripped) and decode the token
 * out of it. Returns its length in bytes, or 0 when the packet carries no
 * usable token, which is not an error: the server sends the same packet with
 * an empty key to say it has nothing to give.
 */
size_t mmo_login_read_credentials(const u8 *body, size_t n,
                                  u8 *out, size_t cap);

/* Where the token is kept between sessions, and who it belongs to, is
 * token.h -- both halves of the client link that, this protocol half is only
 * what crosses the wire. */

/* Read the state byte of a LoginResponse body (opcode already stripped).
 * Returns the LoginState id, or -1 if the body is empty. */
int mmo_login_read_response_state(const u8 *body, size_t n);

/* Write the sentence a player is told when LoginResponse is not AUTHED.
 * Returns the number of characters written (not counting the NUL), or -1 if
 * `buf` is unusable. The server sends INVALID_PASSWORD for both a missing
 * account and a wrong password; that sentence covers both and says how an
 * account is made, because that is the case a new person hits. */
int mmo_login_explain_refusal(int state, char *buf, size_t n);

#endif /* MMO_LOGIN_H */
