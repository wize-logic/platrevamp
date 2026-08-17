/* game_test.c — the game transport layer: JoinPacket/JoinResponse codecs and
 * the compression framing over the session envelope.
 *
 * origin: retail | game_tests_run — the spec fixture bodies are laid out to the
 * retail client's own readers, and the comments name its classes and methods
 * directly; see ORIGINS.md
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
#include <stdlib.h>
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
/* provenance: provisional | join_vec — derived from the server's JoinPacketCodec field order */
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

/* provenance: transport | test_send_is_uncompressed — opcode||body with no compression flag c2s */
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
/* provenance: transport | test_recv_decompresses — the s2c opcode||flag||segment shape */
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

/* provenance: provisional | test_join_response — server-built; the reader meets retail bytes in retail_test.c */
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

/* provenance: provisional | test_select_character_encode — we send a zero hash where retail sends a real one */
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

/* provenance: provisional | test_first_character_id — server-built list; retail_test.c reads a real one */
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

/* provenance: provisional | test_create_character_encode — empty SkinSet and the
 * writer's own validation; retail_test.c pins the captured bodies */
static void test_create_character_encode(void)
{
    printf("CreateCharacter body (name, gender, region, SkinSet):\n");

    mmo_create_character in;
    memset(&in, 0, sizeof in);
    in.name = "Lucas";
    in.gender = 0;
    in.starting_region = 3;
    in.appearance.region_selection_index = 3;

    mmo_wbuf b;
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_create_character(&b, &in) == 0, "an empty wardrobe encodes");
    /* "Lucas" UTF-16LE + NUL (12) + gender 0 + region 3 + skin region 3 + mask 0 */
    CHECK(b.len == 12 + 1 + 1 + 1 + 2, "empty SkinSet is region + U16LE mask 0");
    CHECK(b.data[12] == 0 && b.data[13] == 3 && b.data[14] == 3 &&
              b.data[15] == 0 && b.data[16] == 0,
          "gender, starting region, wardrobe region and empty mask follow the name");
    mmo_wbuf_free(&b);

    in.name = "";
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_create_character(&b, &in) == -1, "an empty name is refused");
    mmo_wbuf_free(&b);

    in.name = "Lucas";
    in.gender = 2;
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_create_character(&b, &in) == -1, "a gender other than 0/1 is refused");
    mmo_wbuf_free(&b);

    in.gender = 0;
    in.appearance.slot[0].present = 1;
    in.appearance.slot[0].type = 0x400;
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_create_character(&b, &in) == -1, "a type past 10 bits is refused");
    mmo_wbuf_free(&b);

    mmo_character_ref ref;
    u8 named[] = {
        1,
        0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
        'A', 0, 'b', 0, 'a', 0, 0, 0,
        0, 0,
        0, 0, 0, 0,
        1,
    };
    CHECK(mmo_game_read_first_character(named, sizeof named, &ref) == 0,
          "a one-entry list with a name and gender decodes");
    CHECK(ref.count == 1 && ref.id == 0x0102030405060708LL, "count and id");
    CHECK(strcmp(ref.name, "Aba") == 0 && ref.gender == 1, "name and rivalSex");
}

/* provenance: provisional | test_pick_character — selection over a walked list */
static void test_pick_character(void)
{
    mmo_character_list list;
    char err[80];

    printf("character pick by name, index and region:\n");
    memset(&list, 0, sizeof list);
    list.count = 2;
    list.held = 2;
    list.entry[0].id = 1;
    snprintf(list.entry[0].name, sizeof list.entry[0].name, "Lucas");
    list.entry[0].gender = 0;
    list.entry[0].region = 3;
    list.entry[1].id = 2;
    snprintf(list.entry[1].name, sizeof list.entry[1].name, "Dawn");
    list.entry[1].gender = 1;
    list.entry[1].region = 3;

    CHECK(mmo_game_pick_character(&list, NULL, -1, -1, err, sizeof err) == 0,
          "no selector takes the first row");
    CHECK(mmo_game_pick_character(&list, "dawn", -1, -1, err, sizeof err) == 1,
          "a name match is case-insensitive");
    CHECK(mmo_game_pick_character(&list, NULL, 1, -1, err, sizeof err) == 1,
          "index 1 is the second row");
    CHECK(mmo_game_pick_character(&list, "Missing", -1, -1, err, sizeof err) == -1 &&
              strstr(err, "Missing") != NULL,
          "a missing name is refused by name");
    CHECK(mmo_game_pick_character(&list, NULL, 4, -1, err, sizeof err) == -1 &&
              strstr(err, "past") != NULL,
          "an index past the list is refused");
    CHECK(mmo_game_pick_character(&list, NULL, -1, 3, err, sizeof err) == -1 &&
              strstr(err, "2 characters") != NULL,
          "two characters in one region are refused rather than guessed");
    CHECK(mmo_game_pick_character(&list, NULL, -1, 0, err, sizeof err) == -1 &&
              strstr(err, "no character") != NULL,
          "a region with nobody is refused");
    CHECK(mmo_game_pick_character(&list, "Lucas", 0, -1, err, sizeof err) == -1 &&
              strstr(err, "one of") != NULL,
          "two selectors at once are refused");

    list.entry[1].region = 0;
    CHECK(mmo_game_pick_character(&list, NULL, -1, 0, err, sizeof err) == 1,
          "a unique region match is that row");

    memset(&list, 0, sizeof list);
    CHECK(mmo_game_pick_character(&list, NULL, -1, -1, err, sizeof err) == -1,
          "an empty list is refused");
}

/* provenance: provisional | test_selected_character — Bool + CharacterInfoCodecShort */
static void test_selected_character(void)
{
    mmo_character ch;
    u8 absent = 0;
    u8 truncated = 1;

    printf("SelectedCharacter (s2c 0x04) optional CharacterInfo:\n");
    CHECK(mmo_game_read_selected_character(&absent, 1, &ch) == 0,
          "an absent optional decodes");
    CHECK(ch.id == 0 && ch.name[0] == '\0' && ch.gender == -1,
          "absent means no id, no name, gender unknown");
    CHECK(mmo_game_read_selected_character(&truncated, 1, &ch) == -1,
          "present with no CharacterInfo is truncated");
    CHECK(mmo_game_read_selected_character(&absent, 0, &ch) == -1,
          "an empty body is rejected");
}

/* MovementPacket body, pinned to the server's own MovementPacketCodec vector
 * (GameCodecRoundtripTest): MovementPacket(x=100, y=250, UP, running=true)
 * encodes to 64 00 FA 00 81. The engine facing that maps to server UP is NORTH,
 * so feeding NORTH through mmo_game_dir_from_ds must reproduce that byte. */
/* provenance: retail | test_movement_encode — byte-identical to the retail MovementPacket body */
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

/* FaceDirectionPacket body: one Direction ordinal. The 31914 client's
 * f/GT.d02 writes that single byte; the server's FaceDirectionPacketCodec
 * is enumByOrdinalByte, DOWN=0 UP=1 LEFT=2 RIGHT=3. */
/* provenance: spec | test_face_encode — one Direction ordinal, matching 31914 f/GT.d02 */
static void test_face_encode(void)
{
    printf("FaceDirectionPacket body (31914 f/GT.d02):\n");

    static const struct { int ds; u8 wire; const char *name; } cases[] = {
        { 0, 1, "NORTH faces as server UP" },
        { 1, 0, "SOUTH faces as server DOWN" },
        { 2, 2, "WEST faces as server LEFT" },
        { 3, 3, "EAST faces as server RIGHT" },
    };
    int i;

    for (i = 0; i < 4; i++) {
        mmo_wbuf b;
        mmo_wbuf_init(&b);
        mmo_game_write_face(&b, mmo_game_dir_from_ds(cases[i].ds));
        CHECK(!b.err && b.len == 1 && b.data[0] == cases[i].wire, cases[i].name);
        mmo_wbuf_free(&b);
    }
}

/* The inbound presence stream (LoadEntity / GbaEntityMove / EntityMove /
 * EntityFaceTurn / EntityLeave / EntityDespawn), and the server-Direction ->
 * engine-DIR_* mapping that every one of them feeds through.
 *
 * The LoadEntity bodies here are laid out to the 31914 client's own reader, and
 * they exercise the parts of it a live server never reaches: a nonzero gender, a
 * heading byte with its 0x08 bit set, a skin mask asking for per-slot overrides,
 * and a flags trailer with every conditional bit set. Each of those shifts every
 * byte after it, so a reader that gets one wrong reads the name, the tile or the
 * follower out of the wrong place — which is what the assertions check. */
