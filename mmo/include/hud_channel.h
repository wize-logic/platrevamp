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
#define PLATREVAMP_HUD_VERSION 15u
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

/* The caps these mirror are counts of UTF-16 code units, not of bytes, so each
 * one is three UTF-8 bytes plus a terminator wide (game.h MMO_TEXT_BYTES). At
 * 24 a 32-character name reached the window as seven, which is the same cut the
 * client's own buffers used to make before it. */
#define PLATREVAMP_HUD_NAME    97
/* Holds the client's whole 128-unit chat line; at 80 the page was a third
 * truncation on top of the wire's and the window could never show what the
 * server actually said. */
#define PLATREVAMP_HUD_TEXT    385
#define PLATREVAMP_HUD_MOTD    385
#define PLATREVAMP_HUD_TAG     25
#define PLATREVAMP_HUD_REASON  128
#define PLATREVAMP_HUD_BATTLE  64
#define PLATREVAMP_HUD_CHAT_N  64
#define PLATREVAMP_HUD_FRIEND_N 64
#define PLATREVAMP_HUD_MEMBER_N 64
#define PLATREVAMP_HUD_PEER_N  16
#define PLATREVAMP_HUD_PARTY_N 6
/* Nameplates the window paints over the world: one a draw slot
 * (PLATREVAMP_ENTITY_NETID_CEIL, entity.h), so every player drawn can carry a
 * name. A plate past this many is not drawn rather than drawn somewhere
 * wrong. 16 until 2026-10-02, when the drawn crowd went from twelve to
 * forty-eight. */
#define PLATREVAMP_HUD_PLATE_N 64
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

/* The trade link, from the window's own GTL frame. The verb rides the low
 * byte; what rides above it is the verb's own. Anything too wide for the
 * 24-bit argument — a price, a unit count, a filter set, a species name —
 * rides `cmd_gtl`, written by the window before the command word is
 * published (the ACQUIRE on cmd_head orders both, the same discipline as
 * cmd_name). The guest answers by refreshing snap.gtl, which is the only
 * reply channel there is. */
#define PLATREVAMP_HUD_CMD_GTL 10u

/* The verbs marked "names one" carry the thing they name in cmd_id, and the
 * row byte beside it is a label for the log line, nothing more. */
#define PLATREVAMP_HUD_GTL_ASK       0 /* arg: kind<<8 | sort<<12 | page<<16 */
#define PLATREVAMP_HUD_GTL_BUY       1 /* names one, cmd_gtl.qty units of it */
#define PLATREVAMP_HUD_GTL_BACK      2 /* names one, take that own listing back */
#define PLATREVAMP_HUD_GTL_SELL      3 /* arg: party slot<<8 — cmd_gtl.price */
#define PLATREVAMP_HUD_GTL_SELL_ITEM 4 /* arg: bag row<<8 — cmd_gtl.qty+price */
#define PLATREVAMP_HUD_GTL_CLAIM     5 /* names one; row 255 = whole page */
#define PLATREVAMP_HUD_GTL_REPRICE   6 /* names one, at cmd_gtl.price */
#define PLATREVAMP_HUD_GTL_LOG       7 /* ask for the trade log */
#define PLATREVAMP_HUD_GTL_MARKET    8 /* names an ITEM id: cmd_gtl.qty, .price
                                     * the whole-purchase budget */

/* The mailbox, from the window's own Mail frame. Verb in the low byte, the
 * verb's own argument above it; a compose carries three strings too wide for
 * that, so they ride `cmd_mail`, written before the command word the way
 * cmd_gtl is. The guest answers by refreshing snap.mail. */
#define PLATREVAMP_HUD_CMD_MAIL 11u

#define PLATREVAMP_HUD_MAIL_ASK     0 /* arg: sent<<8 | page<<16 — ask for a page */
#define PLATREVAMP_HUD_MAIL_READ    1 /* names one, and opens it */
#define PLATREVAMP_HUD_MAIL_DELETE  2 /* names one */
#define PLATREVAMP_HUD_MAIL_SEND    3 /* cmd_mail carries to / subject / body */
/* Open the letter on the engine's own stationery (applications/mail.c),
 * which is the screen the game already draws. Names one. */
#define PLATREVAMP_HUD_MAIL_PAPER   4

/* Leave the server and carry on offline: the guest writes the seated save
 * image out where the front door's offline row will find it, says so beside
 * it, and ends the session. The window asked because retail's Menu is where a
 * player leaves a session from, and it confirmed first the way it does for
 * Logout. No argument. */
#define PLATREVAMP_HUD_CMD_EXPORT 12u

