/*
 * hud_channel.h — structured records for the host-drawn second screen.
 *
 * WHY A FOURTH PAGE. The frame page (view_channel.h) is the engine's contract,
 * asserted field for field by `make viewcheck`; nothing new may be added to it,
 * and PLATREVAMP_VIEW_HD_MAX must stay equal to PC_VIEW_HD_MAX or the pixel arrays
 * write keys and audio. The modern panel needs the six Poketch apps as records
 * a 4K window can draw, not as the 10 x 24 grids the in-guest device already
 * paints, and it needs a way for the window to ask the guest to switch app,
 * scroll, compose, or fold. That cannot ride .status (one writer, no reply) or
 * .text (characters only).
 *
 * So: "<frame channel>.hud", created by the GAME because the game is the only
 * party that knows what the lower screen currently is, read by the window, with
 * a command ring the other way. Headless runs never open it; they keep the
 * engine Poketch. A window that finds no page presents guest pixels, which is
 * every screenshot pin and every run that has not got this far.
 *
 * THE SNAPSHOT IS SEQLOCKED, like .status, because a chat line torn across two
 * publishes is a sentence that never happened. The ROM-font atlas is written
 * once, then font_ready is published in the snapshot; a reader copies the atlas
 * after seeing that flag and never again.
 *
 * THE COMMAND RING IS .text's DISCIPLINE. The window owns `cmd_head`; the game
 * owns its tail in its own memory. One writer, one word. Kind in the high byte,
 * a sign-extended 24-bit argument in the rest.
 *
 * ALL FIELDS ARE FIXED-WIDTH, for the reason the other three pages' are: the
 * game is -m32 and the window is 64-bit. tests/hud_channel_test.c holds the
 * layout.
 */

#ifndef PLATREVAMP_HUD_CHANNEL_H
#define PLATREVAMP_HUD_CHANNEL_H

#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLATREVAMP_HUD_MAGIC   0x4F4D4855u /* 'OMHU' */
#define PLATREVAMP_HUD_VERSION 6u
#define PLATREVAMP_HUD_SUFFIX  ".hud"

#define PLATREVAMP_HUD_LOWER_POKETCH 0u
#define PLATREVAMP_HUD_LOWER_GUEST   1u

#define PLATREVAMP_HUD_APP_CHAT    0u
#define PLATREVAMP_HUD_APP_FRIENDS 1u
#define PLATREVAMP_HUD_APP_GUILD   2u
#define PLATREVAMP_HUD_APP_MAP     3u
#define PLATREVAMP_HUD_APP_PARTY   4u
#define PLATREVAMP_HUD_APP_NET     5u
#define PLATREVAMP_HUD_APP_N       6u

/* Wire chat types (game.h MMO_CHAT_*), repeated so the window need not compile
 * against the client's headers. tests/hud_channel_test.c holds them equal. */
#define PLATREVAMP_HUD_CHAT_NORMAL  0u
#define PLATREVAMP_HUD_CHAT_SHOUT   3u
#define PLATREVAMP_HUD_CHAT_WHISPER 4u
#define PLATREVAMP_HUD_CHAT_TRADE   5u
#define PLATREVAMP_HUD_CHAT_GLOBAL  6u
#define PLATREVAMP_HUD_CHAT_CHANNEL 7u
#define PLATREVAMP_HUD_CHAT_TEAM    8u
#define PLATREVAMP_HUD_CHAT_LINK    9u
#define PLATREVAMP_HUD_CHAT_SYSTEM  16u
#define PLATREVAMP_HUD_CHAT_NOTICE  17u
#define PLATREVAMP_HUD_CHAT_BATTLE  18u

#define PLATREVAMP_HUD_NAME    24
/* Holds the client's whole 128-byte chat line; at 80 the page was a third
 * truncation on top of the wire's and the window could never show what the
 * server actually said. */