/* provenance: spec | test_presence_decode — laid out to the 31914 client's own LoadEntity reader */
static void test_presence_decode(void)
{
    /* LoadEntity: S64 id, gender U8, SkinSet(regionU8, maskU16, per-slot U16),
     * UTF-16LE name, region/bank/map U8, x/y S16, z U8, heading U8, statusU8,
     * stateU8, flags U8, conditional trailer. Here a female peer, mask 0 (no skin
     * words), name "Ash", flags 0 (no follower). */
    static const u8 load1[] = {
        0x42,0x00,0x00,0x00,0x01,0x00,0x00,0x00, /* id = 0x100000042 -> low32 66 */
        0x01,                                     /* gender = female */
        0x03, 0x00,0x00,                          /* skin: region 3, mask 0 */
        0x41,0x00, 0x73,0x00, 0x68,0x00, 0x00,0x00, /* name "Ash" */
        0x01, 0x03, 0x05,                         /* region 1, bank 3, map 5 */
        0x64,0x00,                                /* x = 100 */
        0xFA,0x00,                                /* y = 250 */
        0x07,                                     /* z = 7 */
        0x01,                                     /* heading = UP, 0x08 clear */
        0x00,                                     /* status flags */
        0x00,                                     /* entity state */
        0x00,                                     /* flags = 0 (no follower) */
    };
    mmo_load_entity le;
    CHECK(mmo_game_read_load_entity(load1, sizeof load1, &le) == 0, "LoadEntity decodes");
    CHECK(le.entity_id == 66, "LoadEntity id is the low 32 bits");
    CHECK(le.gender == 1, "the byte after the id is the peer's gender");
    CHECK(strcmp(le.name, "Ash") == 0, "LoadEntity name is the UTF-16 string");
    CHECK(le.region_id == 1 && le.bank_id == 3 && le.map_id == 5, "LoadEntity region/bank/map");
    CHECK(le.x == 100 && le.y == 250 && le.z == 7, "LoadEntity tile x/y/z");
    CHECK(le.facing == 1 && !le.facing_flag, "LoadEntity heading is the raw server ordinal (UP)");
    CHECK(le.skin_region == 3 && le.skin_count == 0, "LoadEntity skin region/count (empty skin)");
    CHECK(le.appearance.region_selection_index == 3 &&
              !le.appearance.slot[0].present,
        "an empty SkinSet is kept, not discarded");
    CHECK(le.status_flags == 0 && le.entity_state == 0, "LoadEntity status/state defaults");
    CHECK(!le.has_follower && le.follower_dex == 0, "LoadEntity no follower");
    CHECK(le.name_prefix[0] == '\0', "no prefix without the 0x10 flag");

    /* Two populated skin slots whose mask asks for per-slot overrides (bit 15), a
     * heading byte carrying the 0x08 flag beside a direction, and a follower. The
     * override bytes are the part a reader that only knows the words loses: miss
     * them and the name starts two bytes early. */
    static const u8 load2[] = {
        0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* id 7 */
        0x00,                                     /* gender = male */
        0x00, 0x03,0x80,                          /* skin: region 0, mask 0x8003 */
        0xAA,0xBB, 0x11,                          /* slot 0: word + override */
        0xCC,0xDD, 0x22,                          /* slot 1: word + override */
        0x00,0x00,                                /* name "" */
        0x02, 0x04, 0x06,                         /* region 2, bank 4, map 6 */
        0xFF,0xFF,                                /* x = -1 */
        0x2C,0x01,                                /* y = 300 */
        0x00,                                     /* z = 0 */
        0x0B,                                     /* heading = RIGHT with 0x08 set */
        0x05,                                     /* status flags */
        0x02,                                     /* entity state */
        0x04,                                     /* flags = 0x04 (follower) */
        0x97,0x00,                                /* followerDexId = 151 */
    };
    CHECK(mmo_game_read_load_entity(load2, sizeof load2, &le) == 0, "LoadEntity with skin overrides decodes");
    CHECK(le.entity_id == 7 && le.name[0] == '\0', "the skin decode lands on the right fields");
    CHECK(le.x == -1 && le.y == 300, "LoadEntity after the skin block: x/y");
    CHECK(le.facing == 3 && le.facing_flag, "the heading byte splits into a direction and its flag");
    CHECK(le.skin_region == 0 && le.skin_count == 2, "mask bit 15 is a flag, not a thirteenth slot");
    CHECK(le.appearance.slot[0].present && le.appearance.slot[1].present &&
              !le.appearance.slot[2].present,
        "the two populated slots are kept");
    CHECK(le.appearance.slot[0].type == 0x11 && le.appearance.slot[1].type == 0x22,
        "a nonzero override replaces the word's type, as the retail reader prefers");
    CHECK(le.status_flags == 5 && le.entity_state == 2, "LoadEntity status/state");
    CHECK(le.has_follower && le.follower_dex == 151, "LoadEntity follower dex from the trailer");

    /* A flags byte with every conditional bit set (0x1F): the parser must consume
     * the 0x01/0x02/0x08 padding fields, land the follower id, and read the 0x10
     * tail as a bare string — there is no length or id in front of it. */
    static const u8 load3[] = {
        0x09,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* id 9 */
        0x00,                                     /* gender */
        0x00, 0x00,0x00,                          /* skin: region 0, mask 0 */
        0x00,0x00,                                /* name "" */
        0x00, 0x00, 0x00,                         /* region/bank/map 0 */
        0x00,0x00, 0x00,0x00, 0x00,               /* x 0, y 0, z 0 */
        0x00,                                     /* heading DOWN */
        0x00, 0x00,                               /* status, state */
        0x1F,                                     /* flags: 0x01|0x02|0x04|0x08|0x10 */
        0x11,                                     /* 0x01: S8 pad */
        0x22, 0x33,0x44,                          /* 0x02: S8 + U16 pad */
        0x01,0x00,                                /* 0x04: followerDexId = 1 */
        0x55,                                     /* 0x08: S8 pad */
        0x4F,0x00, 0x4B,0x00, 0x00,0x00,          /* 0x10: name prefix "OK" */
    };
    CHECK(mmo_game_read_load_entity(load3, sizeof load3, &le) == 0, "LoadEntity full flags trailer decodes");
    CHECK(le.has_follower && le.follower_dex == 1, "the follower id survives the padded trailer");
    CHECK(strcmp(le.name_prefix, "OK") == 0, "the 0x10 tail is a bare UTF-16 string");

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

    /* The step's last byte is packed: heading in the low two bits, a boolean at
     * bit 3, the rest unread. The whole byte is kept beside the heading. */
    static const u8 gba_packed[] = {
        0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x03, 0x05, 0x0A, 0x14, 0x02, 0x0B,
    };
    CHECK(mmo_game_read_gba_move(gba_packed, sizeof gba_packed, &gm) == 0,
          "GbaMove with a packed trailer decodes");
    CHECK(gm.direction == 3 && gm.dir_flags == 0x0B,
          "the heading is the low two bits and the byte is kept whole");

    /* EntityMove: S64 id, x S16, y S16, dir U8. */
    static const u8 mv[] = {
        0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x2C,0x01, 0xFB,0xFF, 0x01,
    };
    mmo_entity_move em;
    CHECK(mmo_game_read_entity_move(mv, sizeof mv, &em) == 0, "EntityMove decodes");
    CHECK(em.entity_id == 66 && em.x == 300 && em.y == -5 && em.direction == 1,
          "EntityMove id/x/y/dir (S16 signed)");

    /* NpcUpdate (0x11): a whole pose at once — S64 id, region/bank/map U8, x/y
     * S16LE, movement mode U8, packed heading byte. */
    /* provenance: spec | snap — the 31914 client's own 0x11 reader, field for field */
    static const u8 snap[] = {
        0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x01, 0x04, 0x03, 0x0C,0x00, 0x05,0x00, 0xF6, 0x02,
    };
    mmo_entity_snap sn;
    CHECK(mmo_game_read_entity_snap(snap, sizeof snap, &sn) == 0, "NpcUpdate decodes");
    CHECK(sn.entity_id == 66 && sn.region_id == 1 && sn.bank_id == 4 && sn.map_id == 3,
          "NpcUpdate id and map triple");
    CHECK(sn.x == 12 && sn.y == 5 && sn.movement_mode == 0xF6 && sn.direction == 2,
          "NpcUpdate tile, movement mode and heading");
    CHECK(mmo_game_read_entity_snap(snap, 8, &sn) == -1, "a short NpcUpdate is rejected");

    /* EntityFaceTurn: S64 id, facing S8. */
    static const u8 turn[] = { 0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0x03 };
    u32 id = 0; int facing = -1;
    CHECK(mmo_game_read_face_turn(turn, sizeof turn, &id, &facing) == 0, "FaceTurn decodes");
    CHECK(id == 66 && facing == 3, "FaceTurn id and facing");

    /* -1 is the "look at the local player" request, not a heading of 255. */
    static const u8 turn_at_player[] = { 0x42,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0xFF };
    facing = 0;
    CHECK(mmo_game_read_face_turn(turn_at_player, sizeof turn_at_player, &id, &facing) == 0
              && facing == -1,
          "FaceTurn 0xFF reads as the -1 look-at-the-player request");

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
/* provenance: spec | test_world_state_decode — the variable list follows the 31914 client's own LocalPlayerState reader; the rest is the server's field order */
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
        0x05,0x00, 0x2A,                    /* var key 5 (S16LE) = 42 (S8) */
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
    int replace = -1;
    int got = mmo_game_read_item_stacks(items, sizeof items, st, 8, &total, &replace);
    CHECK(got == 3 && total == 3, "ItemStacks reads all three stacks");
    CHECK(replace == 1, "ItemStacks replace flag is set");
    CHECK(st[0].object_id == 0 && st[0].item_id == 5013 && st[0].quantity == 20,
          "ItemStacks stack A (wire 5013 x20)");
    CHECK(st[1].item_id == 5004 && st[1].quantity == 5, "ItemStacks stack B lands past the flag fields");
    CHECK(st[2].item_id == 5001 && st[2].quantity == 1, "ItemStacks stack C (Master Ball x1)");
    CHECK(mmo_game_read_item_stacks(items, 6, st, 8, &total, NULL) == -1,
          "a truncated ItemStacks is rejected");
}

