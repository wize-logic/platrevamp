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

static void test_select_character_encode(void)
{
    printf("SelectCharacter body (id then hash, both S64LE):\n");
    /* Server codec: field(S64LE characterId), field(S64LE characterIdHash). */
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    mmo_game_write_select_character(&b, 0x0102030405060708LL, 0);
    static const u8 want[16] = {
        0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, /* id, little-endian */
        0, 0, 0, 0, 0, 0, 0, 0,                         /* hash 0 (server ignores it) */
    };
    CHECK(!b.err && b.len == sizeof want && memcmp(b.data, want, sizeof want) == 0,
          "encoded SelectCharacter matches id||hash S64LE");
    mmo_wbuf_free(&b);
}

static void test_first_character_id(void)
{
    printf("CharactersList first-character id extraction:\n");
    /* A U8 count then each entry's CharacterInfo, whose leading field is the
     * S64LE id. Only the count and first id are needed to drive selection. */
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    mmo_put_u8(&b, 2);                              /* two characters */
    mmo_put_s64le(&b, 2305368665433149440LL);       /* first id */
    mmo_put_bytes(&b, (const u8 *)"\x00\x00", 2);   /* start of its name — ignored */
    s64 id = 0;
    int count = mmo_game_read_first_character_id(b.data, b.len, &id);
    CHECK(count == 2 && id == 2305368665433149440LL,
          "count and first id are read from a populated list");
    mmo_wbuf_free(&b);

    u8 empty = 0;                                  /* count 0: nothing to select */
    id = -1;
    count = mmo_game_read_first_character_id(&empty, 1, &id);
    CHECK(count == 0, "an empty list reports count 0");

    count = mmo_game_read_first_character_id(&empty, 0, &id);
    CHECK(count == -1, "a truncated body is rejected");
}

/* MovementPacket body, pinned to the server's own MovementPacketCodec vector
 * (GameCodecRoundtripTest): MovementPacket(x=100, y=250, UP, running=true)
 * encodes to 64 00 FA 00 81. The engine facing that maps to server UP is NORTH,
 * so feeding NORTH through mmo_game_dir_from_ds must reproduce that byte. */
static void test_movement_encode(void)
{
    printf("MovementPacket body (server MovementPacketCodec vector):\n");

    CHECK(mmo_game_dir_from_ds(0) == 1, "NORTH maps to server UP");
    CHECK(mmo_game_dir_from_ds(1) == 0, "SOUTH maps to server DOWN");
    CHECK(mmo_game_dir_from_ds(2) == 2, "WEST maps to server LEFT");
    CHECK(mmo_game_dir_from_ds(3) == 3, "EAST maps to server RIGHT");
    CHECK(mmo_game_dir_from_ds(99) == 0, "an out-of-range facing falls back to DOWN");

    static const u8 up_run[5] = { 0x64, 0x00, 0xFA, 0x00, 0x81 };
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    mmo_game_write_movement(&b, 100, 250, mmo_game_dir_from_ds(0), 1);
    CHECK(!b.err, "encoder reported no error");
    CHECK(b.len == sizeof up_run, "encoded length is 5 bytes");
    CHECK(b.len == sizeof up_run && memcmp(b.data, up_run, sizeof up_run) == 0,
          "NORTH+running matches the server's UP+running vector");
    mmo_wbuf_free(&b);

    /* A plain walk south clears the running bit; state = DOWN(0). */
    static const u8 down_walk[5] = { 0x64, 0x00, 0xFA, 0x00, 0x00 };
    mmo_wbuf_init(&b);
    mmo_game_write_movement(&b, 100, 250, mmo_game_dir_from_ds(1), 0);
    CHECK(b.len == sizeof down_walk && memcmp(b.data, down_walk, sizeof down_walk) == 0,
          "SOUTH walking clears the running bit and packs DOWN");
    mmo_wbuf_free(&b);

    /* Negative from-tile coordinates are S16LE two's complement. */
    static const u8 neg[5] = { 0xFF, 0xFF, 0x00, 0x00, 0x03 };
    mmo_wbuf_init(&b);
    mmo_game_write_movement(&b, -1, 0, mmo_game_dir_from_ds(3), 0);
    CHECK(b.len == sizeof neg && memcmp(b.data, neg, sizeof neg) == 0,
          "a negative x packs as S16LE and EAST maps to RIGHT");
    mmo_wbuf_free(&b);
}

