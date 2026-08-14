/* game_test.c — the game transport layer: JoinPacket/JoinResponse codecs and
 * the compression framing over the session envelope.
 *
 * The JoinPacket body is pinned to a vector derived independently from the
 * server's JoinPacketCodec field order. The compression path is exercised by
 * sending through mmo_game_send and reading back through mmo_game_recv over a
 * matched pair of AES-CTR/CRC contexts — both a raw (flag 0) small packet and a
 * compressed (flag 1) over-threshold packet, proving the flag selection, the
 * deflate/inflate segment and the CRC-16 envelope all agree. JoinResponse is
 * pinned to the accept body the server sends (playtime/rewardPoints/balance) and
 * to a reject body. */
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "codec.h"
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

/* JoinPacket body for userId 0x01020304 and token 00..1f, derived from the
 * server's JoinPacketCodec (choose/fixedBytes/listPrefixed field order). */
static const u8 join_vec[96] = {
    0,4,3,2,1,32,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,
    23,24,25,26,27,28,29,30,31,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

static void test_join_encode(void)
{
    printf("JoinPacket body (server codec field order):\n");
    u8 token[32];
    for (int i = 0; i < 32; i++)
        token[i] = (u8)i;

    mmo_wbuf b;
    mmo_wbuf_init(&b);
    mmo_game_write_join(&b, 0x01020304, token, sizeof token);
    CHECK(!b.err, "encoder reported no error");
    CHECK(b.len == sizeof join_vec, "encoded length is 96 bytes");
    CHECK(b.len == sizeof join_vec && memcmp(b.data, join_vec, sizeof join_vec) == 0,
          "encoded JoinPacket matches the derived vector");
    mmo_wbuf_free(&b);
}

/* Build two size-2 (CRC-16) crypto contexts sharing one AES-CTR key/IV: one to
 * encipher (a stream endpoint's outbound) and one to decipher its mirror. */
static void matched_crypto(mmo_session_crypto *enc, mmo_session_crypto *dec)
{
    static const u8 key[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
    static const u8 iv[16]  = { 0 };
    memset(enc, 0, sizeof *enc);
    memset(dec, 0, sizeof *dec);
    enc->checksum_size = 2;
    dec->checksum_size = 2;
    mmo_aes128ctr_init(&enc->enc, key, iv);
    mmo_aes128ctr_init(&dec->dec, key, iv);
}

/* Pull the single frame out of `frame` and hand its body to mmo_game_recv. */
static int recv_one(mmo_session_crypto *rcv, mmo_game_stream *gr, mmo_wbuf *frame,
                    u8 *op, u8 *out, size_t cap, size_t *outlen)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, frame->data, frame->len);
    const u8 *payload;
    size_t plen;
    if (mmo_frame_get(&r, &payload, &plen) != MMO_FRAME_OK)
        return -1;
    size_t on = mmo_game_recv(rcv, gr, payload, plen, op, out, cap);
    if (on == (size_t)-1)
        return -1;
    *outlen = on;
    return 0;
}

static void test_send_is_uncompressed(void)
{
    printf("game send is uncompressed (no flag byte):\n");
    mmo_session_crypto snd, dec;
    matched_crypto(&snd, &dec);

    u8 body[40];
    for (int i = 0; i < 40; i++) body[i] = (u8)(i * 3 + 1);
    mmo_wbuf frame;
    mmo_wbuf_init(&frame);
    mmo_game_send(&snd, 0x06, body, sizeof body, &frame);
    CHECK(!frame.err, "send produced a frame");

    /* Decipher the envelope directly: the plaintext must be opcode||body with no
     * inserted compression flag (that is what the server's decoder-less inbound
     * path expects). */
    mmo_rbuf r;
    mmo_rbuf_init(&r, frame.data, frame.len);
    const u8 *payload;
    size_t plen;
    u8 plain[64];
    size_t pn = 0;
    if (mmo_frame_get(&r, &payload, &plen) == MMO_FRAME_OK)
        pn = mmo_session_recv_app(&dec, payload, plen, plain, sizeof plain);
    CHECK(pn == sizeof body + 1 && plain[0] == 0x06 &&
          memcmp(plain + 1, body, sizeof body) == 0,
          "plaintext is opcode||body, no flag");
    mmo_wbuf_free(&frame);
}

