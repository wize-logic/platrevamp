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

void mmo_game_write_select_character(mmo_wbuf *body, s64 character_id, s64 character_id_hash)
{
    mmo_put_s64le(body, character_id);
    mmo_put_s64le(body, character_id_hash);
}

u8 mmo_game_dir_from_ds(int ds_dir)
{
    switch (ds_dir) {
    case 0: return 1;  /* NORTH -> UP    */
    case 1: return 0;  /* SOUTH -> DOWN  */
    case 2: return 2;  /* WEST  -> LEFT  */
    case 3: return 3;  /* EAST  -> RIGHT */
    default: return 0; /* out of range: DOWN */
    }
}

int mmo_game_dir_to_ds(u8 wire_dir)
{
    switch (wire_dir & 0xff) {
    case 1: return 0;  /* UP    -> NORTH */
    case 0: return 1;  /* DOWN  -> SOUTH */
    case 2: return 2;  /* LEFT  -> WEST  */
    case 3: return 3;  /* RIGHT -> EAST  */
    default: return 1; /* out of range: SOUTH (a downward idle) */
    }
}

void mmo_game_write_movement(mmo_wbuf *body, s16 x, s16 y, u8 wire_dir, int running)
{
    mmo_put_s16le(body, x);
    mmo_put_s16le(body, y);
    mmo_put_u8(body, (u8)((wire_dir & 0x03) | (running ? 0x80 : 0)));
}

void mmo_game_write_chat(mmo_wbuf *w, const char *text)
{
    /* ChatMessageSendPacketCodec: mode S8, target UTF-16LE-NUL. Mode 0 leaves off
     * the separate message field; the server reads `message ?: target`, so the
     * whole line rides in the target. */
    mmo_put_u8(w, 0);
    mmo_put_utf16_nt(w, text);
}

int mmo_game_read_first_character_id(const u8 *body, size_t n, s64 *out_id)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);
    int count = mmo_get_u8(&r);
    if (r.err)
        return -1;
    if (count >= 1) {
        s64 id = mmo_get_s64le(&r);
        if (r.err)
            return -1;
        *out_id = id;
    }
    return count;
}

/* Read a DefaultSkinSetCodec-encoded SkinSet (SkinCodec.kt, withLeadingByte):
 * a U8 regionSelectionIndex, a U16LE slot mask, then one U16LE compressed skin
 * word per set bit in the mask. The cosmetic type/color those words hold do not
 * map to the DS engine's fixed trainer models, so they are consumed but not kept;
 * *region and *count (the populated-slot count) are the only summary the client
 * has any use for. Sets r->err on truncation. */
static void read_skin_set(mmo_rbuf *r, int *region, int *count)
{
    *region = mmo_get_u8(r);              /* regionSelectionIndex */
    u16 mask = (u16)(mmo_get_u8(r) | (mmo_get_u8(r) << 8)); /* U16LE slot mask */
    int c = 0;
    while (mask) {
        mmo_get_u8(r);                    /* U16LE compressed skin, low byte */
        mmo_get_u8(r);                    /* ... high byte */
        mask &= (u16)(mask - 1);          /* clear lowest set bit */
        c++;
    }
    *count = c;
}

int mmo_game_read_load_entity(const u8 *body, size_t n, mmo_load_entity *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    out->entity_id = (u32)mmo_get_s64le(&r);
    mmo_get_u8(&r);                       /* reserved(byte=0) */
    read_skin_set(&r, &out->skin_region, &out->skin_count);
    mmo_get_utf16_nt(&r, out->name, sizeof out->name);
    out->region_id = mmo_get_u8(&r);
    out->bank_id = mmo_get_u8(&r);
    out->map_id = mmo_get_u8(&r);
    out->x = mmo_get_s16le(&r);
    out->y = mmo_get_s16le(&r);
    out->z = mmo_get_u8(&r);
    out->facing = mmo_get_u8(&r);
    out->transportation = mmo_get_u8(&r);
    out->nameplate_type = mmo_get_u8(&r);

    /* The flags byte and its conditional trailer (LoadEntityPacketCodec). Only
     * 0x04 (a follower) is ever set by this server, but the other bits are read
     * so a fuller packet still decodes to its true end rather than leaving stray
     * bytes the next reader would misalign on. */
    int flags = mmo_get_u8(&r);
    if (flags & 0x01)
        mmo_get_u8(&r);                   /* S8 */
    if (flags & 0x02) {
        mmo_get_u8(&r);                   /* S8 */
        mmo_get_s16le(&r);                /* U16LE */
    }
    if (flags & 0x04) {
        out->has_follower = 1;
        out->follower_dex = mmo_get_s16le(&r);
    }
    if (flags & 0x08)
        mmo_get_u8(&r);                   /* S8 */
    if (flags & 0x10) {
        mmo_get_s32le(&r);                /* S32LE */
        char sink[2];
        mmo_get_utf16_nt(&r, sink, sizeof sink); /* trailing UTF-16 string */
    }
    return r.err ? -1 : 0;
}

