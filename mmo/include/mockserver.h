/* mockserver.h — a hermetic, pinned-key stand-in for a platrevamp server.
 *
 * The real oracle for this client is a live platrevamp server on 2106/7777. That
 * oracle is authoritative but heavy: it needs a JVM, a Postgres container, dev
 * accounts and a network that does not flake. A great many things a test wants
 * to pin — that the handshake completes, that an app frame round-trips through
 * the encrypted envelope, that the FSM reaches a given state on a given reply —
 * do not need any of that. They need a peer that answers the server side of the
 * protocol deterministically.
 *
 * This is that peer. It speaks the SERVER role of the session handshake using a
 * FIXED test keypair (mock_keys.gen.h, minted by tools/gen_mock_keys.py): it
 * hands out a constant ServerHello (its ephemeral point plus a frozen ECDSA
 * signature over that point under a test root), runs ECDH against the client's
 * ClientReady point, and derives the mirror-role session crypto. From there it
 * answers a small scripted table of application requests: "when you decrypt an
 * inbound frame whose opcode is X, encrypt this reply and hand it back."
 *
 * It signs under a TEST root, not the real server's — we do not have the real
 * private key, and would not fake one into the shipped client's pinned root. A
 * client trusts this mock only by pointing its mmo_session.root_pub at
 * mmo_mock_root_pub (the override that defaults to the pinned production key).
 * Everything here is test/tool infrastructure; nothing in the product path
 * calls it, and no real session key ever comes from these throwaway keys. */
#ifndef MMO_MOCKSERVER_H
#define MMO_MOCKSERVER_H

#include <stddef.h>

#include "mmo.h"
#include "codec.h"
#include "session.h"

/* The test root public point (65-byte uncompressed) the mock signs its
 * ServerHello under. A client that sets mmo_session.root_pub to this trusts the
 * mock; anyone else keeps the pinned mmo_root_pubkey and rejects the mock's
 * ServerHello (as it should). */
extern const u8 *const mmo_mock_root_pub;

/* One scripted reply: on an inbound application frame carrying `req_opcode`, the
 * mock enciphers (`resp_opcode` || body[0..body_len]) back through its S->C
 * stream. Bodies are small and copied in, so the table owns its bytes. */
#define MMO_MOCK_MAX_REPLIES  8
#define MMO_MOCK_MAX_BODY     256

typedef struct {
    u8     req_opcode;
    u8     resp_opcode;
    u8     body[MMO_MOCK_MAX_BODY];
    size_t body_len;
    int    used;
} mmo_mock_reply;

typedef struct {
    mmo_session_crypto crypto;                 /* server role, valid once ready */
    int                established;            /* ClientReady consumed */
    u8                 checksum_size;          /* profile the ServerHello names */
    mmo_mock_reply     replies[MMO_MOCK_MAX_REPLIES];
    size_t             nreplies;
} mmo_mock_server;

/* The one ClientHello timestamp the mock can answer, and the profiles it can
 * offer. A ServerHello's signature covers the checksum size and the client's
 * hello timestamp as well as the point, so the mock cannot make one up: it
 * carries a table of signatures minted by openssl at generation time. A test
 * therefore starts its client with mmo_session_start_seeded and this timestamp.
 * The 2 in the table is deliberately under the client's keyed minimum — it is
 * how a correctly signed ServerHello that still has to be refused is driven. */
#define MMO_MOCK_HELLO_TS  ((s64)1700000000000LL)

/* Initialise the mock for a session using the given checksum profile (2, 4, 8,
 * 16 or 32; 16 is the login profile the servers deploy). A profile the fixture
 * was not minted for is not refused here — mmo_mock_server_hello is where it
 * fails, since that is where the missing signature is looked for. Clears any
 * scripted replies. */
void mmo_mock_server_init(mmo_mock_server *m, u8 checksum_size);

/* Append the framed (plaintext) ServerHello to `out`, answering a ClientHello
 * that carried `client_timestamp`. Constant for a given checksum profile: the
 * mock's fixed ephemeral point, the pinned signature over (point, size,
 * timestamp), and the profile byte. Call after init, before the client's
 * ClientReady. Returns 0, or -1 having written nothing if the timestamp is not
 * MMO_MOCK_HELLO_TS or the profile is not one the fixture was minted for. */
int mmo_mock_server_hello(mmo_mock_server *m, mmo_wbuf *out, s64 client_timestamp);

/* Consume the client's ClientReady frame body (opcode included, as
 * mmo_frame_get yields it): extract the client ephemeral point, run ECDH against
 * the mock's fixed private key, and derive the server-role session crypto.
 * Returns 0 and marks the session established, or -1 on a malformed ClientReady
 * or a bad peer point (nothing is derived and the session stays unestablished). */
int mmo_mock_server_on_client_ready(mmo_mock_server *m,
                                    const void *body, size_t n);

/* Register a scripted reply. Returns 0, or -1 if the table is full or the body
 * is too long. The last registration for a given req_opcode wins. */
int mmo_mock_server_reply(mmo_mock_server *m, u8 req_opcode, u8 resp_opcode,
                          const u8 *body, size_t body_len);

/* Feed one inbound application frame body (the ciphertext+tag mmo_frame_get
 * yields). The mock deciphers and checksum-verifies it under the C->S stream; if
 * its opcode matches a scripted reply, the enciphered reply frame is appended to
 * `out`. Returns the decrypted request opcode (>=0), or -1 if the session is not
 * established, the frame fails its checksum, or the plaintext is empty. A frame
 * with no scripted match still returns its opcode (and advances the streams) but
 * appends nothing — the mock simply has no answer for it. */
int mmo_mock_server_on_app(mmo_mock_server *m, const void *body, size_t n,
                           mmo_wbuf *out);

#endif /* MMO_MOCKSERVER_H */
