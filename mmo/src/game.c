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

int mmo_game_write_pokemon_move(mmo_wbuf *w, const mmo_pokemon_move *moves,
                                int count)
{
    if (!moves || count <= 0 || count > MMO_POKEMON_MOVE_MAX)
        return -1;
    for (int i = 0; i < count; i++) {
        if (moves[i].from_slot < 0 || moves[i].to_slot < 0)
            return -1;
        /* The game client drops a batch whose pair does not move anything rather
         * than sending a no-op, so a request that names one slot twice is a
         * caller's mistake and is refused here for the same reason. */
        if (moves[i].from_container == moves[i].to_container &&
            moves[i].from_slot == moves[i].to_slot)
            return -1;
    }
    mmo_put_u8(w, (u8)count);
    for (int i = 0; i < count; i++) {
        mmo_put_u8(w, moves[i].from_container);
        mmo_put_s16le(w, moves[i].from_slot);
        mmo_put_u8(w, moves[i].to_container);
        mmo_put_s16le(w, moves[i].to_slot);
    }
    return 0;
}

int mmo_game_read_move_learn(const u8 *body, size_t n, mmo_move_learn *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    s64 monster_id = mmo_get_s64le(&r);
    /* The slot is signed: -1 is "there was no room", not slot 255. */
    int slot = (s8)mmo_get_u8(&r);
    int move_id = mmo_get_s16le(&r);
    if (r.err)
        return -1;
    if (out) {
        out->monster_id = monster_id;
        out->slot = slot;
        out->move_id = move_id;
    }
    return 0;
}

int mmo_game_write_move_learn_reply(mmo_wbuf *w, s64 monster_id, int slot,
                                    int move_id)
{
    if (slot != MMO_MOVE_LEARN_NO_SLOT && (slot < 0 || slot >= MMO_MOVE_SLOTS))
        return -1;
    mmo_put_s64le(w, monster_id);
    mmo_put_u8(w, (u8)(s8)slot);
    mmo_put_s16le(w, (s16)move_id);
    return 0;
}

int mmo_game_read_evolution(const u8 *body, size_t n, mmo_evolution *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    s64 monster_id = mmo_get_s64le(&r);
    int species = mmo_get_s16le(&r);
    /* The game client compares the byte against 1 rather than testing it, so a
     * value that is neither 0 nor 1 reads as "not cancelable" there too. */
    int cancelable = mmo_get_u8(&r) == 1;
    if (r.err)
        return -1;
    if (out) {
        out->monster_id = monster_id;
        out->species = species;
        out->cancelable = cancelable;
    }
    return 0;
}

int mmo_game_write_evolution_reply(mmo_wbuf *w, s64 monster_id, int accepted)
{
    mmo_put_s64le(w, monster_id);
    mmo_put_u8(w, accepted ? 1 : 0);
    return 0;
}

int mmo_game_read_incubators(const u8 *body, size_t n, mmo_incubators *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    int total = mmo_get_u8(&r);
    if (r.err)
        return -1;
    out->total = total;
    for (int i = 0; i < total; i++) {
        /* The game client reads the id at full width and throws it away, so it is
         * kept here rather than named. */
        s64 id = mmo_get_s64le(&r);
        int uses = mmo_get_s16le(&r);
        if (r.err)
            return -1;
        if (out->count < MMO_INCUBATOR_SLOTS_MAX) {
            out->slot[out->count].id = id;
            out->slot[out->count].uses_left = uses;
            out->count++;
        }
    }
    out->trailing = (int)mmo_rbuf_remaining(&r);
    return 0;
}