int mmo_game_read_gba_move(const u8 *body, size_t n, mmo_gba_move *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    out->entity_id = (u32)mmo_get_s64le(&r);
    out->bank_id = mmo_get_u8(&r);
    out->map_id = mmo_get_u8(&r);
    out->x = mmo_get_u8(&r);
    out->y = mmo_get_u8(&r);
    out->movement_mode = mmo_get_u8(&r);
    out->direction = mmo_get_u8(&r);
    return r.err ? -1 : 0;
}

int mmo_game_read_entity_move(const u8 *body, size_t n, mmo_entity_move *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    out->entity_id = (u32)mmo_get_s64le(&r);
    out->x = mmo_get_s16le(&r);
    out->y = mmo_get_s16le(&r);
    out->direction = mmo_get_u8(&r);
    return r.err ? -1 : 0;
}

int mmo_game_read_face_turn(const u8 *body, size_t n, u32 *out_id, int *out_facing)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    u32 id = (u32)mmo_get_s64le(&r);
    int facing = mmo_get_u8(&r);          /* S8 on the wire, always 0..3 */
    if (r.err)
        return -1;
    *out_id = id;
    *out_facing = facing;
    return 0;
}

/* Regions the server keeps as native DS maps rather than GBA tile blocks
 * (isNdsRegion, common/utils/Regions.kt): an NDS LoadMap body is just the scene
 * triple, a GBA one the full tile block. */
static int load_map_is_nds_region(int region_id)
{
    return region_id == 2 || region_id == 3 || region_id == 4 || region_id == 10;
}

int mmo_game_read_load_map(const u8 *body, size_t n, mmo_load_map *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    int flags = mmo_get_u8(&r);           /* deleteCache=1, reloadPlayer=2 */
    out->delete_cache = (flags & 0x01) != 0;
    out->reload_player = (flags & 0x02) != 0;
    out->region_id = mmo_get_u8(&r);
    out->bank_id = mmo_get_u8(&r);
    out->map_id = mmo_get_u8(&r);
    mmo_get_u8(&r);                        /* reserved(S8=0) */

    out->is_nds = load_map_is_nds_region(out->region_id);
    if (out->is_nds) {
        /* NdsMapData: a reserved S16LE and U8, then lighting/weather/mapType. */
        mmo_get_s16le(&r);
        mmo_get_u8(&r);
        out->lighting = mmo_get_u8(&r);
        out->weather = mmo_get_u8(&r);
        out->map_type = mmo_get_u8(&r);
        return r.err ? -1 : 0;
    }

    /* GbaMapData: dimensions, then the scene, the border tiles, an optional gzip
     * blob, the connection list and an optional trailer. Everything past the
     * scene is consumed to keep the stream framed; only the grid, encounter type
     * and connections are surfaced (a seamless crossing needs the last two). */
    out->width = mmo_get_s32le(&r);
    out->height = mmo_get_s32le(&r);
    mmo_get_s32le(&r);                    /* paletteIdx1 */
    mmo_get_s32le(&r);                    /* paletteIdx2 */
    int border_w = mmo_get_u8(&r);
    int border_h = mmo_get_u8(&r);
    mmo_get_s16le(&r);                    /* unknownShort */
    mmo_get_u8(&r);                       /* unknownByte */
    out->lighting = mmo_get_u8(&r);
    out->weather = mmo_get_u8(&r);
    out->map_type = mmo_get_u8(&r);
    out->encounter_type = mmo_get_u8(&r);
    for (int i = 0; i < border_w * border_h; i++)
        mmo_get_u16le(&r);               /* Tile2D each */
    if (mmo_get_bool(&r)) {              /* optional compressed inner blob */
        s32 sz = mmo_get_s32le(&r);
        for (s32 i = 0; i < sz; i++)
            mmo_get_u8(&r);
    }
    int conns = mmo_get_u8(&r);          /* GbaConnectionListPrefixedU8 */
    out->connection_total = conns;
    for (int i = 0; i < conns; i++) {
        /* ConnectionDirectionCodec writes ordinal+1; normalise back to 0..3. */
        int dir = mmo_get_u8(&r) - 1;
        int off = mmo_get_s32le(&r);
        int tbank = mmo_get_u8(&r);
        int tmap = mmo_get_u8(&r);
        if (i < MMO_MAP_MAX_CONNECTIONS) {
            out->connections[i].direction = dir;
            out->connections[i].offset = off;
            out->connections[i].target_bank = tbank;
            out->connections[i].target_map = tmap;
            out->connection_count = i + 1;
        }
    }
    if (mmo_get_bool(&r)) {              /* optional trailer */
        mmo_get_s64le(&r);
        char sink[2];
        mmo_get_utf16_nt(&r, sink, sizeof sink);
    }
    return r.err ? -1 : 0;
}