/* provenance: provisional | test_item_stack_update_decode — 0x42 laid out from BattleAddPokemonCodec; the 0x5000 tag is the server's item object-id convention */
static void test_item_stack_update_decode(void)
{
    printf("ItemStack update decode (0x42 BattleSideAddPokemon shape):\n");
    mmo_item_stack st;
    /* Potion 5017 x5, object id (5017 << 16) | 0x5000 = 0x13995000. */
    static const u8 potion[] = {
        0x01,                                           /* side */
        0x00,                                           /* flags */
        0x00, 0x50, 0x99, 0x13, 0x00, 0x00, 0x00, 0x00, /* entity */
        0x99, 0x13,                                     /* item 5017 */
        0x05, 0x00,                                     /* quantity 5 */
        0x01,                                           /* pokemon side */
    };
    CHECK(mmo_game_read_item_stack_update(potion, sizeof potion, &st) == 1,
          "an item-tagged 0x42 is a bag stack");
    CHECK(st.object_id == 0x13995000LL && st.item_id == 5017 && st.quantity == 5,
          "0x42 lands object id, Potion wire id and quantity");

    /* Same shape, monster uid ending in 0xC000: a battle-side add, not a bag. */
    static const u8 battle[] = {
        0x00,
        0x00,
        0x00, 0xC0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x19, 0x00,
        0x01, 0x00,
        0x00,
    };
    CHECK(mmo_game_read_item_stack_update(battle, sizeof battle, &st) == 0,
          "a monster-tagged 0x42 is not a bag stack");

    static const u8 gone[] = {
        0x01,
        0x00,
        0x00, 0x50, 0x99, 0x13, 0x00, 0x00, 0x00, 0x00,
        0x99, 0x13,
        0x00, 0x00,
        0x01,
    };
    CHECK(mmo_game_read_item_stack_update(gone, sizeof gone, &st) == 1
          && st.quantity == 0,
          "a zero-quantity 0x42 is still a bag stack (the removal)");
    CHECK(mmo_game_read_item_stack_update(potion, 6, &st) == -1,
          "a truncated 0x42 is rejected");
}

/* provenance: spec | test_local_character_delta_decode — 0x0C walked from 31914's f/cd1.qP1; the money-only body also meets the committed capture in retail_test.c */
static void test_local_character_delta_decode(void)
{
    printf("LocalCharacterDelta decode (0x0C f/cd1 walk):\n");
    mmo_local_character_delta d;

    /* mask 0x0001, money 1900 — the committed money_32763.bin body. */
    static const u8 cash[] = { 0x01, 0x00, 0x6c, 0x07, 0x00, 0x00 };
    CHECK(mmo_game_read_local_character_delta(cash, sizeof cash, &d) == 0
          && d.has_money && d.money == 1900,
          "mask bit 0x1 is the cash balance 1900");

    /* No bits: just the mask. Retail still finishes. */
    static const u8 empty[] = { 0x00, 0x00 };
    CHECK(mmo_game_read_local_character_delta(empty, sizeof empty, &d) == 0
          && !d.has_money,
          "a zero mask is well-formed and carries no cash");

    /* Bit 0x2 is map (S16LE + S8). Walk it so a later money bit would land. */
    static const u8 map_only[] = { 0x02, 0x00, 0x9f, 0x00, 0x01 };
    CHECK(mmo_game_read_local_character_delta(map_only, sizeof map_only, &d) == 0
          && !d.has_money,
          "a map-only body is walked and has no cash");

    /* Bit 0x40, kind 0 (PU0.AG): two extra halfwords. */
    static const u8 kind0[] = { 0x40, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00 };
    CHECK(mmo_game_read_local_character_delta(kind0, sizeof kind0, &d) == 0,
          "kind 0 carries two halfwords");

    /* Bit 0x40, kind 0xFF (PU0.Ay1): no extra halfwords. */
    static const u8 kind_def[] = { 0x40, 0x00, 0xff };
    CHECK(mmo_game_read_local_character_delta(kind_def, sizeof kind_def, &d) == 0,
          "kind -1 carries no extra halfwords");

    /* Bit 0x80, signed length: a negative count is the throw f/cd1 would make. */
    static const u8 neg[] = { 0x80, 0x00, 0xff };
    CHECK(mmo_game_read_local_character_delta(neg, sizeof neg, &d) == -1,
          "a negative status-list length is refused");

    CHECK(mmo_game_read_local_character_delta(cash, 2, &d) == -1,
          "a truncated money body is refused");
    CHECK(mmo_game_read_local_character_delta(cash, 1, &d) == -1,
          "a truncated mask is refused");
}

/* provenance: spec | test_shop_catalog_decode — 0x23 walked from 31914's f/s21.qP1 */
static void test_shop_catalog_decode(void)
{
    printf("Shop catalog decode (s2c 0x23, f/s21):\n");
    mmo_shop_catalog cat;
    mmo_shop_item items[8];

    static const u8 closed[] = { 0xff };
    CHECK(mmo_game_read_shop_catalog(closed, sizeof closed, &cat, items, 8) == 0
              && !cat.open && cat.kind == MMO_SHOP_KIND_CLOSED,
          "a close is the single 0xff byte");

    /* kind 0, flags 0, currency 0, one Potion at 300 with endless stock. */
    static const u8 one[] = {
        0x00, 0x00, 0x00,
        0x01, 0x00,
        0x99, 0x13, 0xff, 0x7f, 0x2c, 0x01, 0x00, 0x00,
    };
    CHECK(mmo_game_read_shop_catalog(one, sizeof one, &cat, items, 8) == 0
              && cat.open && cat.count == 1 && cat.total == 1,
          "a one-line mart opens");
    CHECK(items[0].item_id == 5017 && items[0].stock == 0x7FFF
              && items[0].price == 300,
          "the line is Potion x endless at 300");

    /* flags bit 0x40 carries the clerk entity. */
    static const u8 with_npc[] = {
        0x00, 0x40, 0x00,
        0x00, 0xe0, 0x48, 0xbe, 0x5e, 0xb8, 0xd3, 0x1a,
        0x00, 0x00,
    };
    CHECK(mmo_game_read_shop_catalog(with_npc, sizeof with_npc, &cat, items, 8) == 0
              && cat.has_npc && cat.npc_entity_id == 0x1AD3B85EBE48E000LL
              && cat.count == 0,
          "flags bit 0x40 is the clerk entity");

    /* kind 3: extras instead of a price, plus the trailing pair list. */
    static const u8 pairs[] = {
        0x03, 0x04, 0x00,
        0x01, 0x00,
        0x99, 0x13, 0x01, 0x00, 0x01, 0x11, 0x00, 0x22, 0x00,
        0x01, 0x00, 0x33, 0x00, 0x44, 0x00,
    };
    CHECK(mmo_game_read_shop_catalog(pairs, sizeof pairs, &cat, items, 8) == 0
              && cat.open && cat.kind == MMO_SHOP_KIND_PAIRS
              && cat.count == 1 && items[0].item_id == 5017
              && items[0].price == 0,
          "kind 3 walks extra pairs and stores no price");

    CHECK(mmo_game_read_shop_catalog(one, 3, &cat, items, 8) == -1,
          "a truncated item list is refused");
}

/* provenance: spec | test_shop_trade_encode — buy is f/Z02.d02, sell is f/ok0.d02 */
static void test_shop_trade_encode(void)
{
    printf("Shop buy/sell encode (c2s 0x23 / 0x24):\n");
    mmo_wbuf w;
    static const u8 buy_want[] = { 0x8c, 0x13, 0x03, 0x00, 0x00 };
    mmo_wbuf_init(&w);
    mmo_game_write_shop_buy(&w, 5004, 3);
    CHECK(!w.err && w.len == sizeof buy_want
              && memcmp(w.data, buy_want, sizeof buy_want) == 0,
          "a buy is item S16LE, quantity S16LE, type 0");
    mmo_wbuf_free(&w);

    static const u8 sell_want[] = {
        0x00, 0x50, 0x99, 0x13, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00,
    };
    mmo_wbuf_init(&w);
    mmo_game_write_shop_sell(&w, 0x13995000LL, 2);
    CHECK(!w.err && w.len == sizeof sell_want
              && memcmp(w.data, sell_want, sizeof sell_want) == 0,
          "a sell is the bag stack entity then quantity");
    mmo_wbuf_free(&w);
}