int mmo_game_read_breeding_forecast(const u8 *body, size_t n,
                                    mmo_breeding_forecast *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    out->parent[0] = mmo_get_s64le(&r);
    out->parent[1] = mmo_get_s64le(&r);
    out->has_preview = mmo_get_u8(&r) == 1;
    if (r.err)
        return -1;
    if (!out->has_preview) {
        /* A pairing the server will not breed stops here: the game client draws
         * "these two can not be bred together" and reads nothing further. */
        out->trailing = (int)mmo_rbuf_remaining(&r);
        return 0;
    }

    out->species = mmo_get_s16le(&r);
    out->form = (s8)mmo_get_u8(&r);

    int stats = mmo_get_u8(&r);
    if (r.err)
        return -1;
    out->stat_total = stats;
    for (int i = 0; i < stats; i++) {
        mmo_breed_stat st;
        memset(&st, 0, sizeof st);
        st.guaranteed = mmo_get_u8(&r) == 1;
        st.item_id = mmo_get_s16le(&r);
        int outcomes = mmo_get_u8(&r);
        if (r.err)
            return -1;
        st.outcome_total = outcomes;
        for (int j = 0; j < outcomes; j++) {
            int value = (s8)mmo_get_u8(&r);
            u32 bits = mmo_get_u32le(&r);
            s32 label = mmo_get_s32le(&r);
            if (r.err)
                return -1;
            if (st.outcome_count < MMO_BREED_CONTRIB_MAX) {
                float chance;
                memcpy(&chance, &bits, sizeof chance);
                st.outcome[st.outcome_count].value = value;
                st.outcome[st.outcome_count].chance = chance;
                st.outcome[st.outcome_count].label = label;
                st.outcome_count++;
            }
        }
        if (out->stat_count < MMO_BREED_STATS_MAX)
            out->stat[out->stat_count++] = st;
    }

    int shinies = mmo_get_u8(&r);
    if (r.err)
        return -1;
    out->shininess_total = shinies;
    for (int i = 0; i < shinies; i++) {
        int kind = (s8)mmo_get_u8(&r);
        if (r.err)
            return -1;
        if (out->shininess_count < MMO_BREED_SHININESS_MAX)
            out->shininess[out->shininess_count++] = kind;
    }

    /* The moves come as two runs of the same length, not as pairs: every move id
     * first, then every source byte. */
    int moves = mmo_get_u8(&r);
    if (r.err)
        return -1;
    out->move_total = moves;
    for (int i = 0; i < moves; i++) {
        int id = mmo_get_s16le(&r);
        if (r.err)
            return -1;
        if (i < MMO_BREED_MOVES_MAX) {
            out->move_id[i] = id;
            out->move_count = i + 1;
        }
    }
    for (int i = 0; i < moves; i++) {
        int src = (s8)mmo_get_u8(&r);
        if (r.err)
            return -1;
        if (i < MMO_BREED_MOVES_MAX)
            out->move_source[i] = src;
    }

    /* The game client reads this as an index into a three-entry table and falls
     * back to the last entry for anything outside it. */
    int ot = (s8)mmo_get_u8(&r);
    out->ot = (ot >= MMO_BREED_OT_SELF && ot <= MMO_BREED_OT_UNKNOWN)
                  ? ot : MMO_BREED_OT_UNKNOWN;
    out->nature = mmo_get_s16le(&r);
    out->gender_selectable = mmo_get_u8(&r) == 1;
    out->gender_cost[0] = mmo_get_s32le(&r);
    out->gender_cost[1] = mmo_get_s32le(&r);
    if (r.err)
        return -1;
    out->trailing = (int)mmo_rbuf_remaining(&r);
    return 0;
}

int mmo_game_write_breeding_assign(mmo_wbuf *w, s64 own_id, s64 partner_id,
                                   int gender)
{
    if (gender < MMO_BREED_GENDER_ANY || gender > MMO_BREED_GENDER_SECOND)
        return -1;
    mmo_put_s64le(w, own_id);
    mmo_put_s64le(w, partner_id);
    mmo_put_u8(w, (u8)(s8)gender);
    return 0;
}