#define PLATREVAMP_HUD_TEXT    136
#define PLATREVAMP_HUD_MOTD    128
#define PLATREVAMP_HUD_TAG     8
#define PLATREVAMP_HUD_REASON  128
#define PLATREVAMP_HUD_BATTLE  64
#define PLATREVAMP_HUD_CHAT_N  64
#define PLATREVAMP_HUD_FRIEND_N 64
#define PLATREVAMP_HUD_MEMBER_N 64
#define PLATREVAMP_HUD_PEER_N  16
#define PLATREVAMP_HUD_PARTY_N 6
/* Nameplates the window paints over the world. Twelve is the visible-crowd
 * ceiling (ENGINE_LIMITS 15) with a little room; a plate past this many is not
 * drawn rather than drawn somewhere wrong. */
#define PLATREVAMP_HUD_PLATE_N 16
/* Objective rows for the instance window (s2c 0xD3/0xD4). Retail's own
 * tracker is a table of a handful of rows; sixteen is past anything the
 * store has been seen to hold, and a row past this many is dropped rather
 * than drawn somewhere wrong. */
#define PLATREVAMP_HUD_OBJECTIVE_N 16

#define PLATREVAMP_HUD_GLYPHS      509u
#define PLATREVAMP_HUD_CELL        16u
#define PLATREVAMP_HUD_GLYPH_BYTES 128u /* 16 x 16 at 4bpp */
#define PLATREVAMP_HUD_ADVANCE     512u /* 509 used; 512 so the page stays aligned */

#define PLATREVAMP_HUD_CMD_SLOTS 64u

#define PLATREVAMP_HUD_CMD_APP     1u
#define PLATREVAMP_HUD_CMD_SCROLL  2u
#define PLATREVAMP_HUD_CMD_COMPOSE 3u
#define PLATREVAMP_HUD_CMD_PANEL   4u
/* Open one of the engine's own screens. The window's HUD bar is retail's
 * (bottom right, ten buttons); five of those buttons name a screen the
 * pokeplatinum port already draws, so the window asks for it rather than
 * growing a second bag. The argument is one of PLATREVAMP_HUD_SCREEN_*. */
#define PLATREVAMP_HUD_CMD_SCREEN  5u
/* Act on a player by name — the window's frames raise retail's player menu
 * (Challenge, Whisper, Trade, ...) and the pick runs through the guest's own
 * action layer (platrevamp_player.c), which is the half that holds the wire.
 * The argument packs the verb in bits 8.. and the name's slot in the low
 * byte; the name rides cmd_name[slot], written by the window before the
 * command word is published (same single-writer discipline: slot = the
 * command's own ring position, so a name is never overwritten before its
 * command has been consumed by a guest that is keeping up). */
#define PLATREVAMP_HUD_CMD_PLAYER  6u
/* Leave the game back to character select: the guest disconnects politely
 * and re-execs itself with the preset character cleared, so the fresh boot
 * pauses at the lobby. The window asked because retail's Menu > Logout
 * goes exactly there. No argument. */
#define PLATREVAMP_HUD_CMD_LOGOUT  7u
/* Reorder the party: a slot dragged onto another on the strip, retail's own
 * gesture. The argument packs from | to << 8; the guest sends the wire's
 * one move (platrevamp_client_move_pokemon, party to party — an occupied
 * destination swaps), and the party the server sends back is what the
 * strip then draws. */
#define PLATREVAMP_HUD_CMD_PARTY_MOVE 8u
/* The channel a composed line sends on, as a wire chat type
 * (PLATREVAMP_HUD_CHAT_*): the window's active tab picks it, retail's own rule
 * that the tab you are reading is the channel you are speaking on. The guest
 * holds the last one it was told, NORMAL until told anything, and the window
 * re-sends it ahead of every CMD_COMPOSE so a guest that restarted mid-session
 * still agrees with the tab on screen. */
#define PLATREVAMP_HUD_CMD_CHANNEL 9u

#define PLATREVAMP_HUD_ACT_CHALLENGE 0
#define PLATREVAMP_HUD_ACT_WHISPER   1
#define PLATREVAMP_HUD_ACT_TRADE     2
#define PLATREVAMP_HUD_ACT_LINK      3
#define PLATREVAMP_HUD_ACT_FRIEND    4  /* toggles: add when absent, else remove */
#define PLATREVAMP_HUD_ACT_BLOCK     5
#define PLATREVAMP_HUD_ACT_N         6