int mmo_game_read_map_weather_mode(const u8 *body, size_t n,
                                   int *out_mode, int *out_enabled)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    int mode = (s8)mmo_get_u8(&r);       /* S8 on the wire */
    int enabled = mmo_get_u8(&r) == 1;
    if (r.err)
        return -1;
    *out_mode = mode;
    *out_enabled = enabled;
    return 0;
}

int mmo_game_read_weather_control(const u8 *body, size_t n, int *out_effect_type)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    int effect = (s8)mmo_get_u8(&r);     /* S8 on the wire */
    /* The variant payload depends on the effect type; consume it so the stream
     * stays framed (OverworldWeatherControlPacketCodec). */
    switch (effect) {
    case 0:
        mmo_get_s16le(&r);               /* skyId */
        mmo_get_s16le(&r);               /* skyVariant */
        break;
    case 4:
        mmo_get_s16le(&r);               /* particleId */
        mmo_get_s16le(&r);               /* particleVariant */
        mmo_get_u32le(&r);               /* paramA (F32LE) */
        mmo_get_u32le(&r);               /* paramB */
        mmo_get_u32le(&r);               /* paramC */
        mmo_get_u32le(&r);               /* paramD */
        mmo_get_s16le(&r);               /* duration */
        break;
    case 5:
        mmo_get_s16le(&r);               /* duration */
        break;
    default:
        break;                           /* no variant payload */
    }
    if (r.err)
        return -1;
    *out_effect_type = effect;
    return 0;
}

int mmo_game_read_entity_leave(const u8 *body, size_t n, u32 *out_id)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    u32 id = (u32)mmo_get_s64le(&r);
    if (r.err)
        return -1;
    *out_id = id;
    return 0;
}

int mmo_game_read_entity_despawn(const u8 *body, size_t n, u32 *out_id)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    mmo_get_u8(&r);                       /* reserved(byte=0) */
    u32 id = (u32)(u16)mmo_get_s16le(&r);
    if (r.err)
        return -1;
    *out_id = id;
    return 0;
}

/* BattleFieldStatePacketCodec header: a fixed lead-in, the backdrop byte, a
 * second fixed block, then the OpposingSide byte. Both constants are validated so
 * a body that is not this packet traps rather than reporting a bogus side. */
static const u8 kBattleHead[5] = { 0x02, 0x00, 0x00, 0x00, 0x00 };
static const u8 kBattleAfterBackground[17] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x16, 0x00, 0x00, 0x00
};

int mmo_game_read_battle_field_state(const u8 *body, size_t n,
                                     mmo_battle_field_state *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    u8 head[5], after[17];
    mmo_get_bytes(&r, head, sizeof head);
    int background = mmo_get_u8(&r);
    mmo_get_bytes(&r, after, sizeof after);
    int opposing = mmo_get_u8(&r);
    if (r.err)
        return -1;
    if (memcmp(head, kBattleHead, sizeof head) != 0 ||
        memcmp(after, kBattleAfterBackground, sizeof after) != 0)
        return -1;
    if (opposing != MMO_BATTLE_OPPOSING_WILD && opposing != MMO_BATTLE_OPPOSING_TRAINER)
        return -1;

    out->opposing = opposing;
    out->wild = (opposing == MMO_BATTLE_OPPOSING_WILD);
    out->background = background;
    return 0;
}