int mmo_game_write_breeding_submit(mmo_wbuf *w, int session,
                                   const s64 parent[MMO_BREED_PARENTS],
                                   int gender, int item_key)
{
    if (gender < MMO_BREED_GENDER_ANY || gender > MMO_BREED_GENDER_SECOND)
        return -1;
    mmo_put_u8(w, (u8)session);
    /* No count: the array is written straight out and the server takes its length
     * from what is left after the two trailing bytes. */
    for (int i = 0; i < MMO_BREED_PARENTS; i++)
        mmo_put_s64le(w, parent[i]);
    mmo_put_u8(w, (u8)gender);
    mmo_put_u8(w, (u8)(s8)item_key);
    return 0;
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

/* Read a SkinSet: a U8 regionSelectionIndex, a U16LE slot mask, then one U16LE
 * compressed word (type in bits 0-9, colour in bits 10-15) per populated slot.
 *
 * There are twelve cosmetic slots, so only mask bits 0-11 select a word. Bit 15
 * is a flag rather than a slot: when it is set, each word is followed by one
 * more byte, an override the retail client prefers to the word's own type when
 * it is nonzero. Consuming those bytes is not optional — a reader that skips
 * them finishes the skin block short and reads the name out of the middle of it.
 *
 * The cosmetic values themselves do not map to the DS engine's fixed trainer
 * models, so they are consumed but not kept; *region and the populated-slot
 * count are the only summary the client has a use for. Sets r->err on truncation. */
#define SKIN_SLOT_MASK 0x0FFFu            /* twelve cosmetic slots */
#define SKIN_HAS_OVERRIDES 0x8000u        /* one extra byte per populated slot */
static void read_skin_set(mmo_rbuf *r, int *region, int *count)
{
    *region = mmo_get_u8(r);              /* regionSelectionIndex */
    u16 mask = (u16)(mmo_get_u8(r) | (mmo_get_u8(r) << 8)); /* U16LE slot mask */
    int overrides = (mask & SKIN_HAS_OVERRIDES) != 0;
    u16 slots = (u16)(mask & SKIN_SLOT_MASK);
    int c = 0;
    while (slots) {
        mmo_get_u8(r);                    /* U16LE compressed skin, low byte */
        mmo_get_u8(r);                    /* ... high byte */
        if (overrides)
            mmo_get_u8(r);                /* per-slot override */
        slots &= (u16)(slots - 1);        /* clear lowest set bit */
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
    out->gender = mmo_get_u8(&r);
    read_skin_set(&r, &out->skin_region, &out->skin_count);
    mmo_get_utf16_nt(&r, out->name, sizeof out->name);
    out->region_id = mmo_get_u8(&r);
    out->bank_id = mmo_get_u8(&r);
    out->map_id = mmo_get_u8(&r);
    out->x = mmo_get_s16le(&r);
    out->y = mmo_get_s16le(&r);
    out->z = mmo_get_u8(&r);

    int heading = mmo_get_u8(&r);
    out->facing = heading & 0x03;
    out->facing_flag = (heading & 0x08) != 0;
    out->status_flags = mmo_get_u8(&r);
    out->entity_state = mmo_get_u8(&r);

    /* The flags byte and its conditional trailer. Only 0x04 (a follower) is ever
     * set by this server, but the other bits are read so a fuller packet still
     * decodes to its true end rather than leaving stray bytes the next reader
     * would misalign on. */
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
    if (flags & 0x10)
        mmo_get_utf16_nt(&r, out->name_prefix, sizeof out->name_prefix);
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
    out->dir_flags = mmo_get_u8(&r);
    out->direction = out->dir_flags & 0x03;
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
    out->dir_flags = mmo_get_u8(&r);
    out->direction = out->dir_flags & 0x03;
    return r.err ? -1 : 0;
}

int mmo_game_read_entity_snap(const u8 *body, size_t n, mmo_entity_snap *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    out->entity_id = (u32)mmo_get_s64le(&r);
    out->region_id = mmo_get_u8(&r);
    out->bank_id = mmo_get_u8(&r);
    out->map_id = mmo_get_u8(&r);
    out->x = mmo_get_s16le(&r);
    out->y = mmo_get_s16le(&r);
    out->movement_mode = mmo_get_u8(&r);
    out->dir_flags = mmo_get_u8(&r);
    out->direction = out->dir_flags & 0x03;
    return r.err ? -1 : 0;
}

int mmo_game_read_face_turn(const u8 *body, size_t n, u32 *out_id, int *out_facing)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    u32 id = (u32)mmo_get_s64le(&r);
    int facing = (s8)mmo_get_u8(&r);      /* signed: -1 means "face the player" */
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
        /* NdsMapData: an unnamed halfword, then a U8-prefixed list of halfword
         * pairs, then lighting/weather/mapType. The count is a count — an empty
         * list is the only shape that has ever been sent, which is why it read as
         * a second reserved byte. */
        out->nds_unknown = mmo_get_s16le(&r);
        int pairs = mmo_get_u8(&r);
        out->nds_pair_count = pairs;
        for (int i = 0; i < pairs; i++) {
            mmo_get_u16le(&r);
            mmo_get_u16le(&r);
        }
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

/* The side byte is optional: it rides behind a bit in the presence word, and the
 * presence word sits behind two variable-length lists. Walking to it is the only
 * way to read it — its offset is fixed only for the one shape the server sends. */
#define MMO_BATTLE_PRESENT_SIDE 0x02

int mmo_game_read_battle_field_state(const u8 *body, size_t n,
                                     mmo_battle_field_state *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    /* The fixed lead-in: seven bytes, an int and a short. Only the backdrop at
     * offset 5 is named; the rest are enum selectors and ids whose meanings are
     * not established, so they are consumed and not surfaced. */
    for (int i = 0; i < 5; i++)
        mmo_get_u8(&r);
    int background = mmo_get_u8(&r);
    mmo_get_u8(&r);
    mmo_get_s32le(&r);
    mmo_get_s16le(&r);
    mmo_get_u8(&r);                       /* a second side-ish enum, unread */
    mmo_get_u8(&r);
    mmo_get_u8(&r);

    /* The field descriptor: a tag byte and a U8-prefixed list of ten-byte rows. */
    mmo_get_u8(&r);
    int rows = mmo_get_u8(&r);
    for (int i = 0; i < rows; i++)
        for (int j = 0; j < 10; j++)
            mmo_get_u8(&r);

    /* A U8-prefixed list of monster blocks. Nothing here can walk one yet, so a
     * non-empty list traps rather than reading the presence word off a guess. */
    int mons = mmo_get_u8(&r);
    if (r.err || mons != 0)
        return -1;

    s32 present = mmo_get_s32le(&r);
    if (r.err || !(present & MMO_BATTLE_PRESENT_SIDE))
        return -1;                        /* no side byte in this shape */
    int opposing = mmo_get_u8(&r);
    if (r.err)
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
    /* variables: a U16LE-prefixed list of (key S16LE, value S8). The key is the
     * GBA var offset (gbaVar - 0x4000); keep the first MMO_WS_VAR_MAX. */
    int vars = mmo_get_u16le(&r);
    out->var_count = vars;
    for (int i = 0; i < vars; i++) {
        u16 key = (u16)mmo_get_s16le(&r);
        s8  val = (s8)mmo_get_u8(&r);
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
            /* Inside the stream: a big-endian U16 bit-array length, that many
             * bytes of flag bits, then a U8 count of keyed 32-bit flag words,
             * each a big-endian S16 key and S32 value. Only the bit array is
             * modelled; the words are walked so a block that does not cross to
             * its exact end is refused rather than read at a stale offset. */
            if (dl < 3)
                return -1;
            size_t blen = ((size_t)blk[0] << 8) | blk[1];
            if (blen + 3 > dl)
                return -1;
            size_t words = blk[2 + blen];
            if (2 + blen + 1 + words * 6 != dl)
                return -1;
            memmove(blk, blk + 2, blen);
            lens[i] = (int)blen;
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

/* The record's own trailing list is sized from a *signed* byte on the client
 * side (`new QB[get()]`), so a length with the top bit set is a negative array
 * size there: the exception it throws leaves the character stuck on the loading
 * screen. A body that would do that is refused here rather than decoded into
 * something the client could never read.
 *
 * The container's record count is not the same read — it is `get() & 255`, so
 * the client accepts up to 255 records in one container packet, which is how a
 * 660-slot PC arrives at all. Only the trailing list is capped. */
#define MMO_MON_TAIL_MAX  127
#define MMO_MON_LIST_MAX  255

/* Walk one monster record, the way the client's own reader walks it. Every field
 * is crossed at its own width — the ones without an established meaning too,
 * since the point of the walk is to end exactly where the client ends. Returns 0,
 * or -1 on a record the client could not read. */
static int read_monster(mmo_rbuf *r, mmo_monster *out)
{
    memset(out, 0, sizeof *out);
    out->id = mmo_get_s64le(r);
    /* A flagged second id, never set in a capture; nothing follows when clear. */
    if (mmo_get_u8(r) == 1)
        mmo_get_s64le(r);
    mmo_get_u8(r);                        /* a four-valued enum, zero everywhere */
    out->owner_id = mmo_get_s64le(r);
    mmo_get_s64le(r);                     /* a second owner id, read and discarded */
    out->container = mmo_get_u8(r);
    out->slot = mmo_get_s16le(r);
    out->dex_id = mmo_get_u16le(r);
    out->seed = mmo_get_s32le(r);
    mmo_get_s64le(r);                     /* a third owner id */
    mmo_get_utf16_nt(r, out->ot, sizeof out->ot);
    mmo_get_utf16_nt(r, out->nickname, sizeof out->nickname);
    mmo_get_u8(r);
    mmo_get_u8(r);
    out->level = mmo_get_u8(r);
    out->hp = mmo_get_s16le(r);
    mmo_get_s16le(r);
    out->xp = mmo_get_s32le(r);
    /* Two bits per move slot: the PP Ups applied to it. The client's max-PP is
     * `base + floor(base * 0.2 * ups)`, so the moves cannot be shown at their
     * real PP without this byte. */
    int pp_ups = mmo_get_u8(r);
    for (int i = 0; i < MMO_MON_MOVES; i++)
        out->move_pp_up[i] = (u8)((pp_ups >> (i * 2)) & 3);
    out->friendship = (u16)mmo_get_s16le(r);
    for (int i = 0; i < MMO_MON_MOVES; i++)
        out->move_id[i] = mmo_get_u16le(r);
    for (int i = 0; i < MMO_MON_MOVES; i++)
        out->move_pp[i] = mmo_get_u8(r);
    for (int i = 0; i < MMO_MON_MOVES; i++)
        mmo_get_s16le(r);                 /* a second per-move word */
    for (int i = 0; i < MMO_MON_STATS; i++)
        out->ev[i] = mmo_get_u8(r);
    for (int i = 0; i < 9; i++)
        mmo_get_u8(r);
    mmo_get_s32le(r);
    mmo_get_u8(r);
    out->form = mmo_get_u8(r);            /* the client pairs it with the dex id */
    out->iv_bits = mmo_get_s32le(r);
    for (int i = 0; i < MMO_MON_STATS; i++)
        out->iv[i] = (u8)((out->iv_bits >> (i * 5)) & 31);
    out->ability_slot = mmo_get_u8(r);
    mmo_get_s64le(r);
    out->rarity = mmo_get_u16le(r);
    out->caught_at = mmo_get_s32le(r);
    /* A halfword whose low byte is the egg flag; the rest is zero everywhere. */
    out->egg = (mmo_get_u16le(r) & 1) != 0;
    mmo_get_u8(r);                        /* an optional id, absent when negative */
    mmo_get_u8(r);
    int tail = mmo_get_u8(r);             /* a trailing byte list, empty in captures */
    if (tail > MMO_MON_TAIL_MAX)
        return -1;
    for (int i = 0; i < tail; i++)
        mmo_get_u8(r);
    if (r->err)
        return -1;

    /* Derived after the walk, because the client derives them after it too: the
     * nature is the seed reduced mod the nature table, and a hidden ability slot
     * is only kept where the client keeps it — with the hidden-ability rarity bit
     * set, or in one of the containers that hold battle monsters. */
    out->nature = (int)(((u32)out->seed) % MMO_MON_NATURES);
    if (out->ability_slot == MMO_ABILITY_SLOT_HIDDEN &&
        !(out->rarity & MMO_RARITY_HIDDEN_ABILITY) &&
        (out->container < 0 || out->container > 15 ||
         !((MMO_CONTAINER_HIDDEN_OK >> out->container) & 1)))
        out->ability_slot = 0;
    return 0;
}

int mmo_game_read_pokemon_container(const u8 *body, size_t n,
                                    mmo_pokemon_container *out,
                                    mmo_monster *mons, int cap)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    memset(out, 0, sizeof *out);
    out->container = mmo_get_u8(&r);
    int flags = mmo_get_u8(&r);
    out->has_change = (flags & 0x01) != 0;
    out->deleted = (flags & 0x02) != 0;
    if (r.err)
        return -1;
    if (out->deleted) {
        /* A delete drops the container and stops the reader there: no word, no
         * count, no records. */
        out->trailing = (int)mmo_rbuf_remaining(&r);
        return 0;
    }
    if (flags & 0x04) {
        out->has_unknown_word = 1;
        out->unknown_word = mmo_get_u16le(&r);
    }
    int total = mmo_get_u8(&r);
    if (r.err || total > MMO_MON_LIST_MAX)
        return -1;
    out->total = total;
    for (int i = 0; i < total; i++) {
        mmo_monster m;
        if (read_monster(&r, &m) != 0)
            return -1;
        if (out->count < cap)
            mons[out->count++] = m;
    }
    out->trailing = (int)mmo_rbuf_remaining(&r);
    return 0;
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