#define PLATREVAMP_HUD_SCREEN_BAG     0
#define PLATREVAMP_HUD_SCREEN_PARTY   1
#define PLATREVAMP_HUD_SCREEN_DEX     2
#define PLATREVAMP_HUD_SCREEN_TRAINER 3
#define PLATREVAMP_HUD_SCREEN_OPTIONS 4
#define PLATREVAMP_HUD_SCREEN_START   5
/* One party member's status page, the slot in the argument's next byte
 * (screen | slot << 8): the strip's slots are retail's, and a click on one
 * is that monster, not the list. */
#define PLATREVAMP_HUD_SCREEN_SUMMARY 6
#define PLATREVAMP_HUD_SCREEN_N       7

struct platrevamp_hud_chat {
    uint32_t type; /* PLATREVAMP_HUD_CHAT_* */
    char     sender[PLATREVAMP_HUD_NAME];
    char     text[PLATREVAMP_HUD_TEXT];
};

struct platrevamp_hud_party {
    char     name[PLATREVAMP_HUD_NAME];
    uint32_t species;
    uint32_t level;
    uint32_t hp;
    uint32_t max_hp; /* 0 when the wire did not send one */
    uint32_t status;
    uint32_t egg;
};

struct platrevamp_hud_person {
    char     name[PLATREVAMP_HUD_NAME];
    uint32_t online;
};

struct platrevamp_hud_guild {
    char     name[PLATREVAMP_HUD_NAME];
    char     tag[PLATREVAMP_HUD_TAG];
    char     motd[PLATREVAMP_HUD_MOTD];
    uint32_t member_n;
    struct platrevamp_hud_person member[PLATREVAMP_HUD_MEMBER_N];
};

struct platrevamp_hud_map {
    char     region[PLATREVAMP_HUD_NAME];
    char     name[PLATREVAMP_HUD_NAME];
    uint32_t x;
    uint32_t y;
    uint32_t peer_n;
    char     peer[PLATREVAMP_HUD_PEER_N][PLATREVAMP_HUD_NAME];
};

/* One name over one player's head, as the window is to draw it.
 *
 * WHY THE WINDOW DRAWS IT AND NOT THE GAME. A plate used to be painted onto the
 * host surface the port composes each frame, which worked until the internal 3D
 * resolution stopped being 1: at --hd3d 2 and above the port re-composes the
 * 256-column panel from the 2D engine's own recorded state for every pixel the
 * 3D layer is showing at (pc_view.c view_compose_hd -> pc_gpu2d_hd3d_row), and
 * over the world that is all of them -- so the paint was thrown away before the
 * frame was published. The projection is still the game's (it is the only half
 * that has the camera), so the game sends where, and the window sends pixels.
 *
 * `x`/`y` are in the DS's own 256x192 screen space, which is the space the
 * guest's viewport transform answers in whatever the internal resolution or the
 * published width; the window maps them into the rectangle it drew the world
 * into. `y` is the anchor above the head, not the text's top-left. */
struct platrevamp_hud_plate {
    int32_t  x;
    int32_t  y;
    char     name[PLATREVAMP_HUD_NAME];
};

/* One row of retail's instance window: the id / value / count triple s2c
 * 0xD3 and 0xD4 carry. The definition table those ids index (name, type,
 * string id) is not on the wire, so the window shows the id. */
struct platrevamp_hud_objective {
    int32_t id;
    int32_t value;
    int32_t count;
};

struct platrevamp_hud_net {
    uint32_t state;       /* PLATREVAMP_ST_* from status_channel.h */
    int32_t  latency_ms;  /* < 0 = none */
    char     reason[PLATREVAMP_HUD_REASON];
    char     battle[PLATREVAMP_HUD_BATTLE];
};

