/* game.c — game server transport (compression framing) and JoinPacket. See
 * game.h. */
#include "game.h"

#include <stdlib.h>
#include <string.h>

void mmo_game_stream_init(mmo_game_stream *g)
{
    mmo_inflate_init(&g->infl);
}

void mmo_game_send(mmo_session_crypto *c,
                   u8 opcode, const u8 *body, size_t bodylen, mmo_wbuf *out)
{
    /* The client never compresses — the server installs no inbound decompressor.
     * So a game packet is just opcode||body through the session envelope. */
    mmo_session_send_app(c, opcode, body, bodylen, out);
}

size_t mmo_game_recv(mmo_session_crypto *c, mmo_game_stream *g,
                     const u8 *payload, size_t n,
                     u8 *opcode_out, u8 *body, size_t cap)
{
    u8 *plain = malloc(n ? n : 1);
    if (!plain)
        return (size_t)-1;
    size_t pn = mmo_session_recv_app(c, payload, n, plain, n);
    if (pn == (size_t)-1 || pn < 2) {
        free(plain);
        return (size_t)-1;
    }

    *opcode_out = plain[0];
    u8 flag = plain[1];
    const u8 *seg = plain + 2;
    size_t seglen = pn - 2;

    size_t out;
    if (flag == 0) {
        if (seglen > cap) { free(plain); return (size_t)-1; }
        if (seglen)
            memcpy(body, seg, seglen);
        out = seglen;
    } else if (flag == 1) {
        out = mmo_inflate_segment(&g->infl, seg, seglen, body, cap);
    } else {
        out = (size_t)-1;                   /* unknown compression flag */
    }
    free(plain);
    return out;
}

/* --- application packets ------------------------------------------------- */

void mmo_game_write_join(mmo_wbuf *body, s32 user_id,
                         const u8 *token, size_t token_len)
{
    static const u8 zero6[6]   = { 0 };
    static const u8 zero32[32] = { 0 };

    /* authData = choose(tag=U8): 0x00 NewAuthData(S32LE userId, U8-prefixed key). */
    mmo_put_u8(body, 0x00);
    mmo_put_s32le(body, user_id);
    mmo_put_bytes_u8(body, token, token_len);

    mmo_put_bytes(body, zero6, sizeof zero6);  /* mac: fixedBytes(6) */
    mmo_put_s32le(body, 0);                     /* clientRevision */
    mmo_put_s32le(body, 0);                     /* installationRevision */
    mmo_put_u8(body, 0);                        /* currentChatLanguage (S8) */
    mmo_put_s16le(body, 0);                     /* chatLanguages */
    mmo_put_s16le(body, 0);                     /* matchmakingLanguages */
    mmo_put_u8(body, 0);                        /* romMask (S8) */
    mmo_put_u8(body, 0);                        /* roms: listPrefixed(U8) = 0 */
    mmo_put_u8(body, 0);                        /* clientInfo: listPrefixed(U8) = 0 */
    mmo_put_u8(body, 0x01);                     /* platform: LINUX */
    mmo_put_u8(body, 0x00);                     /* arch: X86 (ordinal 0) */
    mmo_put_u8(body, 0x00);                     /* bitness: _32 (ordinal 0) */
    mmo_put_bytes_u8(body, NULL, 0);            /* unk1: bytesPrefixed(U8) empty */
    mmo_put_bytes(body, zero32, sizeof zero32); /* unk2: fixedBytes(32) */
}

int mmo_game_read_join_response(const u8 *body, size_t n, mmo_join_response *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    out->can_join = mmo_get_bool(&r);
    out->playtime = 0;
    out->reward_points = 0;
    out->balance = 0;
    if (r.err)
        return -1;
    if (!out->can_join)
        return 0;

    char empty[8];
    mmo_get_utf16_nt(&r, empty, sizeof empty);  /* trailing "" */
    mmo_get_u8(&r);                             /* S8 pad */
    out->playtime = mmo_get_s32le(&r);
    out->reward_points = mmo_get_s32le(&r);
    out->balance = mmo_get_s32le(&r);
    mmo_get_s32le(&r);                          /* serverDayStartSecond */
    mmo_get_s32le(&r);                          /* serverCurrentSecond */
    return r.err ? -1 : 0;
}