/* The inbound presence stream (LoadEntity / GbaEntityMove / EntityMove /
 * EntityFaceTurn / EntityLeave / EntityDespawn), decoded from bodies laid out
 * field-for-field against the server's codecs (LoadEntityPacketCodec et al.), and
 * the server-Direction -> engine-DIR_* mapping that every one of them feeds
 * through. The oracle is the Kotlin codec field order; the vectors are built by
 * hand from it. */
static void test_presence_decode(void)
{
    /* LoadEntity, full LoadEntityPacketCodec: S64 id, reserved, SkinSet(regionU8,
     * maskU16, per-bit U16), UTF-16LE name, region/bank/map U8, x/y S16, z U8,
     * facing U8, transportation U8, nameplateType U8, flags U8, [conditional
     * trailer], [followerDexId S16 when flags&0x04]. Here mask 0 (no skin words),
     * name "Ash", flags 0 (no follower). */
    static const u8 load1[] = {
        0x42,0x00,0x00,0x00,0x01,0x00,0x00,0x00, /* id = 0x100000042 -> low32 66 */
        0x00,                                     /* reserved */
        0x03, 0x00,0x00,                          /* skin: region 3, mask 0 */
        0x41,0x00, 0x73,0x00, 0x68,0x00, 0x00,0x00, /* name "Ash" */
        0x01, 0x03, 0x05,                         /* region 1, bank 3, map 5 */
        0x64,0x00,                                /* x = 100 */
        0xFA,0x00,                                /* y = 250 */
        0x07,                                     /* z = 7 */
        0x01,                                     /* facing = UP */
        0x00,                                     /* transportation = 0 */
        0x00,                                     /* nameplateType = 0 */
        0x00,                                     /* flags = 0 (no follower) */
    };
    mmo_load_entity le;
    CHECK(mmo_game_read_load_entity(load1, sizeof load1, &le) == 0, "LoadEntity decodes");
    CHECK(le.entity_id == 66, "LoadEntity id is the low 32 bits");
    CHECK(strcmp(le.name, "Ash") == 0, "LoadEntity name is the UTF-16 string");
    CHECK(le.region_id == 1 && le.bank_id == 3 && le.map_id == 5, "LoadEntity region/bank/map");
    CHECK(le.x == 100 && le.y == 250 && le.z == 7, "LoadEntity tile x/y/z");
    CHECK(le.facing == 1, "LoadEntity facing is the raw server ordinal (UP)");
    CHECK(le.skin_region == 3 && le.skin_count == 0, "LoadEntity skin region/count (empty skin)");
    CHECK(le.transportation == 0 && le.nameplate_type == 0, "LoadEntity mount/nameplate defaults");
    CHECK(!le.has_follower && le.follower_dex == 0, "LoadEntity no follower");

    /* LoadEntity with a set skin bit (one U16 skin word), an empty name, a nonzero
     * mount and nameplate, and a follower (flags 0x04) so the trailing dex is read.
     * Pins that the skin decode consumes exactly region+mask+one word and that the
     * trailer lands the follower id. */
    static const u8 load2[] = {
        0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* id 7 */
        0x00,                                     /* reserved */
        0x00, 0x01,0x00, 0xAA,0xBB,               /* skin: region 0, mask 0x0001, word */
        0x00,0x00,                                /* name "" */
        0x02, 0x04, 0x06,                         /* region 2, bank 4, map 6 */
        0xFF,0xFF,                                /* x = -1 */
        0x2C,0x01,                                /* y = 300 */
        0x00,                                     /* z = 0 */
        0x03,                                     /* facing = RIGHT */
        0x05,                                     /* transportation = 5 */
        0x02,                                     /* nameplateType = 2 */
        0x04,                                     /* flags = 0x04 (follower) */
        0x97,0x00,                                /* followerDexId = 151 */
    };
    CHECK(mmo_game_read_load_entity(load2, sizeof load2, &le) == 0, "LoadEntity with a skin word decodes");
    CHECK(le.entity_id == 7 && le.name[0] == '\0', "the skin decode lands on the right fields");
    CHECK(le.x == -1 && le.y == 300 && le.facing == 3, "LoadEntity after a skin word: x/y/facing");
    CHECK(le.skin_region == 0 && le.skin_count == 1, "LoadEntity skin region/count (one slot)");
    CHECK(le.transportation == 5 && le.nameplate_type == 2, "LoadEntity mount/nameplate");
    CHECK(le.has_follower && le.follower_dex == 151, "LoadEntity follower dex from the trailer");

    /* A flags byte with every conditional bit set (0x1F): the parser must consume
     * the 0x01/0x02/0x08/0x10 padding fields and still land the follower id and a
     * clean end. */
    static const u8 load3[] = {
        0x09,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* id 9 */
        0x00,                                     /* reserved */
        0x00, 0x00,0x00,                          /* skin: region 0, mask 0 */
        0x00,0x00,                                /* name "" */
        0x00, 0x00, 0x00,                         /* region/bank/map 0 */
        0x00,0x00, 0x00,0x00, 0x00,               /* x 0, y 0, z 0 */
        0x00,                                     /* facing DOWN */
        0x00, 0x00,                               /* transportation, nameplate */
        0x1F,                                     /* flags: 0x01|0x02|0x04|0x08|0x10 */
        0x11,                                     /* 0x01: S8 pad */
        0x22, 0x33,0x44,                          /* 0x02: S8 + U16 pad */
        0x01,0x00,                                /* 0x04: followerDexId = 1 */
        0x55,                                     /* 0x08: S8 pad */
        0x00,0x00,0x00,0x00, 0x00,0x00,           /* 0x10: S32 + UTF-16 "" */
    };
    CHECK(mmo_game_read_load_entity(load3, sizeof load3, &le) == 0, "LoadEntity full flags trailer decodes");
    CHECK(le.has_follower && le.follower_dex == 1, "the follower id survives the padded trailer");

    /* A truncated LoadEntity is rejected, not silently half-read. */
    CHECK(mmo_game_read_load_entity(load1, 6, &le) == -1, "a short LoadEntity is rejected");

    /* GbaEntityMove: S64 id, bank U8, map U8, x U8, y U8, mode U8, dir U8. */
    static const u8 gba[] = {
        0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x03, 0x05, 0x0A, 0x14, 0x02, 0x02,
    };
    mmo_gba_move gm;
    CHECK(mmo_game_read_gba_move(gba, sizeof gba, &gm) == 0, "GbaMove decodes");
    CHECK(gm.entity_id == 66 && gm.bank_id == 3 && gm.map_id == 5, "GbaMove id/bank/map");
    CHECK(gm.x == 10 && gm.y == 20 && gm.movement_mode == 2 && gm.direction == 2,
          "GbaMove tile/mode/dir");

    /* EntityMove: S64 id, x S16, y S16, dir U8. */
    static const u8 mv[] = {
        0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x2C,0x01, 0xFB,0xFF, 0x01,
    };
    mmo_entity_move em;
    CHECK(mmo_game_read_entity_move(mv, sizeof mv, &em) == 0, "EntityMove decodes");
    CHECK(em.entity_id == 66 && em.x == 300 && em.y == -5 && em.direction == 1,
          "EntityMove id/x/y/dir (S16 signed)");

    /* EntityFaceTurn: S64 id, facing S8. */
    static const u8 turn[] = { 0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0x03 };
    u32 id = 0; int facing = -1;
    CHECK(mmo_game_read_face_turn(turn, sizeof turn, &id, &facing) == 0, "FaceTurn decodes");
    CHECK(id == 66 && facing == 3, "FaceTurn id and facing");

    /* EntityLeave: S64 id only. */
    static const u8 leave[] = { 0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00 };
    id = 0;
    CHECK(mmo_game_read_entity_leave(leave, sizeof leave, &id) == 0 && id == 66, "EntityLeave id");

    /* EntityDespawn: reserved byte then S16 id. */
    static const u8 despawn[] = { 0x00, 0x42,0x00 };
    id = 0;
    CHECK(mmo_game_read_entity_despawn(despawn, sizeof despawn, &id) == 0 && id == 66,
          "EntityDespawn skips the reserved byte and reads the S16 id");

    /* The server Direction -> engine DIR_* map is the exact inverse of the
     * outbound one, so a facing that round-trips is unchanged. */
    CHECK(mmo_game_dir_to_ds(1) == 0, "server UP maps to engine NORTH");
    CHECK(mmo_game_dir_to_ds(0) == 1, "server DOWN maps to engine SOUTH");
    CHECK(mmo_game_dir_to_ds(2) == 2, "server LEFT maps to engine WEST");
    CHECK(mmo_game_dir_to_ds(3) == 3, "server RIGHT maps to engine EAST");
    CHECK(mmo_game_dir_to_ds(99) == 1, "an out-of-range ordinal falls back to SOUTH");
    for (int d = 0; d < 4; d++)
        CHECK(mmo_game_dir_to_ds(mmo_game_dir_from_ds(d)) == d,
              "dir_to_ds inverts dir_from_ds for every engine facing");
}