struct platrevamp_hud_snap {
    uint32_t lower;      /* PLATREVAMP_HUD_LOWER_* */
    uint32_t app;        /* PLATREVAMP_HUD_APP_* */
    uint32_t chat_n;
    uint32_t party_n;
    uint32_t friends_n;
    uint32_t font_ready;
    uint32_t plate_n;
    uint32_t objective_n;
    /* The guest has something of its own over the world -- a message, a menu,
     * a scene. The window's own panel stands aside while this is set: a
     * translucent chat overlay across a dialog box is two programs talking at
     * once, and the guest's is the one being answered. */
    uint32_t guest_busy;
    /* This save owns a Pokedex. A fresh character does not, and retail
     * disables the button rather than opening a screen that cannot exist;
     * the window needs the fact to draw the same refusal. (The party's is
     * party_n.) */
    uint32_t has_dex;
    struct platrevamp_hud_chat   chat[PLATREVAMP_HUD_CHAT_N];
    struct platrevamp_hud_party  party[PLATREVAMP_HUD_PARTY_N];
    struct platrevamp_hud_person friends[PLATREVAMP_HUD_FRIEND_N];
    struct platrevamp_hud_guild  guild;
    struct platrevamp_hud_map    map;
    struct platrevamp_hud_net    net;
    struct platrevamp_hud_plate  plate[PLATREVAMP_HUD_PLATE_N];
    struct platrevamp_hud_objective objective[PLATREVAMP_HUD_OBJECTIVE_N];
    uint32_t composing;
    char     compose[PLATREVAMP_HUD_TEXT];
    /* The whisper's target while the open compose is one (retail's whisper
     * prefills the chat line with its recipient); empty for plain chat. */
    char     compose_to[PLATREVAMP_HUD_NAME];
};

struct platrevamp_hud_font {
    uint32_t glyph_n;
    uint32_t cell;
    uint8_t  gfx[PLATREVAMP_HUD_GLYPHS][PLATREVAMP_HUD_GLYPH_BYTES];
    uint8_t  advance[PLATREVAMP_HUD_ADVANCE];
};

struct platrevamp_hud_shm {
    uint32_t magic;
    uint32_t version;
    volatile uint32_t writer;
    volatile uint32_t seq;
    struct platrevamp_hud_snap snap;
    struct platrevamp_hud_font font;
    volatile uint32_t cmd_head;
    uint32_t cmd_pad;
    uint32_t cmd[PLATREVAMP_HUD_CMD_SLOTS];
    /* CMD_PLAYER's names, indexed by the slot byte of the command's own
     * argument. Written by the window before the command word, so the
     * ACQUIRE on cmd_head orders both. */
    char     cmd_name[PLATREVAMP_HUD_CMD_SLOTS][PLATREVAMP_HUD_NAME];
};

static inline uint32_t platrevamp_hud_cmd(uint32_t kind, int32_t arg)
{
    return (kind << 24) | ((uint32_t)arg & 0xFFFFFFu);
}

static inline uint32_t platrevamp_hud_cmd_kind(uint32_t e)
{
    return e >> 24;
}

static inline int32_t platrevamp_hud_cmd_arg(uint32_t e)
{
    int32_t a = (int32_t)(e & 0xFFFFFFu);

    if (a & 0x800000)
        a |= (int32_t)~0xFFFFFFu;
    return a;
}

static inline void platrevamp_hud_push(struct platrevamp_hud_shm *h, uint32_t kind,
                                    int32_t arg)
{
    uint32_t head;

    if (h == 0 || h->magic != PLATREVAMP_HUD_MAGIC ||
        h->version != PLATREVAMP_HUD_VERSION)
        return;
    head = h->cmd_head;
    h->cmd[head % PLATREVAMP_HUD_CMD_SLOTS] = platrevamp_hud_cmd(kind, arg);
    __atomic_store_n(&h->cmd_head, head + 1u, __ATOMIC_RELEASE);
}

/* Push CMD_PLAYER: the verb and the name, which rides the slot the command
 * itself lands in. */