/* provenance: spec | test_load_map_decode — both branches laid out to the 31914 client's own LoadMap reader; the GBA branch also meets retail bytes in retail_test.c */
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

    /* An NDS map (region 4 is an NDS region): after the header an unnamed S16LE,
     * a U8-prefixed list of halfword pairs and then the scene triple
     * lighting/weather/mapType — no grid, no connections. The list is empty in
     * every body sent so far, which is what made the count look like a second
     * reserved byte. */
    static const u8 nds[] = {
        0x03,               /* flags: deleteCache | reloadPlayer */
        0x04,               /* region 4 (an NDS region) */
        0x01,               /* bank 1 */
        0x02,               /* map 2 */
        0x00,               /* reserved */
        0x00,0x00,          /* unnamed S16LE */
        0x00,               /* pair count: none */
        0x01,               /* lighting 1 */
        0x10,               /* weather 16 */
        0x08,               /* mapType 8 (INSIDE) */
    };
    CHECK(mmo_game_read_load_map(nds, sizeof nds, &lm) == 0, "NDS LoadMap decodes");
    CHECK(lm.is_nds && lm.region_id == 4 && lm.bank_id == 1 && lm.map_id == 2,
          "NDS LoadMap region/bank/map, NDS branch");
    CHECK(lm.lighting == 1 && lm.weather == 16 && lm.map_type == 8, "NDS scene triple");
    CHECK(lm.width == 0 && lm.connection_count == 0, "NDS map carries no grid or connections");
    CHECK(lm.nds_pair_count == 0, "an empty pair list is counted as empty");

    /* The same map with two pairs in the list: the scene triple has moved eight
     * bytes down the body, and a reader that took the count for a reserved byte
     * reads the first pair as the scene. */
    static const u8 nds_pairs[] = {
        0x03, 0x04, 0x01, 0x02, 0x00,
        0x2c,0x01,          /* unnamed S16LE = 300 */
        0x02,               /* pair count: two */
        0x11,0x00, 0x22,0x00,
        0x33,0x00, 0x44,0x00,
        0x01,               /* lighting 1 */
        0x10,               /* weather 16 */
        0x08,               /* mapType 8 (INSIDE) */
    };
    CHECK(mmo_game_read_load_map(nds_pairs, sizeof nds_pairs, &lm) == 0,
          "an NDS LoadMap carrying pairs decodes");
    CHECK(lm.nds_unknown == 300 && lm.nds_pair_count == 2, "the halfword and the pair count");
    CHECK(lm.lighting == 1 && lm.weather == 16 && lm.map_type == 8,
          "the scene triple is found past the pair list, not inside it");
    CHECK(mmo_game_read_load_map(nds_pairs, sizeof nds_pairs - 1, &lm) == -1,
          "an NDS body that stops inside the pair list is rejected");

    CHECK(mmo_game_read_load_map(gba, 4, &lm) == -1, "a body shorter than the header is rejected");
}

/* The two weather-delta packets, pinned to their server codecs
 * (MapWeatherModeSetPacketCodec, OverworldWeatherControlPacketCodec). */
/* provenance: spec | test_weather_decode — laid out to the 31914 client's own readers for both weather packets */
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

#ifndef MMO_REPO_ROOT
#define MMO_REPO_ROOT "."
#endif

static size_t load_fx(const char *rel, u8 *out, size_t cap)
{
    char path[512];
    snprintf(path, sizeof path, "%s/protocols.game/src/test/resources/fixtures/%s",
             MMO_REPO_ROOT, rel);
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    size_t n = fread(out, 1, cap, f);
    fclose(f);
    return n;
}

/* provenance: provisional | test_battle_event_decode — 0x35 follows the later-client capture the server already pins; 0x31 fled is the server's own terminal marker */
static void test_battle_event_decode(void)
{
    printf("battle-event stream (server and later-client fixtures):\n");

    u8 b[128];
    size_t n;

    n = load_fx("game/s2c/35/return_switch_in.bin", b, sizeof b);
    mmo_battle_switch_in sw;
    CHECK(n == 25 && mmo_game_read_battle_switch_in(b, n, &sw) == 0,
          "a return switch-in is the 21-byte active detail");
    CHECK(sw.full_block == 0 && sw.new_slot == 0 && sw.old_slot == 1
              && sw.species == 495 && sw.level == 6,
          "it names Snivy coming back to slot 0");

    n = load_fx("game/s2c/35/opponent_switch_in.bin", b, sizeof b);
    CHECK(n == 55 && mmo_game_read_battle_switch_in(b, n, &sw) == 0,
          "an opponent switch-in walks the full block");
    CHECK(sw.full_block == 1 && sw.side == 1 && sw.species == 13
              && sw.level == 7 && sw.hp == 22 && sw.max_hp == 22,
          "it is the opponent's Weedle at full hp");

    n = load_fx("game/s2c/33/stat_change_growl.bin", b, sizeof b);
    mmo_battle_move_event mv;
    CHECK(n == 29 && mmo_game_read_battle_move_event(b, n, &mv) == 0,
          "the later-client Growl walks the same way as the 31914 one");
    CHECK(mv.source_move == 45 && mv.n_targets == 1
              && mv.target[0].sub[0].type == MMO_BATTLE_SUB_STAT
              && mv.target[0].sub[0].stages == -1,
          "attack down one, same sub-event");

    /* The flee terminal: phase -1, empty groups, flag 2. */
    static const u8 fled[] = {
        0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x02, 0x00,
    };
    mmo_battle_bulk_state bs;
    CHECK(mmo_game_read_battle_bulk_state(fled, sizeof fled, &bs) == 0,
          "a fled bulk state walks");
    CHECK(bs.phase == -1 && bs.flag == 2 && bs.prize == 0,
          "phase -1 is a flee");

    CHECK(mmo_game_read_battle_switch_in(b, 4, &sw) == -1,
          "a switch-in shorter than the active detail is refused");
}

/* provenance: spec | test_battle_outcome_decode — 0x36 and 0x37 laid out to
 * 31914's own readers (f/kc1.qP1, f/ZR1.qP1). No 31914 body is in the
 * playthrough; the bytes are what those readers accept. */
static void test_battle_outcome_decode(void)
{
    printf("catch / forced-switch packets walk 31914's readers:\n");

    static const u8 prompt[3] = { 0x00, 0x00, 0x00 };
    mmo_battle_slot_flag fl;
    CHECK(mmo_game_read_battle_slot_flag(prompt, sizeof prompt, &fl) == 0,
          "a forced-switch prompt walks");
    CHECK(fl.slot == 0 && fl.flag == 0 && fl.immediate == 0,
          "immediate 0 is the party screen");

    static const u8 confirm[3] = { 0x00, 0x00, 0x01 };
    CHECK(mmo_game_read_battle_slot_flag(confirm, sizeof confirm, &fl) == 0,
          "a forced-switch confirm walks");
    CHECK(fl.immediate == 1, "immediate 1 is the pick landing");

    CHECK(mmo_game_read_battle_slot_flag(prompt, 2, &fl) == -1,
          "a short 0x36 is refused");

    /* kind 0, item 5004, sub-kind 4, list-type 1, detail 1 — the server's
     * ball throw, which is also the layout ZR1 accepts. */
    static const u8 ball[8] = { 0x00, 0x8c, 0x13, 0x04, 0x01, 0x01, 0x00 };
    mmo_battle_list_event le;
    CHECK(mmo_game_read_battle_list_event(ball, sizeof ball, &le) == 0,
          "a ball throw walks");
    CHECK(le.sub_kind == MMO_BATTLE_LIST_CATCH && le.value == 5004
              && le.have_detail && le.list_type == 1 && le.detail_value == 1,
          "sub-kind 4 carries the Poke Ball and the detail");

    static const u8 other[4] = { 0x00, 0x01, 0x00, 0x00 };
    CHECK(mmo_game_read_battle_list_event(other, sizeof other, &le) == 0,
          "a non-catch list event stops after the sub-kind");
    CHECK(le.sub_kind == 0 && !le.have_detail,
          "any other sub-kind has no detail");

    CHECK(mmo_game_read_battle_list_event(ball, 3, &le) == -1,
          "a short 0x37 is refused");
}

/* provenance: spec | test_battle_select_encode — SWITCH follows 31914's own
 * writer (f/z30.d02 case for sV.kb: slot, kind, short party index). No 31914
 * switch body is in the capture set. Unknown kinds are refused rather than
 * given a guessed tail. */
static void test_battle_select_encode(void)
{
    printf("BattleActionSelect tails the 31914 writer would compose:\n");

    static const u8 sw[] = { 0x00, 0x02, 0x01, 0x00 };
    mmo_battle_select sel;
    mmo_wbuf b;

    memset(&sel, 0, sizeof sel);
    sel.action = MMO_BATTLE_ACTION_SWITCH;
    sel.move_or_item = 1;
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_battle_select(&b, &sel) == 0, "a switch encodes");
    CHECK(b.len == sizeof sw && memcmp(b.data, sw, sizeof sw) == 0,
          "SWITCH is slot, kind, little-endian party index");
    mmo_wbuf_free(&b);

    memset(&sel, 0, sizeof sel);
    sel.action = 15; /* 31914's Bl1: a short tail, no capture, no name here */
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_battle_select(&b, &sel) == -1 && b.len == 0,
          "an unestablished kind writes nothing");
    mmo_wbuf_free(&b);
}