/* The world-state block's three seatable packets, pinned to the server codecs
 * (LocalPlayerStatePacketCodec, StoryFlagUpdatePacketCodec, and the
 * BattleSideParty shape itemStacksPacket rides). Vectors are laid out field for
 * field from those codecs. */
static void test_world_state_decode(void)
{
    printf("world-state block decode (server codecs):\n");

    /* LocalPlayerState: region 0, map 1, x 100, y 200, z 0, money 123456,
     * gender 1, a two-mon party (Pikachu 25, Charizard 6), no dex, three badges,
     * one variable. The skipped fields (moveSpeed, skin/hair, playtime, flags,
     * party forms, both dex lists) are present so the reader lands on the party
     * and variable counts at the right offsets. */
    static const u8 lps[] = {
        0x00,                               /* region 0 */
        0x01,0x00,                          /* mapId 1 */
        0xCD,0xCC,0x4C,0x3D,                /* moveSpeed 0.05f */
        0x64,0x00,                          /* x 100 */
        0xC8,0x00,                          /* y 200 */
        0x00,0x00,                          /* z 0 */
        0x40,0xE2,0x01,0x00,                /* money 123456 */
        0x01,                               /* gender 1 */
        0x00,0x00,                          /* skinTone */
        0x00,0x00,                          /* hairColor */
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* playtime 0.0 */
        0x00,                               /* flags */
        0x02,0x00,                          /* partyDex count 2 */
        0x19,0x00, 0x06,0x00,               /* 25, 6 */
        0x02, 0x00,0x00,                    /* partyForms count 2, {0,0} */
        0x00,0x00,                          /* pokedexSeen count 0 */
        0x00,0x00,                          /* pokedexCaught count 0 */
        0x03, 0x00,0x00, 0x01,0x00, 0x02,0x00, /* badges count 3 */
        0x01,0x00,                          /* variables count 1 */
        0x05, 0x2A,0x00,                    /* var key 5 = 42 */
    };
    mmo_local_player_state ps;
    CHECK(mmo_game_read_local_player_state(lps, sizeof lps, &ps) == 0, "LocalPlayerState decodes");
    CHECK(ps.region == 0 && ps.map_id == 1, "LocalPlayerState region/map");
    CHECK(ps.x == 100 && ps.y == 200 && ps.z == 0, "LocalPlayerState tile");
    CHECK(ps.money == 123456 && ps.gender == 1, "LocalPlayerState money/gender");
    CHECK(ps.party_count == 2 && ps.party_total == 2, "LocalPlayerState party count");
    CHECK(ps.party_dex[0] == 25 && ps.party_dex[1] == 6, "LocalPlayerState party species (National Dex)");
    CHECK(ps.badge_count == 3 && ps.var_count == 1, "LocalPlayerState badge/var counts");
    CHECK(mmo_game_read_local_player_state(lps, 8, &ps) == -1, "a truncated LocalPlayerState is rejected");

    /* StoryFlagUpdate: region 0, flag 300, enabled; and a cleared one. */
    static const u8 flag_on[]  = { 0x00, 0x2C,0x01, 0x01,0x00 };
    static const u8 flag_off[] = { 0x00, 0x2C,0x01, 0x00,0x00 };
    int reg = -1, fid = -1, en = -1;
    CHECK(mmo_game_read_story_flag(flag_on, sizeof flag_on, &reg, &fid, &en) == 0, "StoryFlag decodes");
    CHECK(reg == 0 && fid == 300 && en == 1, "StoryFlag region/id/enabled");
    CHECK(mmo_game_read_story_flag(flag_off, sizeof flag_off, NULL, NULL, &en) == 0 && en == 0,
          "StoryFlag cleared reads enabled 0");

    /* ItemStacks (0x40): three bag stacks. The middle one sets slot|partyIndex|
     * status flags so its optional fields are consumed and the next stack still
     * lands on the right bytes. */
    static const u8 items[] = {
        0x01,                               /* side */
        0x01,                               /* replace */
        0x03,0x00,                          /* count 3 */
        /* stack A: flags 0 */
        0x00, 0,0,0,0,0,0,0,0, 0x95,0x13, 0x14,0x00, 0x01, /* Potion 5013 x20 */
        /* stack B: flags 0x1C (slot|partyIndex|status) */
        0x1C, 0,0,0,0,0,0,0,0, 0x8C,0x13, 0x05,0x00, 0x01, /* Poke Ball 5004 x5 */
        0x07,                               /* slot (0x04) */
        0x02,                               /* partyIndex (0x08) */
        0x0A,0x00,0x00,0x00, 0x01, 0x02,    /* status (0x10): S32 + S8 + S8 */
        /* stack C: flags 0 */
        0x00, 0,0,0,0,0,0,0,0, 0x89,0x13, 0x01,0x00, 0x01, /* Master Ball 5001 x1 */
    };
    mmo_item_stack st[8];
    int total = -1;
    int got = mmo_game_read_item_stacks(items, sizeof items, st, 8, &total);
    CHECK(got == 3 && total == 3, "ItemStacks reads all three stacks");
    CHECK(st[0].item_id == 5013 && st[0].quantity == 20, "ItemStacks stack A (Potion x20)");
    CHECK(st[1].item_id == 5004 && st[1].quantity == 5, "ItemStacks stack B lands past the flag fields");
    CHECK(st[2].item_id == 5001 && st[2].quantity == 1, "ItemStacks stack C (Master Ball x1)");
    CHECK(mmo_game_read_item_stacks(items, 6, st, 8, &total) == -1, "a truncated ItemStacks is rejected");
}