int mmo_game_read_local_player_state(const u8 *body, size_t n,
                                     mmo_local_player_state *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    out->region = mmo_get_u8(&r);
    out->map_id = (u16)mmo_get_s16le(&r);
    mmo_get_u32le(&r);                    /* moveSpeed (F32LE) */
    out->x = mmo_get_s16le(&r);
    out->y = mmo_get_s16le(&r);
    out->z = mmo_get_s16le(&r);
    out->money = mmo_get_s32le(&r);
    out->gender = mmo_get_u8(&r);
    mmo_get_s16le(&r);                    /* skinTone */
    mmo_get_s16le(&r);                    /* hairColor */
    mmo_get_u32le(&r);                    /* playtime (F64LE) low word */
    mmo_get_u32le(&r);                    /* playtime (F64LE) high word */
    mmo_get_u8(&r);                       /* packed flags byte */

    /* partyDex: a U16LE-prefixed S16LE list. Keep the first MMO_WS_PARTY_MAX and
     * record the true on-wire length. */
    int party = mmo_get_u16le(&r);
    out->party_total = party;
    for (int i = 0; i < party; i++) {
        u16 dex = (u16)mmo_get_s16le(&r);
        if (i < MMO_WS_PARTY_MAX) {
            out->party_dex[i] = dex;
            out->party_count = i + 1;
        }
    }
    /* partyForms: a U8-prefixed S8 list (consumed). */
    int forms = mmo_get_u8(&r);
    for (int i = 0; i < forms; i++)
        mmo_get_u8(&r);
    /* pokedexSeen then pokedexCaught: U16LE-prefixed S16LE lists (consumed). */
    for (int pass = 0; pass < 2; pass++) {
        int cnt = mmo_get_u16le(&r);
        for (int i = 0; i < cnt; i++)
            mmo_get_s16le(&r);
    }
    /* badges: a U8-prefixed S16LE list. */
    int badges = mmo_get_u8(&r);
    out->badge_count = badges;
    for (int i = 0; i < badges; i++)
        mmo_get_s16le(&r);
    /* variables: a U16LE-prefixed list of (key S8, value S16LE). The key is the
     * GBA var offset (gbaVar - 0x4000); keep the first MMO_WS_VAR_MAX. */
    int vars = mmo_get_u16le(&r);
    out->var_count = vars;
    for (int i = 0; i < vars; i++) {
        u8  key = mmo_get_u8(&r);
        s16 val = mmo_get_s16le(&r);
        if (i < MMO_WS_VAR_MAX) {
            out->var_key[i] = key;
            out->var_val[i] = val;
            out->var_stored = i + 1;
        }
    }
    return r.err ? -1 : 0;
}

int mmo_game_read_story_flag(const u8 *body, size_t n,
                             int *out_region, int *out_flag_id, int *out_enabled)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    int region = mmo_get_u8(&r);
    int flag_id = (u16)mmo_get_s16le(&r);
    int enabled = mmo_get_s16le(&r) != 0;
    if (r.err)
        return -1;
    if (out_region)  *out_region = region;
    if (out_flag_id) *out_flag_id = flag_id;
    if (out_enabled) *out_enabled = enabled;
    return 0;
}

int mmo_game_read_world_flag_reset(const u8 *body, size_t n,
                                   u8 *blocks, int block_cap,
                                   int *lens, int group_cap, int *count)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    int groups = mmo_get_u8(&r);          /* listPrefixed(U8) */
    if (r.err)
        return -1;
    if (groups > group_cap)
        return -1;                        /* more groups than we hold: trap loudly */

    int got = 0;
    for (int i = 0; i < groups; i++) {
        u8 comp[512];
        int glen = mmo_get_u16le(&r);     /* bytesPrefixed(U16LE) */
        if (r.err)
            return -1;
        if (glen > (int)sizeof comp)
            return -1;                    /* compressed group over comp[]: trap loudly */
        mmo_get_bytes(&r, comp, (size_t)glen);
        if (r.err)
            return -1;
        u8 *blk = blocks + (size_t)i * block_cap;
        if (glen == 0) {
            lens[i] = 0;                  /* empty group -> empty flag block */
        } else {
            size_t dl = mmo_inflate_zlib(comp, (size_t)glen, blk, (size_t)block_cap);
            if (dl == (size_t)-1)
                return -1;
            lens[i] = (int)dl;
        }
        got = i + 1;
    }
    if (count)
        *count = got;
    return r.err ? -1 : 0;
}

int mmo_game_read_item_stacks(const u8 *body, size_t n,
                              mmo_item_stack *out, int cap, int *total)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    mmo_get_u8(&r);                       /* side */
    mmo_get_u8(&r);                       /* replace */
    int count = mmo_get_u16le(&r);
    if (total)
        *total = count;

    int stored = 0;
    for (int i = 0; i < count; i++) {
        /* BattlePartyPokemonCodec: a flags byte gates the optional fields.
         * itemStacksPacket writes slot 0, partyIndex -1 and no status, so flags is
         * always 0 for a real bag stack — but the conditional fields are consumed
         * so a fuller record still lands on the right bytes. */
        int flags = mmo_get_u8(&r);
        mmo_get_s64le(&r);                /* entityId (the stack object id) */
        if (flags & 0x01)
            mmo_get_s64le(&r);
        u16 item_id = (u16)mmo_get_s16le(&r);   /* frontSprite = item id */
        int quantity = (u16)mmo_get_s16le(&r);  /* backSprite  = quantity */
        mmo_get_u8(&r);                   /* side */
        if (flags & 0x02)
            mmo_get_u8(&r);
        if (flags & 0x04)
            mmo_get_u8(&r);               /* slot */
        if (flags & 0x08)
            mmo_get_u8(&r);               /* partyIndex */
        if (flags & 0x10) {              /* status effect */
            mmo_get_s32le(&r);
            mmo_get_u8(&r);
            mmo_get_u8(&r);
        }
        if (r.err)
            break;
        if (stored < cap) {
            out[stored].item_id = item_id;
            out[stored].quantity = quantity;
            stored++;
        }
    }
    return r.err ? -1 : stored;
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