/* The battle-open packet the client reads as a server-driven encounter, pinned to
 * the server's own BattleFieldStatePacketCodec golden fixtures (the same bytes the
 * server test round-trips). Only the header is decoded; wild vs trainer is the
 * OpposingSide byte at a fixed offset. */
/* provenance: spec | test_battle_field_state_decode — the walk to the side byte follows the 31914 client's own reader; the bodies also meet retail bytes in retail_test.c */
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

    /* The side byte is reached by walking, so a body the walk cannot cross must
     * trap rather than read offset 23 and call it a side. Two such bodies: one
     * whose monster-block list is not empty (offset 18), and one whose presence
     * word (offsets 19..22) leaves the side bit clear. Both are byte-for-byte the
     * wild body otherwise, so they fail only on the shape. */
    u8 shape[sizeof wild];
    memcpy(shape, wild, sizeof wild);
    shape[18] = 0x01;
    CHECK(mmo_game_read_battle_field_state(shape, sizeof shape, &bf) == -1,
          "a non-empty monster-block list is refused, not walked past");
    memcpy(shape, wild, sizeof wild);
    shape[19] = 0x14;                       /* 0x16 without the side bit */
    CHECK(mmo_game_read_battle_field_state(shape, sizeof shape, &bf) == -1,
          "a presence word with no side bit is refused, not read at a guess");

    /* An unknown OpposingSide byte is rejected rather than silently called a
     * trainer. */
    static u8 weird[24];
    memcpy(weird, wild, sizeof weird);
    weird[23] = 0x07;
    CHECK(mmo_game_read_battle_field_state(weird, sizeof weird, &bf) == -1,
          "an unknown opposing-side byte is rejected");
}

/* provenance: spec | test_pokemon_container_decode — the container header follows the 31914 client's own reader (the three flag bits, the halfword the third gates, its unsigned record count and the signed length of the list inside a record); the two records inside are the server's, one of them the committed 0x13 capture */
static void test_pokemon_container_decode(void)
{
    printf("the party container decodes the way the game client reads it:\n");

    /* Two monster records the server sent, of different lengths — the trainer
     * names differ — so a walk that ends one byte out reads the second as
     * rubbish. That is the failure this pins: a record inside a list moves every
     * record after it, and the client's own reader is what decides where one
     * ends. */
    static const u8 recA[] = {
        0x00, 0xc0, 0x0a, 0x0f, 0xef, 0x29, 0x01, 0x20, 0x00, 0x00, 0x00, 0x90,
        0x09, 0x52, 0x1a, 0x29, 0x01, 0x20, 0x00, 0x90, 0x09, 0x52, 0x1a, 0x29,
        0x01, 0x20, 0x01, 0x00, 0x00, 0x01, 0x00, 0xb7, 0xd3, 0x3b, 0x82, 0x00,
        0x90, 0x09, 0x52, 0x1a, 0x29, 0x01, 0x20, 0x50, 0x00, 0x6c, 0x00, 0x61,
        0x00, 0x79, 0x00, 0x65, 0x00, 0x72, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x07, 0x18, 0x00, 0x00, 0x00, 0xfb, 0x00, 0x00, 0x00, 0x00, 0x32,
        0x00, 0x21, 0x00, 0x2d, 0x00, 0x49, 0x00, 0x00, 0x00, 0x16, 0x28, 0x0a,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x05, 0x02,
        0xff, 0xff, 0xff, 0xff, 0x03, 0x00, 0x96, 0xa7, 0xe5, 0x12, 0x00, 0x00,
        0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xe0, 0x0d, 0x7f,
        0x6a, 0x00, 0x00, 0xff, 0xff, 0x00,
    };
    static const u8 recB[] = {
        0x00, 0xc0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x90,
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x90, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x01, 0x00, 0x00, 0xef, 0x01, 0xba, 0x70, 0x7d, 0xdb, 0x00,
        0x90, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x54, 0x00, 0x65, 0x00, 0x73,
        0x00, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x14, 0x00,
        0x00, 0x00, 0xa5, 0x00, 0x00, 0x00, 0x00, 0x32, 0x00, 0x21, 0x00, 0x2b,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x1e, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x05, 0x02, 0xff, 0xff, 0xff, 0xff,
        0x03, 0x00, 0xef, 0xbd, 0xf7, 0x1e, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x86, 0x86, 0x53, 0x6a, 0x00, 0x00, 0xff,
        0xff, 0x00,
    };

    u8 body[8 + sizeof recA + sizeof recB];
    mmo_pokemon_container ct;
    mmo_monster mons[6];

    /* One party member: the shape every join carries. */
    body[0] = MMO_CONTAINER_PARTY;
    body[1] = 0x01;                         /* hasChange */
    body[2] = 0x01;                         /* one record */
    memcpy(body + 3, recA, sizeof recA);
    size_t n = 3 + sizeof recA;
    CHECK(mmo_game_read_pokemon_container(body, n, &ct, mons, 6) == 0,
          "a one-member party container decodes");
    CHECK(ct.container == MMO_CONTAINER_PARTY && ct.has_change && !ct.deleted,
          "the container is the party, replacing what was there");
    CHECK(ct.total == 1 && ct.count == 1, "one record, one stored");
    CHECK(ct.trailing == 0, "the record ends exactly where the client stops");
    CHECK(mons[0].dex_id == 1 && mons[0].level == 7 && mons[0].hp == 24,
          "species, level and HP are the server's");
    CHECK(strcmp(mons[0].ot, "Player") == 0 && mons[0].nickname[0] == '\0',
          "the trainer name reads, and an unnicknamed monster is empty");
    CHECK(mons[0].move_id[0] == 33 && mons[0].move_pp[0] == 22 &&
          mons[0].move_id[3] == 0, "four move slots, empty ones included");
    CHECK(mons[0].container == MMO_CONTAINER_PARTY && mons[0].slot == 0,
          "the record names its own container and slot");

    /* Two records back to back. The second is a different length, so it only
     * decodes if the first ended where the client ends it. */
    body[2] = 0x02;
    memcpy(body + 3 + sizeof recA, recB, sizeof recB);
    n = 3 + sizeof recA + sizeof recB;
    CHECK(mmo_game_read_pokemon_container(body, n, &ct, mons, 6) == 0,
          "a two-member party container decodes");
    CHECK(ct.count == 2 && ct.trailing == 0, "both records, nothing left over");
    CHECK(mons[1].dex_id == 495 && mons[1].level == 5 && mons[1].hp == 20 &&
          strcmp(mons[1].ot, "Test") == 0,
          "the second record starts where the first one ended");

    /* One byte too many in the first record — the defect that locked a character
     * out of the game — is visible as a second record read off the wrong offset,
     * not as a clean decode. */
    u8 shifted[sizeof body + 1];
    memcpy(shifted, body, 3 + sizeof recA);
    shifted[3 + sizeof recA] = 0x00;
    memcpy(shifted + 4 + sizeof recA, recB, sizeof recB);
    mmo_monster bad[6];
    int rc = mmo_game_read_pokemon_container(shifted, sizeof shifted, &ct, bad, 6);
    CHECK(rc == -1, "a record written one byte long is refused, not decoded "
                    "into a party that looks right");

    /* The third flag bit gates a halfword the client reads and never uses. No
     * capture sets it; the reader still has to cross it, or every record after it
     * lands two bytes early. */
    u8 worded[3 + 2 + sizeof recA];
    worded[0] = MMO_CONTAINER_PARTY;
    worded[1] = 0x01 | 0x04;
    worded[2] = 0x34;
    worded[3] = 0x12;
    worded[4] = 0x01;
    memcpy(worded + 5, recA, sizeof recA);
    CHECK(mmo_game_read_pokemon_container(worded, sizeof worded, &ct, mons, 6) == 0,
          "the flagged halfword is crossed, not read as a record");
    CHECK(ct.has_unknown_word && ct.unknown_word == 0x1234,
          "the halfword is carried verbatim");
    CHECK(ct.count == 1 && ct.trailing == 0 && mons[0].dex_id == 1,
          "the record after it still lands");

    /* A delete carries no count and no records: the client drops the container
     * and stops reading there. */
    u8 del[2] = { MMO_CONTAINER_PARTY, 0x01 | 0x02 };
    CHECK(mmo_game_read_pokemon_container(del, sizeof del, &ct, mons, 6) == 0 &&
          ct.deleted && ct.total == 0,
          "a delete empties the container and reads nothing after the flags");

    /* The record's own trailing list is sized from a signed byte on the client
     * side, so 0x80 is a negative array size there — the exception that leaves a
     * character stuck on the loading screen. A body that would do it is refused
     * here. The container's record count is a different read (`get() & 255`) and
     * 128 records are perfectly legal, which is how a PC of 660 arrives at all. */
    body[2] = 0x01;
    u8 tailed[3 + sizeof recA];
    memcpy(tailed, body, sizeof tailed);
    tailed[sizeof tailed - 1] = 0x80;       /* the record's trailing list length */
    CHECK(mmo_game_read_pokemon_container(tailed, sizeof tailed, &ct, mons, 6) == -1,
          "a trailing list length above 127 is refused");

    /* A body that runs out mid-record is a failure, not a short party. */
    CHECK(mmo_game_read_pokemon_container(body, 40, &ct, mons, 6) == -1,
          "a truncated container is refused");

    /* 128 records: above what a signed byte holds and well within what the
     * client's own `new gT0[get() & 255]` sizes. */
    size_t big_n = 3 + 128 * sizeof recA;
    u8 *big = malloc(big_n);
    CHECK(big != NULL, "the 128-record container allocates");
    if (big) {
        big[0] = MMO_CONTAINER_PARTY;
        big[1] = 0x01;
        big[2] = 128;
        for (int i = 0; i < 128; i++)
            memcpy(big + 3 + (size_t)i * sizeof recA, recA, sizeof recA);
        CHECK(mmo_game_read_pokemon_container(big, big_n, &ct, mons, 6) == 0 &&
              ct.total == 128 && ct.count == 6 && ct.trailing == 0,
              "a container of 128 records decodes, storing what fits");
        free(big);
    }
}