/* Move the world's clock, in minutes, forward for a positive argument and back
 * for a negative one: the window's F8 and F9. A tester who wants to see dusk,
 * or a night encounter's lighting, or the month roll into the next season
 * otherwise waits for it in real time, because the clock runs at the world's
 * own rate between seats (mods/platrevamp/src/platrevamp_worldclock.c).
 *
 * Only this client's reading of the hour moves. The server keeps its own
 * clock and nothing here is sent, so the two disagree until the next seat
 * puts them back together, which is the point of a debug key and the reason
 * the guest refuses it outside a development build. */
#define PLATREVAMP_HUD_CMD_TIME 13u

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
/* The TRAINER screen's slot byte (bits 8..15 of the argument) says whose
 * card: this engine's own, or the ported regions' -- Johto's eight and
 * Kanto's eight in the same case, one page each. */
#define PLATREVAMP_HUD_CARD_SINNOH 0
#define PLATREVAMP_HUD_CARD_JOHTO_KANTO 1
#define PLATREVAMP_HUD_SCREEN_OPTIONS 4
#define PLATREVAMP_HUD_SCREEN_START   5
/* One party member's status page, the slot in the argument's next byte
 * (screen | slot << 8): the strip's slots are retail's, and a click on one
 * is that monster, not the list. */
#define PLATREVAMP_HUD_SCREEN_SUMMARY 6
/* The global trade link. Not an engine app: the guest's own list screen
 * (platrevamp_gtl.c) opens on the next settled field. */
#define PLATREVAMP_HUD_SCREEN_GTL     7
/* HeartGold's Pokegear: the device with the map, the radio, the phone and
 * the skins (mods/platrevamp/src/platrevamp_pokegear.c). The window's own button
 * and the M key open it; the guest refuses when no package carries it, and
 * a release builds neither (endpoint.h, platrevamp_dev_features). */
#define PLATREVAMP_HUD_SCREEN_POKEGEAR 8
#define PLATREVAMP_HUD_SCREEN_N       9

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

/* One page of the trade link's shelf, as the guest's client store holds it
 * (platrevamp_client_gtl). The window draws rows out of a snapshot and the guest
 * holds the store the snapshot was copied from, so the two drift the moment a
 * fresh page lands between the two: row 3 in the window is a listing the store
 * no longer has at 3. A click therefore names the listing's own id, carried
 * beside the command, and the row index is only ever a label. Names are
 * resolved on the guest, because the engine's own message banks are the only
 * place they exist. */
#define PLATREVAMP_HUD_GTL_ROWS  10
#define PLATREVAMP_HUD_GTL_LOG_N 30
#define PLATREVAMP_HUD_GTL_NONE  255u /* nature/level "not carried" marker */

struct platrevamp_hud_gtl_row {
    uint32_t id_lo;    /* the listing's id, split so the -m32 game and the */
    uint32_t id_hi;    /* 64-bit window lay the struct out the same way */
    uint32_t kind;     /* 0 a monster, 1 an item stack */
    uint32_t price;    /* the unit price */
    uint32_t quantity;
    char     label[PLATREVAMP_HUD_NAME]; /* the species' or the item's name */
    uint32_t species;  /* engine species id; 0 none */
    uint32_t level;
    uint32_t nature;   /* 0..24; PLATREVAMP_HUD_GTL_NONE when not carried */
    uint32_t shiny;
    uint8_t  iv[8];    /* hp,atk,def,speed,spatk,spdef + two pad bytes */
    uint32_t listed_at;  /* unix seconds */
    uint32_t expires_at;
    uint32_t own_state;     /* own pages: 0 active, 1 sold, 2 closed */
    uint32_t own_remaining; /* own pages: units still up */
    uint32_t own_unclaimed; /* own pages: sold units awaiting Claim */
};

/* The item page's quote strip: the cheapest ask per item — the window's
 * Item Market tab. */
struct platrevamp_hud_gtl_quote {
    uint32_t item;     /* server item id (what a MARKET buy names) */
    uint32_t price;
    char     label[PLATREVAMP_HUD_NAME];
};

/* One trade-log fill. type packs direction and kind: 0 sold a monster,
 * 1 sold an item stack, 2 bought a monster, 3 bought an item stack. */
struct platrevamp_hud_gtl_logrow {
    uint32_t type;
    uint32_t amount;   /* item fills the quantity; monster fills the level */
    uint32_t total;    /* what the whole fill went for */
    uint32_t epoch;    /* when, unix seconds */
    char     label[PLATREVAMP_HUD_NAME]; /* what sold or arrived, by name */
};

