/* game.h — the game server's transport and its JoinPacket handshake (7777).
 *
 * The game protocol reuses the session handshake and envelope (session.c): one
 * AES-128-CTR stream per direction, and — because the game server negotiates
 * checksumSize 2 — a CRC-16 frame tag rather than the login stream's HMAC. What
 * it adds is compression — but only in the S->C direction. Measured against the
 * running server: the handshake installs a CompressionEncoder on the server and a
 * CompressionDecoder on the client, and NOTHING the other way
 * (ServerSessionHandshakeHandler / ClientSessionHandshakeHandler). So the client
 * SENDS packets uncompressed — plain [opcode][body], exactly like the login
 * stream — and only its INBOUND packets carry the compression framing
 * `[opcode][flag][segment]`: flag 0 the body raw below a 256-byte threshold, flag
 * 1 a persistent raw-DEFLATE segment (deflate.c). Hence one inflater per
 * connection and no deflater; mmo_game_recv unwraps it, mmo_game_send does not
 * add it.
 *
 * The first packet after the handshake is the JoinPacket, carrying the userId
 * and session token the login server issued (handoff.c). The server verifies the
 * token and replies with a JoinResponse; a canJoin response is the transport's
 * end-to-end oracle. See JoinPacket.kt / JoinResponsePacket.kt / LoginService.kt. */
#ifndef MMO_GAME_H
#define MMO_GAME_H

#include <stddef.h>

#include "mmo.h"
#include "codec.h"
#include "session.h"
#include "deflate.h"

/* Game-protocol opcodes (GameProtocol.kt). Join is 0x01 in both directions. */
#define MMO_GAME_OP_JOIN     0x01  /* c2s */
#define MMO_GAME_OP_JOIN_RSP 0x01  /* s2c */

/* Bodies at or above this many bytes are DEFLATE-compressed (flag 1);
 * PipelineOptions.compressionThreshold default. */
#define MMO_GAME_COMPRESS_THRESHOLD 256

/* One game connection's persistent inbound compression state: the S->C inflater,
 * carrying its sliding window across packets. There is no outbound deflater —
 * the client never compresses (measured: compression is S->C only). The AES-CTR
 * and checksum state live in the session crypto passed alongside. */
typedef struct {
    mmo_inflate infl;   /* S->C */
} mmo_game_stream;

void mmo_game_stream_init(mmo_game_stream *g);

/* Frame one outbound game packet and append it to out. The client sends
 * uncompressed, so this is just the session envelope over opcode||body
 * (AES-CTR + CRC-16 + length frame) — no compression flag. Sets out->err on an
 * internal failure. */
void mmo_game_send(mmo_session_crypto *c,
                   u8 opcode, const u8 *body, size_t bodylen, mmo_wbuf *out);

/* Open one inbound game frame. payload/n is a frame body from mmo_frame_get
 * (ciphertext followed by its CRC tag). Verifies and deciphers through the
 * session envelope, then strips opcode+flag and inflates a compressed segment.
 * Writes the opcode to *opcode_out and the decoded body to body (capacity cap);
 * returns the body length, or (size_t)-1 on a checksum/decrypt/inflate failure
 * or an overflow. */
size_t mmo_game_recv(mmo_session_crypto *c, mmo_game_stream *g,
                     const u8 *payload, size_t n,
                     u8 *opcode_out, u8 *body, size_t cap);

/* --- application packets ------------------------------------------------- */

/* Write a minimal JoinPacket body (no opcode): NewAuthData(userId, token) plus
 * the fields the server's codec parses but its join handler ignores — zeroed
 * mac/revisions/languages/romMask, no roms, no clientInfo, platform LINUX,
 * arch/bitness at their first enum value, an empty unk1 and a 32-byte unk2.
 * Only the auth data is checked server-side (LoginService.onJoinGame). */
void mmo_game_write_join(mmo_wbuf *body, s32 user_id,
                         const u8 *token, size_t token_len);

/* The JoinResponse fields the client acts on. */
typedef struct {
    int can_join;
    s32 playtime;
    s32 reward_points;
    s32 balance;
} mmo_join_response;

/* Parse a JoinResponse body (opcode already stripped). Returns 0 on success; on
 * canJoin=false only can_join is set. Returns -1 on a malformed body. */
int mmo_game_read_join_response(const u8 *body, size_t n, mmo_join_response *out);

#endif /* MMO_GAME_H */