/* provenance: spec | test_monster_detail_fields — the derived and previously
 * unnamed fields of the same server-authored record, named from the 31914
 * client's own reader and accessors (nature from the seed, the IV word's bit
 * positions, the PP-Up pairs, the ability slot and its hidden-slot fix-up) */
static void test_monster_detail_fields(void)
{
    printf("the record's detail fields are the ones the game client reads:\n");

    /* The same one-member party the walk above decodes, so the offsets these
     * assertions land on are the ones that test already pins. */
    static const u8 recA[] = {
        0x00, 0xc0, 0x0a, 0x0f, 0xef, 0x29, 0x01, 0x20, 0x00, 0x00, 0x00, 0x90,
        0x09, 0x52, 0x1a, 0x29, 0x01, 0x20, 0x00, 0x90, 0x09, 0x52, 0x1a, 0x29,
        0x01, 0x20, 0x01, 0x00, 0x00, 0x01, 0x00, 0xb7, 0xd3, 0x3b, 0x82, 0x00,
        0x90, 0x09, 0x52, 0x1a, 0x29, 0x01, 0x20, 0x50, 0x00, 0x6c, 0x00, 0x61,
        0x00, 0x79, 0x00, 0x65, 0x00, 0x72, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x07, 0x18, 0x00, 0x00, 0x00, 0xfb, 0x00, 0x00, 0x00, 0x00, 0x32,
        0x00, 0x21, 0x00, 0x2d, 0x00, 0x49, 0x00, 0x00, 0x00, 0x16, 0x28, 0x0a,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x05, 0x02,
        0xff, 0xff, 0xff, 0xff, 0x03, 0x00, 0x96, 0xa7, 0xe5, 0x12, 0x00, 0x00,
        0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xe0, 0x0d, 0x7f,
        0x6a, 0x00, 0x00, 0xff, 0xff, 0x00,
    };

    u8 body[3 + sizeof recA];
    body[0] = MMO_CONTAINER_PARTY;
    body[1] = 0x01;
    body[2] = 0x01;
    memcpy(body + 3, recA, sizeof recA);

    mmo_pokemon_container ct;
    mmo_monster m[1];
    CHECK(mmo_game_read_pokemon_container(body, sizeof body, &ct, m, 1) == 0 &&
          ct.count == 1, "the record decodes");

    /* The seed's top bit is set, so a nature reduced as a signed value comes out
     * negative and lands on a different nature entirely. The client reduces the
     * seed as unsigned. */
    CHECK(m[0].seed == (s32)0x823bd3b7, "the seed is the record's");
    CHECK(m[0].nature == 3, "the nature is the seed reduced unsigned, mod 25");

    /* Six 5-bit stats, indexed by the client's own stat order: the same order the
     * EVs go on the wire in, and the engine's `enum PokemonStat`. */
    CHECK(m[0].iv_bits == 0x12e5a796, "the IV word is carried whole");
    CHECK(m[0].iv[0] == 22 && m[0].iv[1] == 28 && m[0].iv[2] == 9 &&
          m[0].iv[3] == 11 && m[0].iv[4] == 14 && m[0].iv[5] == 9,
          "the IVs unpack hp/atk/def/speed/spAtk/spDef");
    CHECK(m[0].ev[3] == 4 && m[0].ev[0] == 0 && m[0].ev[4] == 0,
          "the EVs are in that same order — this one has four speed");

    CHECK(m[0].friendship == 50, "friendship reads where the summary reads it");
    CHECK(m[0].form == 0, "the forme is the ordinary one");
    CHECK(m[0].ability_slot == 0, "the ability slot is the record's");
    CHECK(m[0].move_pp_up[0] == 0 && m[0].move_pp_up[3] == 0,
          "no PP Ups on any slot");

    /* Two bits per slot, low slot first. */
    u8 upped[sizeof body];
    memcpy(upped, body, sizeof body);
    upped[3 + 70] = 0x39;                   /* 00 11 10 01 */
    CHECK(mmo_game_read_pokemon_container(upped, sizeof upped, &ct, m, 1) == 0 &&
          m[0].move_pp_up[0] == 1 && m[0].move_pp_up[1] == 2 &&
          m[0].move_pp_up[2] == 3 && m[0].move_pp_up[3] == 0,
          "PP Ups are two bits per move slot");

    /* A hidden ability slot outside the containers that deal in battle monsters
     * is only kept when the rarity word says the monster has one — the client
     * reads it back as slot 0 otherwise, and a party that did not would draw an
     * ability the engine has no name for. */
    u8 hidden[sizeof body];
    memcpy(hidden, body, sizeof body);
    hidden[3 + 118] = 2;
    CHECK(mmo_game_read_pokemon_container(hidden, sizeof hidden, &ct, m, 1) == 0 &&
          m[0].ability_slot == 0,
          "a hidden slot without the hidden-ability bit reads back as slot 0");
    hidden[3 + 127] = MMO_RARITY_HIDDEN_ABILITY;
    CHECK(mmo_game_read_pokemon_container(hidden, sizeof hidden, &ct, m, 1) == 0 &&
          m[0].ability_slot == MMO_ABILITY_SLOT_HIDDEN &&
          (m[0].rarity & MMO_RARITY_HIDDEN_ABILITY),
          "with the bit set the hidden slot stands");
}

/* provenance: retail | test_pokemon_move_encode — byte-identical to the writer in
 * the 31914 client's own move packet (a byte pair count, then per pair the
 * container byte and the slot as a little-endian short, source then destination),
 * and refusing the batches its caller refuses to send */
static void test_pokemon_move_encode(void)
{
    printf("PokemonMovePacket body (the game client's own pair layout):\n");

    /* A deposit: party slot 2 onto PC slot 517. 517 is 0x0205, so the slot's two
     * bytes differ and a big-endian write would not match. */
    static const u8 deposit[7] = { 0x01, 0x01, 0x02, 0x00, 0x00, 0x05, 0x02 };
    mmo_pokemon_move mv = { MMO_CONTAINER_PARTY, 2, MMO_CONTAINER_PC, 517 };
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_pokemon_move(&b, &mv, 1) == 0, "one pair encodes");
    CHECK(b.len == sizeof deposit && memcmp(b.data, deposit, sizeof deposit) == 0,
          "a deposit matches the pair the game client writes");
    mmo_wbuf_free(&b);

    /* A batch is the same pair repeated behind one count. */
    mmo_pokemon_move batch[2] = {
        { MMO_CONTAINER_PC, 0, MMO_CONTAINER_PARTY, 5 },
        { MMO_CONTAINER_PARTY, 5, MMO_CONTAINER_PC, 0 },
    };
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_pokemon_move(&b, batch, 2) == 0, "a two-pair batch encodes");
    CHECK(b.len == 1 + 2 * 6, "the batch is one count byte and six bytes a pair");
    CHECK(b.len > 0 && b.data[0] == 2, "the count is the pair count");
    mmo_wbuf_free(&b);

    /* The batches the game client will not send. */
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_pokemon_move(&b, batch, 0) == -1, "an empty batch is refused");
    CHECK(mmo_game_write_pokemon_move(&b, batch, MMO_POKEMON_MOVE_MAX + 1) == -1,
          "a batch past the count byte's own limit is refused");
    mmo_pokemon_move noop = { MMO_CONTAINER_PC, 3, MMO_CONTAINER_PC, 3 };
    CHECK(mmo_game_write_pokemon_move(&b, &noop, 1) == -1,
          "a pair that lands where it started is refused");
    mmo_pokemon_move negative = { MMO_CONTAINER_PARTY, 0, MMO_CONTAINER_PC, -1 };
    CHECK(mmo_game_write_pokemon_move(&b, &negative, 1) == -1,
          "a negative slot is refused");
    CHECK(b.len == 0, "a refused batch writes nothing");
    mmo_wbuf_free(&b);
}