struct platrevamp_hud_gtl {
    uint32_t open;     /* the session answered (0xDC) */
    uint32_t kind;     /* the held page's kind (0 mon, 1 item, 2 own) */
    uint32_t page;
    uint32_t total;    /* matches behind the held page */
    uint32_t row_n;
    struct platrevamp_hud_gtl_row row[PLATREVAMP_HUD_GTL_ROWS];
    uint32_t quote_n;
    struct platrevamp_hud_gtl_quote quote[PLATREVAMP_HUD_GTL_ROWS];
    uint32_t log_n;
    struct platrevamp_hud_gtl_logrow log[PLATREVAMP_HUD_GTL_LOG_N];
    /* The last shelf answer (s2c 0xAF). The window toasts each exactly once
     * by watching the sequence; the code map is game.h MMO_GTL_R_*. */
    int32_t  result_code;
    int32_t  result_a;
    int32_t  result_b;
    uint32_t result_seq;
};

/* The mailbox, as the guest's client store holds it (platrevamp_client_mail).
 * Ten rows to a page because that is retail's own pager -- f/rV0 is a
 * Cp0(10, 8): ten rows, eight page buttons -- so a page here and a page on
 * the wire are the same thing. A click names the letter's own id, for the
 * reason the shelf's does: the held page can be replaced between the publish
 * the window drew from and the command reaching the guest. */
#define PLATREVAMP_HUD_MAIL_ROWS    10
#define PLATREVAMP_HUD_MAIL_SUBJECT 121
#define PLATREVAMP_HUD_MAIL_BODY    6001

struct platrevamp_hud_mail_row {
    uint32_t id_lo;    /* the letter's id, split so the -m32 game and the */
    uint32_t id_hi;    /* 64-bit window lay the struct out the same way */
    char     who[PLATREVAMP_HUD_NAME];  /* sender on the inbox, recipient on sent */
    char     subject[PLATREVAMP_HUD_MAIL_SUBJECT];
    uint32_t epoch;    /* when it was sent, unix seconds */
    uint32_t unread;
};

struct platrevamp_hud_mail {
    uint32_t valid;       /* a mail packet has arrived */
    uint32_t inbox;       /* whole-box counts, not this page's */
    uint32_t unread;      /* what raises the bar's mail badge */
    uint32_t sent;
    uint32_t listed_sent; /* which box the held page is */
    uint32_t page;
    uint32_t row_n;
    struct platrevamp_hud_mail_row row[PLATREVAMP_HUD_MAIL_ROWS];
    /* The letter that is open, if one is. `open_id` zero: none. */
    uint32_t open_id_lo;
    uint32_t open_id_hi;
    uint32_t open_sent;
    uint32_t open_epoch;
    char     open_who[PLATREVAMP_HUD_NAME];
    char     open_subject[PLATREVAMP_HUD_MAIL_SUBJECT];
    char     open_body[PLATREVAMP_HUD_MAIL_BODY];
    /* The last compose answer (s2c 0x96). The window toasts each exactly
     * once by watching the sequence; the codes are retail's sj1.Y90. */
    int32_t  result_code;
    uint32_t result_seq;
};

/* CMD_MAIL_SEND's three strings, the same ordering discipline as cmd_gtl. */
struct platrevamp_hud_mail_send {
    char to[PLATREVAMP_HUD_NAME];
    char subject[PLATREVAMP_HUD_MAIL_SUBJECT];
    char body[PLATREVAMP_HUD_MAIL_BODY];
};

/* The bag, for the create-listing picker. */
#define PLATREVAMP_HUD_BAG_N 64

struct platrevamp_hud_bag {
    uint32_t item;     /* server item id */
    uint32_t count;
    char     label[PLATREVAMP_HUD_NAME];
};

/* CMD_GTL's wide arguments: filters for ASK, amounts for the money verbs.
 * One slot, window-written; the guest reads it when it consumes the verb,
 * and two asks in one frame keep the later one, which is also the page the
 * window wants. Unset filters are -1 (species: the empty string). */