static void test_load_map_decode(void)
{
    printf("LoadMap decode (server LoadMapPacketCodec, whole body):\n");
    mmo_load_map lm;

    /* A full GBA map, laid out field for field from LoadMapPacketCodec's GBA
     * branch, modelled on Pallet Town (region 0, bank 3, map 0, 24x20): the scene
     * is REGULAR lighting / REGULAR weather / ROUTE type / RANDOM encounters, and it
     * connects UP to bank 3 map 19 and DOWN to bank 3 map 39 (the two Pallet Town
     * connections measured off the server maps). The border is a 2x2 block and there
     * is no compressed blob and no trailer. A connection's direction byte is the
     * server Direction ordinal + 1 (ConnectionDirectionCodec); the reader normalises
     * it back, so UP (ordinal 1) rides as byte 2 and DOWN (ordinal 0) as byte 1. */
    static const u8 gba[] = {
        0x02,                               /* flags: reloadPlayer */
        0x00,                               /* region 0 (a GBA region) */
        0x03,                               /* bank 3 */
        0x00,                               /* map 0 */
        0x00,                               /* reserved */
        0x18,0x00,0x00,0x00,                /* width 24 */
        0x14,0x00,0x00,0x00,                /* height 20 */
        0x00,0x00,0x00,0x00,                /* paletteIdx1 */
        0x00,0x00,0x00,0x00,                /* paletteIdx2 */
        0x02,                               /* borderWidth 2 */
        0x02,                               /* borderHeight 2 */
        0x00,0x00,                          /* unknownShort */
        0x00,                               /* unknownByte */
        0x00,                               /* lighting 0 (REGULAR) */
        0x02,                               /* weather 2 (REGULAR) */
        0x03,                               /* mapType 3 (ROUTE) */
        0x00,                               /* encounterType 0 (RANDOM) */
        0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, /* 4 border Tile2D (U16LE) */
        0x00,                               /* hasCompressed = false */
        0x02,                               /* 2 connections */
        0x02, 0x00,0x00,0x00,0x00, 0x03, 0x13, /* UP(byte 2), off 0, bank 3, map 19 */
        0x01, 0x00,0x00,0x00,0x00, 0x03, 0x27, /* DOWN(byte 1), off 0, bank 3, map 39 */
        0x00,                               /* hasTrailer = false */
    };
    CHECK(mmo_game_read_load_map(gba, sizeof gba, &lm) == 0, "GBA LoadMap decodes");
    CHECK(!lm.is_nds && lm.region_id == 0 && lm.bank_id == 3 && lm.map_id == 0,
          "GBA LoadMap region/bank/map, GBA branch");
    CHECK(lm.reload_player == 1 && lm.delete_cache == 0, "GBA reloadPlayer set, deleteCache clear");
    CHECK(lm.width == 24 && lm.height == 20, "GBA grid dimensions");
    CHECK(lm.lighting == 0 && lm.weather == 2 && lm.map_type == 3 && lm.encounter_type == 0,
          "GBA scene: lighting/weather/mapType/encounterType");
    CHECK(lm.connection_count == 2 && lm.connection_total == 2, "GBA two connections");
    CHECK(lm.connections[0].direction == 1 && lm.connections[0].offset == 0 &&
          lm.connections[0].target_bank == 3 && lm.connections[0].target_map == 19,
          "connection 0: UP (ordinal 1) -> bank 3 map 19");
    CHECK(lm.connections[1].direction == 0 && lm.connections[1].target_bank == 3 &&
          lm.connections[1].target_map == 39,
          "connection 1: DOWN (ordinal 0) -> bank 3 map 39");

    /* A truncated GBA body (stops inside the connection list) is rejected, not
     * half-read, so a short frame never leaves the reader mid-record. */
    CHECK(mmo_game_read_load_map(gba, sizeof gba - 3, &lm) == -1,
          "a truncated GBA LoadMap is rejected");

    /* An NDS map (region 4 is an NDS region): after the header a reserved S16LE and
     * U8, then the scene triple lighting/weather/mapType — no grid, no connections. */
    static const u8 nds[] = {
        0x03,               /* flags: deleteCache | reloadPlayer */
        0x04,               /* region 4 (an NDS region) */
        0x01,               /* bank 1 */
        0x02,               /* map 2 */
        0x00,               /* reserved */
        0x00,0x00,          /* reserved S16LE */
        0x00,               /* reserved U8 */
        0x01,               /* lighting 1 */
        0x10,               /* weather 16 */
        0x08,               /* mapType 8 (INSIDE) */
    };
    CHECK(mmo_game_read_load_map(nds, sizeof nds, &lm) == 0, "NDS LoadMap decodes");
    CHECK(lm.is_nds && lm.region_id == 4 && lm.bank_id == 1 && lm.map_id == 2,
          "NDS LoadMap region/bank/map, NDS branch");
    CHECK(lm.lighting == 1 && lm.weather == 16 && lm.map_type == 8, "NDS scene triple");
    CHECK(lm.width == 0 && lm.connection_count == 0, "NDS map carries no grid or connections");

    CHECK(mmo_game_read_load_map(gba, 4, &lm) == -1, "a body shorter than the header is rejected");
}