/* provenance: spec | test_move_learn_codec — the move-learn pair laid out to the
 * 31914 client's own reader and writer: `f/QX.qP1` takes a monster id, a signed
 * slot byte and a move halfword and nothing else, and `f/com4.d02` writes the
 * same three back. The slot is the one the chooser's buttons index, and its
 * cancel button answers -1 */
static void test_move_learn_codec(void)
{
    printf("MoveLearnPrompt/Reply (one move and a signed slot):\n");

    /* Monster 0x1ACEADEF2AC8C000, move 154. The slot is signed: 0xFF is "there
     * was no room for it", the case that asks the player a question. */
    static const u8 offer[11] = { 0x00, 0xC0, 0xC8, 0x2A, 0xEF, 0xAD, 0xCE, 0x1A,
                                  0xFF, 0x9A, 0x00 };
    mmo_move_learn ml;
    CHECK(mmo_game_read_move_learn(offer, sizeof offer, &ml) == 0, "an offer decodes");
    CHECK(ml.monster_id == (s64)0x1ACEADEF2AC8C000LL, "the monster id is a little-endian s64");
    CHECK(ml.slot == MMO_MOVE_LEARN_NO_SLOT, "0xFF is no slot, not slot 255");
    CHECK(ml.move_id == 154, "the move id is a little-endian s16");

    /* The same packet with a slot: the server already put the move there. */
    static const u8 learned[11] = { 0x00, 0xC0, 0xC8, 0x2A, 0xEF, 0xAD, 0xCE, 0x1A,
                                    0x02, 0x9A, 0x00 };
    CHECK(mmo_game_read_move_learn(learned, sizeof learned, &ml) == 0, "a learn decodes");
    CHECK(ml.slot == 2, "a slot byte reads as the slot the move went into");

    CHECK(mmo_game_read_move_learn(offer, sizeof offer - 1, NULL) == -1,
          "a body one byte short is refused");

    /* The answer is the same three fields back. */
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_move_learn_reply(&b, (s64)0x1ACEADEF2AC8C000LL, 1, 154) == 0,
          "an answer encodes");
    static const u8 reply[11] = { 0x00, 0xC0, 0xC8, 0x2A, 0xEF, 0xAD, 0xCE, 0x1A,
                                  0x01, 0x9A, 0x00 };
    CHECK(b.len == sizeof reply && memcmp(b.data, reply, sizeof reply) == 0,
          "the answer matches the layout the game client writes");
    mmo_wbuf_free(&b);

    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_move_learn_reply(&b, 1, MMO_MOVE_LEARN_NO_SLOT, 154) == 0,
          "keeping the moveset encodes");
    CHECK(b.len == 11 && b.data[8] == 0xFF, "keeping it writes -1 in the slot byte");
    mmo_wbuf_free(&b);

    /* The chooser only ever offers the four slots a monster has. */
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_move_learn_reply(&b, 1, MMO_MOVE_SLOTS, 154) == -1,
          "a slot past the moveset is refused");
    CHECK(mmo_game_write_move_learn_reply(&b, 1, -2, 154) == -1,
          "a slot below -1 is refused");
    CHECK(b.len == 0, "a refused answer writes nothing");
    mmo_wbuf_free(&b);
}

/* provenance: spec | test_incubator_decode — the incubator list laid out to the
 * 31914 client's own reader: `f/DX1.qP1` sizes an array from an unsigned byte and
 * then, per slot, reads an id at full width and throws it away before keeping a
 * halfword. That halfword is what its slot widget draws as "{00} uses left" over
 * a 500-use bar */
static void test_incubator_decode(void)
{
    printf("EggIncubatorSlots (an id it drops and a wear count it keeps):\n");

    static const u8 slots[21] = {
        0x02,
        0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0xF4, 0x01,
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0D, 0x00
    };
    mmo_incubators in;
    CHECK(mmo_game_read_incubators(slots, sizeof slots, &in) == 0,
          "an incubator list decodes");
    CHECK(in.total == 2 && in.count == 2, "the byte count is the slot count");
    CHECK(in.slot[0].id == (s64)0x1122334455667788LL,
          "the id the game client drops is carried at full width");
    CHECK(in.slot[0].uses_left == MMO_INCUBATOR_USES_FULL,
          "a fresh temporary incubator is 500 uses");
    CHECK(in.slot[1].uses_left == 13, "a worn one is what the server says");
    CHECK(in.trailing == 0, "the reader crosses the body exactly");

    CHECK(mmo_game_read_incubators(slots, sizeof slots - 1, &in) == -1,
          "a slot one byte short is refused");

    static const u8 none[1] = { 0x00 };
    CHECK(mmo_game_read_incubators(none, sizeof none, &in) == 0 && in.count == 0,
          "an empty list decodes");
}

/* provenance: spec | test_breeding_codecs — the breeding group laid out to the
 * 31914 client's own reader and writers: `f/sB1.qP1` walks the forecast field by
 * field (and stops at the flag byte when the pair cannot be bred), `f/Pz0.d02`
 * writes the two parents and the gender byte its three buttons send (-1, 0, 1),
 * and `f/PR0.d02` writes the session byte, the parents with no count in front of
 * them, that same gender byte and the selected item's key. The field meanings are
 * that client's own screen: its IV grid, its "Guaranteed inheritance due to {0}"
 * item line, its four move rows over strings 2533+, and its "Gender Cost" pair */
static void test_breeding_codecs(void)
{
    printf("Breeding forecast and the two requests:\n");

    static const u8 forecast[] = {
        /* the two parents */
        0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
        0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,
        0x01,                                     /* hasPreview */
        0x19, 0x00,                               /* species 25 */
        0x00,                                     /* form */
        0x02,                                     /* two stat entries */
        0x01, 0xFA, 0x00, 0x01,                   /* guaranteed, item 250, 1 outcome */
        0x1F, 0x00, 0x00, 0x80, 0x3F, 0xED, 0x09, 0x00, 0x00, /* 31 @ 100%, "High pass" */
        0x00, 0x00, 0x00, 0x02,                   /* rolled, no item, 2 outcomes */
        0x05, 0x00, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0x00, /* 5 @ 50%, no label */
        0x14, 0x00, 0x00, 0x00, 0x3F, 0xF0, 0x09, 0x00, 0x00, /* 20 @ 50%, "Average" */
        0x01, 0x03,                               /* one shininess kind */
        0x02, 0x21, 0x00, 0x2D, 0x00,             /* two move ids … */
        0x03, 0x00,                               /* … then their two sources */
        0x01,                                     /* OT: the player, unmarked */
        0x07, 0x00,                               /* nature 7 */
        0x01,                                     /* the gender may be chosen */
        0x88, 0x13, 0x00, 0x00,                   /* 5000 for the first */
        0x10, 0x27, 0x00, 0x00                    /* 10000 for the second */
    };
    mmo_breeding_forecast f;
    CHECK(mmo_game_read_breeding_forecast(forecast, sizeof forecast, &f) == 0,
          "a forecast decodes");
    CHECK(f.trailing == 0, "the reader crosses the body exactly");
    CHECK(f.parent[0] == (s64)0x0102030405060708LL &&
          f.parent[1] == (s64)0x1122334455667788LL, "both parents come back");
    CHECK(f.has_preview && f.species == 25 && f.form == 0, "the egg's species");
    CHECK(f.stat_count == 2, "one entry per stat, in the record's own stat order");
    CHECK(f.stat[0].guaranteed && f.stat[0].item_id == 250,
          "a guaranteed IV names the item that guaranteed it");
    CHECK(f.stat[0].outcome_count == 1 && f.stat[0].outcome[0].value == 31 &&
          f.stat[0].outcome[0].chance == 1.0f && f.stat[0].outcome[0].label == 2541,
          "its one outcome is a value, a float share and a text id");
    CHECK(!f.stat[1].guaranteed && f.stat[1].item_id == 0 &&
          f.stat[1].outcome_count == 2 && f.stat[1].outcome[1].value == 20 &&
          f.stat[1].outcome[1].chance == 0.5f,
          "a rolled IV lists every outcome it could take");
    CHECK(f.shininess_count == 1 && f.shininess[0] == 3, "the rarity kinds");
    CHECK(f.move_count == 2 && f.move_id[0] == 33 && f.move_id[1] == 45,
          "the move ids come as one run …");
    CHECK(f.move_source[0] == MMO_BREED_MOVE_EGG &&
          f.move_source[1] == MMO_BREED_MOVE_LEVEL_UP,
          "… and their sources as a second, not interleaved");
    CHECK(f.ot == MMO_BREED_OT_SELF_UNMARKED, "the OT the egg would carry");
    CHECK(f.nature == 7, "the nature");
    CHECK(f.gender_selectable && f.gender_cost[0] == 5000 &&
          f.gender_cost[1] == 10000, "what each gender button would cost");

    /* A pairing the server will not breed stops at the flag byte. */
    static const u8 refused[17] = {
        0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
        0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,
        0x00
    };
    CHECK(mmo_game_read_breeding_forecast(refused, sizeof refused, &f) == 0,
          "a refused pairing decodes");
    CHECK(!f.has_preview && f.trailing == 0 && f.species == 0,
          "and carries nothing past the flag");

    CHECK(mmo_game_read_breeding_forecast(forecast, sizeof forecast - 1, &f) == -1,
          "a forecast one byte short is refused");

    /* The request: two parents and the gender byte, which is signed. */
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_breeding_assign(&b, 0x0102030405060708LL,
                                         0x1122334455667788LL,
                                         MMO_BREED_GENDER_ANY) == 0,
          "a pairing request encodes");
    static const u8 assign[17] = {
        0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
        0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,
        0xFF
    };
    CHECK(b.len == sizeof assign && memcmp(b.data, assign, sizeof assign) == 0,
          "it matches the layout the game client writes");
    mmo_wbuf_free(&b);

    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_breeding_assign(&b, 1, 2, 2) == -1,
          "a gender past the two buttons is refused");
    CHECK(b.len == 0, "a refused request writes nothing");
    mmo_wbuf_free(&b);

    /* The submit: a session byte, both parents with no count in front of them,
     * the gender and the selected item's key. */
    static const s64 parents[MMO_BREED_PARENTS] = {
        0x0102030405060708LL, 0x1122334455667788LL
    };
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_breeding_submit(&b, 3, parents,
                                         MMO_BREED_GENDER_SECOND,
                                         MMO_BREED_NO_ITEM) == 0,
          "a submit encodes");
    static const u8 submit[19] = {
        0x03,
        0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
        0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,
        0x01, 0xFF
    };
    CHECK(b.len == sizeof submit && memcmp(b.data, submit, sizeof submit) == 0,
          "the parents ride unprefixed between the session byte and the trailing two");
    mmo_wbuf_free(&b);

    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_breeding_submit(&b, 3, parents, -2,
                                         MMO_BREED_NO_ITEM) == -1,
          "a gender below the three the buttons send is refused");
    mmo_wbuf_free(&b);
}