struct platrevamp_hud_gtl_ask {
    char    species[PLATREVAMP_HUD_NAME]; /* species NAME text; resolved on the guest */
    int32_t min_level;
    int32_t max_level;
    int32_t shiny;      /* -1 unset, else 0/1 */
    int32_t nature;     /* -1 unset, 0..24 */
    int32_t min_price;
    int32_t max_price;
    int32_t price;      /* SELL/SELL_ITEM/REPRICE unit price; MARKET budget */
    int32_t qty;        /* BUY/SELL_ITEM/MARKET unit count */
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
    /* The player is in the Underground. The cavern hands the two screens
     * back the other way round and holds resources of its own on the field's
     * heaps, and retail's Underground has no start menu at all -- X opens the
     * Explorer Kit's menu there, not the bag. So none of the engine screens
     * this bar names can be opened from down there, and the window draws them
     * disabled off this rather than the guest refusing a press it should not
     * have been offered. */
    uint32_t underground;
    /* A scripted scene is running: the guest's own VM has one on the field and
     * has not finished it. Nothing a scene writes is the server's record until
     * it ends (mods/platrevamp/src/platrevamp_boot.c), so leaving now costs the scene
     * and the window does not offer the rows that end a session while this is
     * set. A cartridge's start menu is not reachable from inside a cutscene
     * either, which is the same answer in the same place. */
    uint32_t scene;
    struct platrevamp_hud_chat   chat[PLATREVAMP_HUD_CHAT_N];
    struct platrevamp_hud_party  party[PLATREVAMP_HUD_PARTY_N];
    struct platrevamp_hud_person friends[PLATREVAMP_HUD_FRIEND_N];
    struct platrevamp_hud_guild  guild;
    struct platrevamp_hud_map    map;
    struct platrevamp_hud_net    net;
    struct platrevamp_hud_plate  plate[PLATREVAMP_HUD_PLATE_N];
    struct platrevamp_hud_objective objective[PLATREVAMP_HUD_OBJECTIVE_N];
    struct platrevamp_hud_gtl    gtl;
    struct platrevamp_hud_mail   mail;
    /* The wallet and the bag, for the GTL's create picker and buy math. */
    uint32_t money;
    uint32_t bag_n;
    struct platrevamp_hud_bag    bag[PLATREVAMP_HUD_BAG_N];
    uint32_t composing;
    char     compose[PLATREVAMP_HUD_TEXT];
    /* The whisper's target while the open compose is one (retail's whisper
     * prefills the chat line with its recipient); empty for plain chat. */
    char     compose_to[PLATREVAMP_HUD_NAME];
    /* The channel the next composed line actually goes out on, as the guest
     * holds it (PLATREVAMP_HUD_CHAT_*). The window's input-line prefix draws
     * from THIS, not from its own tab, so the prefix on screen can never
     * promise a channel the guest is not going to use: a CMD_CHANNEL the
     * guest dropped simply never shows up here. */
    uint32_t send_type;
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
    /* The 64-bit id a row verb names (a listing, a letter, an item), split
     * lo/hi and indexed by the ring slot the command lands in, the way
     * cmd_name is. Per slot rather than one shared slot because two clicks
     * can be in flight at once and the second must not take the first's
     * listing. Zero is "named nothing", which no store holds. */
    uint32_t cmd_id[PLATREVAMP_HUD_CMD_SLOTS][2];
    /* CMD_GTL's wide arguments, same ordering discipline. */
    struct platrevamp_hud_gtl_ask cmd_gtl;
    /* CMD_MAIL_SEND's three strings, same discipline again. */
    struct platrevamp_hud_mail_send cmd_mail;
};

/* Zero an ask to "no filters, no amounts": -1 everywhere, empty species. */
static inline void platrevamp_hud_gtl_ask_clear(struct platrevamp_hud_gtl_ask *a)
{
    memset(a, 0, sizeof *a);
    a->min_level = -1;
    a->max_level = -1;
    a->shiny = -1;
    a->nature = -1;
    a->min_price = -1;
    a->max_price = -1;
    a->price = -1;
    a->qty = 1;
}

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
    /* Cut between characters, not between the bytes of one: the names here
     * are UTF-8 and half a sequence is not a shorter name. */
    for (i = 0; i < PLATREVAMP_HUD_NAME - 1u && name[i] != '\0'; i++)
        h->cmd_name[slot][i] = name[i];
    while (i > 0 && ((unsigned char)name[i] & 0xC0u) == 0x80u)
        i--;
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

/* Push a verb that names a row by the row's own id. The id rides the slot the
 * command lands in, the way CMD_PLAYER's name does; the slot number rides
 * bits 16..23 of the argument, which every row verb leaves free. `arg` keeps
 * its low sixteen bits: the verb and the row label. */
static inline void platrevamp_hud_push_id(struct platrevamp_hud_shm *h, uint32_t kind,
                                       int32_t arg, uint32_t id_lo,
                                       uint32_t id_hi)
{
    uint32_t head, slot;

    if (h == 0 || h->magic != PLATREVAMP_HUD_MAGIC ||
        h->version != PLATREVAMP_HUD_VERSION)
        return;
    head = h->cmd_head;
    slot = head % PLATREVAMP_HUD_CMD_SLOTS;
    h->cmd_id[slot][0] = id_lo;
    h->cmd_id[slot][1] = id_hi;
    platrevamp_hud_push(h, kind,
                     (int32_t)(((uint32_t)arg & 0xFFFFu) | (slot << 16)));
}

/* The id a consumed row verb carried. Zero when the window named nothing,
 * which is a refusal on the guest rather than a row taken by position. */
static inline void platrevamp_hud_cmd_id(const struct platrevamp_hud_shm *h,
                                      int32_t arg, uint32_t *lo, uint32_t *hi)
{
    uint32_t slot = (((uint32_t)arg >> 16) & 0xFFu) % PLATREVAMP_HUD_CMD_SLOTS;

    if (lo)
        *lo = h->cmd_id[slot][0];
    if (hi)
        *hi = h->cmd_id[slot][1];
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