/* The two weather-delta packets, pinned to their server codecs
 * (MapWeatherModeSetPacketCodec, OverworldWeatherControlPacketCodec). */
static void test_weather_decode(void)
{
    printf("weather deltas decode (server codecs):\n");

    /* MapWeatherModeSet: mode S8, enabled U8. */
    static const u8 mode_on[] = { 0x05, 0x01 };
    int mode = 0, en = -1;
    CHECK(mmo_game_read_map_weather_mode(mode_on, sizeof mode_on, &mode, &en) == 0 &&
          mode == 5 && en == 1, "weather mode 5 enabled");
    static const u8 mode_off[] = { 0xFB, 0x00 };   /* mode -5, disabled */
    CHECK(mmo_game_read_map_weather_mode(mode_off, sizeof mode_off, &mode, &en) == 0 &&
          mode == -5 && en == 0, "weather mode is a signed S8, off");
    CHECK(mmo_game_read_map_weather_mode(mode_on, 1, &mode, &en) == -1,
          "a truncated weather-mode packet is rejected");

    /* OverworldWeatherControl: effectType S8, then a type-tagged variant. */
    int eff = -1;
    static const u8 dur[] = { 0x05, 0x0A,0x00 };   /* type 5: duration S16 = 10 */
    CHECK(mmo_game_read_weather_control(dur, sizeof dur, &eff) == 0 && eff == 5,
          "weather control type 5 (duration variant)");
    static const u8 sky[] = { 0x00, 0x01,0x00, 0x02,0x00 }; /* type 0: sky + variant */
    CHECK(mmo_game_read_weather_control(sky, sizeof sky, &eff) == 0 && eff == 0,
          "weather control type 0 (sky variant)");
    static const u8 bare[] = { 0x07 };             /* an untyped effect: no variant */
    CHECK(mmo_game_read_weather_control(bare, sizeof bare, &eff) == 0 && eff == 7,
          "weather control with no variant payload");
    CHECK(mmo_game_read_weather_control(dur, 2, &eff) == -1,
          "a weather control that stops inside its variant is rejected");
}