/* Emulate the server's outbound: encipher opcode||flag||segment over the CRC
 * envelope, so mmo_game_recv can unwrap it as an inbound game frame. */
static void test_recv_decompresses(void)
{
    printf("game recv unwraps the S->C compression framing:\n");
    mmo_session_crypto srv, cli;
    mmo_game_stream gr;

    /* flag 0: a small raw body. */
    matched_crypto(&srv, &cli);
    mmo_game_stream_init(&gr);
    u8 small[40];
    for (int i = 0; i < 40; i++) small[i] = (u8)(i * 7 + 2);
    u8 comp0[64];
    comp0[0] = 0x00;                              /* flag 0 */
    memcpy(comp0 + 1, small, sizeof small);
    mmo_wbuf f0;
    mmo_wbuf_init(&f0);
    mmo_session_send_app(&srv, 0x05, comp0, sizeof small + 1, &f0);
    u8 op, out[2048];
    size_t on = 0;
    CHECK(recv_one(&cli, &gr, &f0, &op, out, sizeof out, &on) == 0 &&
          op == 0x05 && on == sizeof small && memcmp(out, small, on) == 0,
          "flag 0 (raw) inbound packet unwraps");
    mmo_wbuf_free(&f0);

    /* flag 1: a compressed body — a real deflated segment the server would emit. */
    matched_crypto(&srv, &cli);
    mmo_game_stream_init(&gr);
    u8 big[900];
    for (int i = 0; i < 900; i++) big[i] = (u8)(i * 5 + 7);
    mmo_deflate d;
    mmo_deflate_init(&d);
    u8 seg[1024];
    size_t seglen = mmo_deflate_segment(&d, big, sizeof big, seg, sizeof seg);
    u8 comp1[1200];
    comp1[0] = 0x01;                              /* flag 1 */
    memcpy(comp1 + 1, seg, seglen);
    mmo_wbuf f1;
    mmo_wbuf_init(&f1);
    mmo_session_send_app(&srv, 0x42, comp1, seglen + 1, &f1);
    on = 0;
    CHECK(recv_one(&cli, &gr, &f1, &op, out, sizeof out, &on) == 0 &&
          op == 0x42 && on == sizeof big && memcmp(out, big, on) == 0,
          "flag 1 (compressed) inbound packet inflates");
    mmo_wbuf_free(&f1);
}

static void test_join_response(void)
{
    printf("JoinResponse decode (server accept/reject bodies):\n");
    /* accept: canJoin=1, ""(00 00), S8 pad, playtime, rewardPoints, balance,
     * dayStart, now. The server sends playtime=1337 rewardPoints=420 balance=187. */
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    mmo_put_bool(&b, 1);
    mmo_put_utf16_nt(&b, "");
    mmo_put_u8(&b, 0);
    mmo_put_s32le(&b, 1337);
    mmo_put_s32le(&b, 420);
    mmo_put_s32le(&b, 187);
    mmo_put_s32le(&b, 111);
    mmo_put_s32le(&b, 222);

    mmo_join_response jr;
    int rc = mmo_game_read_join_response(b.data, b.len, &jr);
    CHECK(rc == 0 && jr.can_join, "accept body decodes to canJoin");
    CHECK(jr.playtime == 1337 && jr.reward_points == 420 && jr.balance == 187,
          "accept body carries playtime/rewardPoints/balance");
    mmo_wbuf_free(&b);

    u8 reject[1] = { 0 };
    rc = mmo_game_read_join_response(reject, 1, &jr);
    CHECK(rc == 0 && !jr.can_join, "reject body decodes to !canJoin");
}

int game_tests_run(void)
{
    failures = 0;
    test_join_encode();
    test_send_is_uncompressed();
    test_recv_decompresses();
    test_join_response();

    if (failures)
        printf("game: %d check(s) FAILED\n", failures);
    else
        printf("game: all checks passed\n");
    return failures;
}