static inline void platrevamp_hud_push_player(struct platrevamp_hud_shm *h,
                                           int32_t verb, const char *name)
{
    uint32_t head, slot;
    unsigned i;

    if (h == 0 || name == 0 || h->magic != PLATREVAMP_HUD_MAGIC ||
        h->version != PLATREVAMP_HUD_VERSION)
        return;
    head = h->cmd_head;
    slot = head % PLATREVAMP_HUD_CMD_SLOTS;
    for (i = 0; i < PLATREVAMP_HUD_NAME - 1u && name[i] != '\0'; i++)
        h->cmd_name[slot][i] = name[i];
    h->cmd_name[slot][i] = '\0';
    platrevamp_hud_push(h, PLATREVAMP_HUD_CMD_PLAYER,
                     (int32_t)((uint32_t)verb << 8 | slot));
}

/* A consumed CMD_PLAYER's halves. The name pointer is into the page: copy
 * it before the ring wraps. */
static inline int32_t platrevamp_hud_player_verb(int32_t arg)
{
    return arg >> 8;
}

static inline const char *platrevamp_hud_player_name(
    const struct platrevamp_hud_shm *h, int32_t arg)
{
    return h->cmd_name[((uint32_t)arg & 0xFFu) % PLATREVAMP_HUD_CMD_SLOTS];
}

static inline unsigned platrevamp_hud_read_cmds(const struct platrevamp_hud_shm *h,
                                             uint32_t *tailp, uint32_t *dst,
                                             unsigned max, uint32_t *dropped)
{
    uint32_t head, tail, avail;
    unsigned n = 0;

    if (dropped)
        *dropped = 0;
    if (h == 0 || dst == 0 || tailp == 0)
        return 0;
    if (h->magic != PLATREVAMP_HUD_MAGIC || h->version != PLATREVAMP_HUD_VERSION)
        return 0;

    head = __atomic_load_n(&h->cmd_head, __ATOMIC_ACQUIRE);
    tail = *tailp;
    avail = head - tail;
    if (avail > PLATREVAMP_HUD_CMD_SLOTS) {
        uint32_t lost = avail - PLATREVAMP_HUD_CMD_SLOTS;

        if (dropped)
            *dropped = lost;
        tail += lost;
        avail = PLATREVAMP_HUD_CMD_SLOTS;
    }
    while (n < max && avail > 0) {
        dst[n++] = h->cmd[tail++ % PLATREVAMP_HUD_CMD_SLOTS];
        avail--;
    }
    *tailp = tail;
    return n;
}

static inline void platrevamp_hud_publish_font(struct platrevamp_hud_shm *h,
                                            const struct platrevamp_hud_font *font)
{
    if (h == 0 || font == 0 || h->magic != PLATREVAMP_HUD_MAGIC ||
        h->version != PLATREVAMP_HUD_VERSION)
        return;
    memcpy((void *)&h->font, font, sizeof *font);
    __sync_synchronize();
}

static inline void platrevamp_hud_publish(struct platrevamp_hud_shm *h,
                                       const struct platrevamp_hud_snap *snap)
{
    if (h == 0 || snap == 0 || h->magic != PLATREVAMP_HUD_MAGIC ||
        h->version != PLATREVAMP_HUD_VERSION)
        return;

    __atomic_store_n(&h->seq, h->seq + 1u, __ATOMIC_RELEASE);
    memcpy((void *)&h->snap, snap, sizeof *snap);
    __atomic_store_n(&h->seq, h->seq + 1u, __ATOMIC_RELEASE);
}

static inline int platrevamp_hud_read(const struct platrevamp_hud_shm *h,
                                   struct platrevamp_hud_snap *snap)
{
    unsigned t;

    if (h == 0 || snap == 0)
        return 0;
    if (h->magic != PLATREVAMP_HUD_MAGIC || h->version != PLATREVAMP_HUD_VERSION)
        return 0;

    for (t = 0; t < 16u; t++) {
        uint32_t s0 = h->seq, s1;

        if (s0 & 1u)
            continue;
        __sync_synchronize();
        memcpy(snap, (const void *)&h->snap, sizeof *snap);
        __sync_synchronize();
        s1 = h->seq;
        if (s0 != s1)
            continue;
        return 1;
    }
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_HUD_CHANNEL_H */