/* The battle-open packet the client reads as a server-driven encounter, pinned to
 * the server's own BattleFieldStatePacketCodec golden fixtures (the same bytes the
 * server test round-trips). Only the header is decoded; wild vs trainer is the
 * OpposingSide byte at a fixed offset. */
static void test_battle_field_state_decode(void)
{
    printf("battle field state decodes wild vs trainer (server fixtures):\n");

    /* 236 bytes: the server's BattleFieldStatePacketCodec golden fixture */
    static const u8 wild[] = {
        0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x16, 0x00, 0x00, 0x00, 0xff,
        0x00, 0x20, 0x00, 0x06, 0x54, 0x00, 0x65, 0x00, 0x73, 0x00, 0x74, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x90, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff,
        0x00, 0x02, 0x4c, 0x03, 0x1a, 0xac, 0x0f, 0x00, 0x03, 0x80, 0x01, 0xa4,
        0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00, 0x00, 0x01,
        0x00, 0xc0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xef, 0x01, 0x06, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x16, 0x00, 0x16, 0x00, 0x00, 0x00, 0x00,
        0xff, 0x03, 0x01, 0x41, 0x00, 0x21, 0x00, 0x2b, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x01, 0x01, 0x00, 0xc0, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xf8, 0x01, 0x02, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0e, 0x00, 0x0e,
        0x00, 0x00, 0x00, 0x00, 0xff, 0x03, 0x01, 0x32, 0x00, 0x21, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xef, 0x01, 0x06, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xff, 0x00, 0x00, 0x00, 0x00, 0x66,
        0x66, 0x66, 0x66, 0x01, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
        0x00, 0x00, 0x01, 0x00, 0xc0, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0xf8,
        0x01, 0x02, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0e, 0x00, 0x0e, 0x00,
        0x00, 0x00, 0x00, 0xff, 0x03, 0x00, 0x01, 0x00, 0x00, 0xf8, 0x01, 0x02,
        0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x03, 0xff, 0x00, 0x00, 0x00, 0x00,
        0x66, 0x66, 0x66, 0x66, 0x00, 0x00, 0x00, 0x00,
    };
    /* 280 bytes: the server's BattleFieldStatePacketCodec golden fixture */
    static const u8 trainer[] = {
        0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x16, 0x00, 0x00, 0x00, 0x04,
        0x00, 0x20, 0x00, 0x06, 0x54, 0x00, 0x65, 0x00, 0x73, 0x00, 0x74, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x90, 0x08, 0x4c, 0x92, 0xf6, 0xcf, 0x1a, 0x04,
        0x00, 0x00, 0x4c, 0x03, 0x22, 0x50, 0x0f, 0x00, 0x03, 0x9c, 0x00, 0x30,
        0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x00, 0x00, 0x01,
        0x00, 0xc0, 0x08, 0x04, 0x98, 0x35, 0xd0, 0x1a, 0x04, 0x00, 0x0c, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x1f, 0x00, 0x21, 0x00, 0x00, 0x00, 0x00,
        0xff, 0x03, 0x01, 0x42, 0x00, 0xe1, 0x00, 0x2d, 0x00, 0x6c, 0x00, 0x34,
        0x00, 0x00, 0x01, 0x01, 0x00, 0xc0, 0x48, 0x90, 0x61, 0x25, 0xd1, 0x1a,
        0x13, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x11,
        0x00, 0x00, 0x00, 0x00, 0xff, 0x03, 0x01, 0x3e, 0x00, 0x21, 0x00, 0x27,
        0x00, 0x62, 0x00, 0x00, 0x00, 0x00, 0x02, 0x01, 0x05, 0xc0, 0x08, 0x2e,
        0xf2, 0x25, 0xd1, 0x1a, 0x10, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x14, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0xff, 0x03, 0x01, 0x4d,
        0x00, 0x21, 0x00, 0x2d, 0x00, 0x1c, 0x00, 0x10, 0x00, 0x01, 0x00, 0x00,
        0x04, 0x00, 0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xff, 0x00,
        0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x02, 0x06, 0x00, 0x68, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00,
        0xc0, 0xc8, 0xb1, 0xd0, 0x34, 0xd1, 0x1a, 0x0d, 0x00, 0x09, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x1a, 0x00, 0x1a, 0x00, 0x00, 0x00, 0x00, 0xff,
        0x03, 0x00, 0x01, 0x00, 0x00, 0x0d, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x03, 0xff, 0x00, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x66,
        0x00, 0x00, 0x00, 0x00,
    };

    mmo_battle_field_state bf;
    CHECK(mmo_game_read_battle_field_state(wild, sizeof wild, &bf) == 0 &&
          bf.wild == 1 && bf.opposing == MMO_BATTLE_OPPOSING_WILD && bf.background == 0,
          "wild field state decodes as a wild encounter");
    CHECK(mmo_game_read_battle_field_state(trainer, sizeof trainer, &bf) == 0 &&
          bf.wild == 0 && bf.opposing == MMO_BATTLE_OPPOSING_TRAINER,
          "trainer field state decodes as a trainer battle");

    /* A body too short to hold the header is rejected, not read past. */
    CHECK(mmo_game_read_battle_field_state(wild, 20, &bf) == -1,
          "a truncated battle field state is rejected");

    /* A body whose lead-in constant is wrong is not this packet: trap, don't guess
     * a side. */
    static const u8 bad[24] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x16, 0x00, 0x00, 0x00, 0xff,
    };
    CHECK(mmo_game_read_battle_field_state(bad, sizeof bad, &bf) == -1,
          "a body with the wrong header constant is rejected");

    /* An unknown OpposingSide byte is rejected rather than silently called a
     * trainer. */
    static u8 weird[24];
    memcpy(weird, wild, sizeof weird);
    weird[23] = 0x07;
    CHECK(mmo_game_read_battle_field_state(weird, sizeof weird, &bf) == -1,
          "an unknown opposing-side byte is rejected");
}

int game_tests_run(void)
{
    failures = 0;
    test_join_encode();
    test_movement_encode();
    test_send_is_uncompressed();
    test_recv_decompresses();
    test_join_response();
    test_select_character_encode();
    test_first_character_id();
    test_presence_decode();
    test_world_state_decode();
    test_load_map_decode();
    test_weather_decode();
    test_battle_field_state_decode();

    if (failures)
        printf("game: %d check(s) FAILED\n", failures);
    else
        printf("game: all checks passed\n");
    return failures;
}