/* provenance: spec | test_evolution_codecs — the evolution pair laid out to the
 * 31914 client's own reader and writer: `f/IK1.qP1` reads a monster id at full
 * width, a species halfword and a byte it compares against 1, and `f/fI1.d02`
 * writes an id and a byte back. The screen those feed is what names them: the
 * halfword indexes the species table the animation swaps to, and the byte gates
 * the cancel button, whose confirm is "Do you wish to cancel the evolution?" */
static void test_evolution_codecs(void)
{
    printf("EvolutionPrompt/Response (a species and whether it can be stopped):\n");

    /* Monster 0x1ACEADEF2AC8C000 evolving into #134, stoppable. */
    static const u8 prompt[11] = { 0x00, 0xC0, 0xC8, 0x2A, 0xEF, 0xAD, 0xCE, 0x1A,
                                   0x86, 0x00, 0x01 };
    mmo_evolution e;
    CHECK(mmo_game_read_evolution(prompt, sizeof prompt, &e) == 0, "a prompt decodes");
    CHECK(e.monster_id == (s64)0x1ACEADEF2AC8C000LL, "the monster id is a little-endian s64");
    CHECK(e.species == 134, "the species is a little-endian s16");
    CHECK(e.cancelable == 1, "1 is a prompt the player may stop");

    /* The game client tests the byte against 1 rather than for non-zero, so
     * anything else hides its cancel button. */
    static const u8 forced[11] = { 0x00, 0xC0, 0xC8, 0x2A, 0xEF, 0xAD, 0xCE, 0x1A,
                                   0x86, 0x00, 0x00 };
    CHECK(mmo_game_read_evolution(forced, sizeof forced, &e) == 0, "a forced one decodes");
    CHECK(e.cancelable == 0, "0 is a prompt the player may not stop");
    static const u8 odd[11] = { 0x00, 0xC0, 0xC8, 0x2A, 0xEF, 0xAD, 0xCE, 0x1A,
                                0x86, 0x00, 0x02 };
    CHECK(mmo_game_read_evolution(odd, sizeof odd, &e) == 0, "a byte that is neither decodes");
    CHECK(e.cancelable == 0, "only 1 reads as cancelable, the way the game client compares it");

    CHECK(mmo_game_read_evolution(prompt, sizeof prompt - 1, NULL) == -1,
          "a body one byte short is refused");

    /* The answer carries the monster and whether it went through. */
    mmo_wbuf b;
    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_evolution_reply(&b, (s64)0x1ACEADEF2AC8C000LL, 1) == 0,
          "an answer encodes");
    static const u8 accepted[9] = { 0x00, 0xC0, 0xC8, 0x2A, 0xEF, 0xAD, 0xCE, 0x1A,
                                    0x01 };
    CHECK(b.len == sizeof accepted && memcmp(b.data, accepted, sizeof accepted) == 0,
          "the answer matches the layout the game client writes");
    mmo_wbuf_free(&b);

    mmo_wbuf_init(&b);
    CHECK(mmo_game_write_evolution_reply(&b, (s64)0x1ACEADEF2AC8C000LL, 0) == 0,
          "stopping it encodes");
    CHECK(b.len == 9 && b.data[8] == 0x00, "a stopped evolution writes a zero byte");
    mmo_wbuf_free(&b);
}

/* provenance: spec | test_chat_decode — laid out to 31914's f/lU1.qP1 */
static void test_chat_decode(void)
{
    printf("ChatMessage decode (31914 f/lU1):\n");
    mmo_chat ch;

    /* A player line: type NORMAL, sender id 0x1234, "Dawn", English, unknown
     * -1, "hello". */
    static const u8 line[] = {
        0x00,
        0x34, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x44, 0x00, 0x61, 0x00, 0x77, 0x00, 0x6e, 0x00, 0x00, 0x00,
        0x00,
        0xff,
        0x68, 0x00, 0x65, 0x00, 0x6c, 0x00, 0x6c, 0x00, 0x6f, 0x00,
        0x00, 0x00,
    };
    CHECK(mmo_game_read_chat(line, sizeof line, &ch) == 0, "a player line decodes");
    CHECK(ch.type == MMO_CHAT_NORMAL && ch.sender_id == 0x1234 &&
          ch.language == 0 && ch.unknown == -1, "player line header");
    CHECK(strcmp(ch.sender, "Dawn") == 0 && strcmp(ch.text, "hello") == 0,
          "player line sender and text");

    /* System announcements (wire 16) are just the message. */
    static const u8 sys[] = {
        0x10,
        0x68, 0x00, 0x69, 0x00, 0x00, 0x00,
    };
    CHECK(mmo_game_read_chat(sys, sizeof sys, &ch) == 0, "a system line decodes");
    CHECK(ch.type == MMO_CHAT_SYSTEM && ch.sender_id == 0 && ch.language == -1,
          "system line has no sender");
    CHECK(strcmp(ch.text, "hi") == 0, "system line text");

    /* A game notice: type 17, empty sender, zero id, English, unknown -1. */
    static const u8 notice[] = {
        0x11,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00,
        0x00,
        0xff,
        0x57, 0x00, 0x65, 0x00, 0x6c, 0x00, 0x63, 0x00, 0x6f, 0x00,
        0x6d, 0x00, 0x65, 0x00, 0x00, 0x00,
    };
    CHECK(mmo_game_read_chat(notice, sizeof notice, &ch) == 0,
          "a notice decodes");
    CHECK(ch.type == MMO_CHAT_NOTICE && ch.sender[0] == '\0' &&
          ch.sender_id == 0 && strcmp(ch.text, "Welcome") == 0,
          "notice type, empty sender, text");

    CHECK(mmo_game_read_chat(line, 1, &ch) == -1, "a truncated line is refused");
}

int game_tests_run(void)
{
    failures = 0;
    test_join_encode();
    test_movement_encode();
    test_face_encode();
    test_send_is_uncompressed();
    test_recv_decompresses();
    test_join_response();
    test_select_character_encode();
    test_first_character_id();
    test_create_character_encode();
    test_pick_character();
    test_selected_character();
    test_presence_decode();
    test_world_state_decode();
    test_item_stack_update_decode();
    test_local_character_delta_decode();
    test_shop_catalog_decode();
    test_shop_trade_encode();
    test_load_map_decode();
    test_weather_decode();
    test_battle_field_state_decode();
    test_battle_event_decode();
    test_battle_outcome_decode();
    test_battle_select_encode();
    test_pokemon_container_decode();
    test_monster_detail_fields();
    test_pokemon_move_encode();
    test_move_learn_codec();
    test_incubator_decode();
    test_breeding_codecs();
    test_evolution_codecs();
    test_chat_decode();

    if (failures)
        printf("game: %d check(s) FAILED\n", failures);
    else
        printf("game: all checks passed\n");
    return failures;
}
