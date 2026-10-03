/* hud_channel_test.c — the page the host-drawn panel reads.
 *
 * The snapshot is seqlocked because a chat line is a sentence; the command
 * ring is the text page's discipline because the window is 64-bit and the
 * game is -m32. Both are checked here rather than by starting a game. The
 * chat-type numbers are game.h's, so the day someone inserts a type in the
 * middle this suite says so instead of the panel colouring a shout as a
 * whisper. */

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hud_channel.h"
#include "status_channel.h"
#include "view_hud.h"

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

#define OFF(f) offsetof(struct platrevamp_hud_shm, f)

static void page_init(struct platrevamp_hud_shm *h)
{
    memset(h, 0, sizeof *h);
    h->magic = PLATREVAMP_HUD_MAGIC;
    h->version = PLATREVAMP_HUD_VERSION;
}

static void test_chat_types_agree(void)
{
    CHECK((uint32_t)MMO_CHAT_NORMAL  == PLATREVAMP_HUD_CHAT_NORMAL &&
          (uint32_t)MMO_CHAT_SHOUT   == PLATREVAMP_HUD_CHAT_SHOUT &&
          (uint32_t)MMO_CHAT_WHISPER == PLATREVAMP_HUD_CHAT_WHISPER &&
          (uint32_t)MMO_CHAT_TRADE   == PLATREVAMP_HUD_CHAT_TRADE &&
          (uint32_t)MMO_CHAT_GLOBAL  == PLATREVAMP_HUD_CHAT_GLOBAL &&
          (uint32_t)MMO_CHAT_CHANNEL == PLATREVAMP_HUD_CHAT_CHANNEL &&
          (uint32_t)MMO_CHAT_TEAM    == PLATREVAMP_HUD_CHAT_TEAM &&
          (uint32_t)MMO_CHAT_LINK    == PLATREVAMP_HUD_CHAT_LINK &&
          (uint32_t)MMO_CHAT_SYSTEM  == PLATREVAMP_HUD_CHAT_SYSTEM &&
          (uint32_t)MMO_CHAT_NOTICE  == PLATREVAMP_HUD_CHAT_NOTICE &&
          (uint32_t)MMO_CHAT_BATTLE  == PLATREVAMP_HUD_CHAT_BATTLE,
          "the page's chat types are the wire's own, value for value");
}

static void test_layout(void)
{
    struct platrevamp_hud_shm h;
    struct platrevamp_hud_snap s;
    struct platrevamp_hud_font f;

    /* Every text field here is three UTF-8 bytes per code unit of its cap
     * plus a terminator, because that is how many bytes a name of full-width
     * characters takes: a 97-byte name, a 385-byte chat line, a 121-byte
     * subject and a 6001-byte letter. */
    CHECK(sizeof(struct platrevamp_hud_chat) == 488u,
          "a chat row is type + 97-byte sender + 385-byte text");
    CHECK(sizeof(struct platrevamp_hud_party) == 124u,
          "a party row is a 97-byte name and six words");
    CHECK(sizeof(struct platrevamp_hud_person) == 104u,
          "a person row is a 97-byte name and the online bit");
    CHECK(sizeof(struct platrevamp_hud_guild) == 7168u,
          "the guild block is name, tag, motd and 64 members");
    CHECK(sizeof(struct platrevamp_hud_map) == 1760u,
          "the map block is region, name, tile and 16 peers");
    CHECK(sizeof(struct platrevamp_hud_net) == 200u,
          "the net block is state, latency, reason and battle");
    CHECK(sizeof(struct platrevamp_hud_plate) == 108u,
          "a plate row is an anchor and a 97-byte name");
    CHECK(sizeof(struct platrevamp_hud_objective) == 12u,
          "an objective row is the wire's id, value and count");
    CHECK(sizeof(struct platrevamp_hud_gtl_row) == 164u,
          "a shelf row leads with a split listing id");
    CHECK(sizeof(struct platrevamp_hud_mail_row) == 236u,
          "a mail row is a split id, a 97-byte name, a 121-byte subject, "
          "the date and the unread bit");
    CHECK(sizeof(struct platrevamp_hud_mail) == 8632u,
          "the mail block is the counts, ten rows and the open letter");
    CHECK(sizeof(struct platrevamp_hud_mail_send) == 6219u,
          "a compose is a name, a 121-byte subject and a 6001-byte body");
    CHECK(sizeof s == 77200u, "the snapshot is 77200 bytes, with no padding");
    CHECK(sizeof f == 65672u, "the atlas is 509 glyphs of 16x16 4bpp plus advances");
    CHECK(sizeof h == 156224u,
          "the page is header, snapshot, atlas, a 64-slot ring, its names, "
          "its row ids and the GTL's and the mailbox's wide arguments");
    CHECK(OFF(magic) == 0 && OFF(version) == 4 && OFF(writer) == 8 &&
          OFF(seq) == 12 && OFF(snap) == 16,
          "header words sit at 0, 4, 8, 12 and the snapshot at 16");
    CHECK(OFF(font) == 77216u, "the atlas follows the snapshot");
    CHECK(OFF(cmd_head) == 142888u && OFF(cmd) == 142896u &&
              OFF(cmd_name) == 143152u && OFF(cmd_id) == 149360u &&
              OFF(cmd_gtl) == 149872u && OFF(cmd_mail) == 150004u,
          "the command ring follows the atlas, its names, its row ids and "
          "the two sets of wide arguments behind it");
    CHECK((PLATREVAMP_HUD_CMD_SLOTS & (PLATREVAMP_HUD_CMD_SLOTS - 1u)) == 0,
          "the ring is a power of two");
    CHECK(sizeof h.cmd[0] == 4 && sizeof h.cmd_head == 4 && sizeof h.seq == 4,
          "every field is 32 bits, so both ABIs see one layout");
    CHECK(PLATREVAMP_HUD_LOWER_POKETCH != PLATREVAMP_HUD_LOWER_GUEST &&
          PLATREVAMP_HUD_APP_N == 6u,
          "lower has two values and there are six apps");
    /* The HUD bar's five engine-screen buttons ride one command kind. A
     * screen id that collided with another kind would open the bag from a
     * scroll, so both halves of the word are pinned here. */
    CHECK(PLATREVAMP_HUD_CMD_SCREEN == 5u && PLATREVAMP_HUD_SCREEN_N == 9u &&
          PLATREVAMP_HUD_SCREEN_BAG == 0 && PLATREVAMP_HUD_SCREEN_START == 5 &&
          PLATREVAMP_HUD_SCREEN_SUMMARY == 6 && PLATREVAMP_HUD_SCREEN_GTL == 7 &&
          PLATREVAMP_HUD_SCREEN_POKEGEAR == 8,
          "the screen command is kind 5 and names nine screens, two ours");
    /* The mailbox's verbs share a word with a row index, so a verb that
     * collided with another kind would delete a letter on a page ask. */
    CHECK(PLATREVAMP_HUD_CMD_MAIL == 11u && PLATREVAMP_HUD_CMD_MAIL !=
              PLATREVAMP_HUD_CMD_GTL &&
          PLATREVAMP_HUD_MAIL_ASK == 0 && PLATREVAMP_HUD_MAIL_READ == 1 &&
          PLATREVAMP_HUD_MAIL_DELETE == 2 && PLATREVAMP_HUD_MAIL_SEND == 3 &&
          PLATREVAMP_HUD_MAIL_PAPER == 4,
          "the mail command is kind 11 and carries five verbs");
    /* Retail's own pager is a Cp0(10, 8), so a page here is ten rows -- the
     * same ten the server slices. */
    CHECK(PLATREVAMP_HUD_MAIL_ROWS == 10,
          "a mailbox page is retail's ten rows");
    /* The clock key's whole argument is a signed count of minutes, which is
     * the one command here with no packing at all: a kind that collided with
     * it would move the world's hour instead of doing its own job. An hour
     * back is what the window sends on F9 and it has to survive the ring's
     * 24-bit sign extension. */
    CHECK(PLATREVAMP_HUD_CMD_TIME == 13u &&
          platrevamp_hud_cmd_arg(platrevamp_hud_cmd(PLATREVAMP_HUD_CMD_TIME, -60))
              == -60,
          "the clock command is kind 13 and carries signed minutes");
}

static void test_publish_read(void)
{
    struct platrevamp_hud_shm h;
    struct platrevamp_hud_snap in, out;

    page_init(&h);
    memset(&in, 0, sizeof in);
    in.lower = PLATREVAMP_HUD_LOWER_POKETCH;
    in.app = PLATREVAMP_HUD_APP_CHAT;
    in.chat_n = 1;
    in.chat[0].type = PLATREVAMP_HUD_CHAT_NORMAL;
    snprintf(in.chat[0].sender, sizeof in.chat[0].sender, "Rowan");
    snprintf(in.chat[0].text, sizeof in.chat[0].text, "welcome to Sinnoh");
    in.net.state = PLATREVAMP_ST_IN_GAME;
    in.net.latency_ms = -1;
    in.composing = 1;
    snprintf(in.compose, sizeof in.compose, "hello");
    in.send_type = PLATREVAMP_HUD_CHAT_TRADE;
    /* The bit the window draws the session-ending rows off. */
    in.scene = 1;

    platrevamp_hud_publish(&h, &in);
    CHECK(platrevamp_hud_read(&h, &out) &&
          out.lower == PLATREVAMP_HUD_LOWER_POKETCH &&
          out.app == PLATREVAMP_HUD_APP_CHAT &&
          out.chat_n == 1 &&
          strcmp(out.chat[0].sender, "Rowan") == 0 &&
          strcmp(out.chat[0].text, "welcome to Sinnoh") == 0 &&
          out.net.state == PLATREVAMP_ST_IN_GAME &&
          out.composing == 1 &&
          strcmp(out.compose, "hello") == 0 &&
          out.send_type == PLATREVAMP_HUD_CHAT_TRADE &&
          out.scene == 1,
          "a published snapshot reads back as itself");
    CHECK((h.seq & 1u) == 0, "the lock is left even");

    h.seq |= 1u;
    memcpy((void *)out.chat[0].text, "half a sen", 10);
    CHECK(!platrevamp_hud_read(&h, &out),
          "a read that lands inside a write returns nothing at all");

    h.seq &= ~1u;
    h.magic = 0;
    CHECK(!platrevamp_hud_read(&h, &out), "a page with no magic is not read");
    h.magic = PLATREVAMP_HUD_MAGIC;
    h.version = PLATREVAMP_HUD_VERSION + 1u;
    CHECK(!platrevamp_hud_read(&h, &out), "nor is one whose version is not ours");
}

static void test_ring(void)
{
    struct platrevamp_hud_shm h;
    uint32_t out[PLATREVAMP_HUD_CMD_SLOTS + 8], tail = 0, dropped = 0;
    unsigned i, n;

    page_init(&h);
    n = platrevamp_hud_read_cmds(&h, &tail, out, 8, &dropped);
    CHECK(n == 0 && dropped == 0, "an untouched ring reads as nothing asked");

    platrevamp_hud_push(&h, PLATREVAMP_HUD_CMD_APP, (int32_t)PLATREVAMP_HUD_APP_PARTY);
    platrevamp_hud_push(&h, PLATREVAMP_HUD_CMD_SCROLL, -3);
    platrevamp_hud_push(&h, PLATREVAMP_HUD_CMD_COMPOSE, 1);
    platrevamp_hud_push(&h, PLATREVAMP_HUD_CMD_PANEL, 0);
    n = platrevamp_hud_read_cmds(&h, &tail, out, 8, &dropped);
    CHECK(n == 4 &&
          platrevamp_hud_cmd_kind(out[0]) == PLATREVAMP_HUD_CMD_APP &&
          platrevamp_hud_cmd_arg(out[0]) == (int32_t)PLATREVAMP_HUD_APP_PARTY &&
          platrevamp_hud_cmd_arg(out[1]) == -3 &&
          platrevamp_hud_cmd_kind(out[2]) == PLATREVAMP_HUD_CMD_COMPOSE &&
          platrevamp_hud_cmd_arg(out[3]) == 0,
          "what was asked comes back in the order it was asked, signs included");
    n = platrevamp_hud_read_cmds(&h, &tail, out, 8, &dropped);
    CHECK(n == 0, "a drained ring stays drained");

    for (i = 0; i < PLATREVAMP_HUD_CMD_SLOTS + 4u; i++)
        platrevamp_hud_push(&h, PLATREVAMP_HUD_CMD_SCROLL, (int32_t)i);
    n = platrevamp_hud_read_cmds(&h, &tail, out, PLATREVAMP_HUD_CMD_SLOTS + 8,
                              &dropped);
    CHECK(dropped == 4 && n == PLATREVAMP_HUD_CMD_SLOTS &&
          platrevamp_hud_cmd_arg(out[0]) == 4,
          "falling a full ring behind skips the lost commands and says so");
}

static void test_player_cmd(void)
{
    struct platrevamp_hud_shm h;
    uint32_t out[4] = { 0, 0, 0, 0 }, tail = 0;
    unsigned n;
    int32_t arg;

    page_init(&h);
    platrevamp_hud_push_player(&h, PLATREVAMP_HUD_ACT_WHISPER, "Lucas");
    platrevamp_hud_push_player(&h, PLATREVAMP_HUD_ACT_FRIEND, "Dawn");
    n = platrevamp_hud_read_cmds(&h, &tail, out, 4, NULL);
    arg = platrevamp_hud_cmd_arg(out[0]);
    CHECK(n == 2 &&
          platrevamp_hud_cmd_kind(out[0]) == PLATREVAMP_HUD_CMD_PLAYER &&
          platrevamp_hud_player_verb(arg) == PLATREVAMP_HUD_ACT_WHISPER &&
          strcmp(platrevamp_hud_player_name(&h, arg), "Lucas") == 0,
          "a player command carries its verb and its name");
    arg = platrevamp_hud_cmd_arg(out[1]);
    CHECK(platrevamp_hud_player_verb(arg) == PLATREVAMP_HUD_ACT_FRIEND &&
          strcmp(platrevamp_hud_player_name(&h, arg), "Dawn") == 0,
          "and two in a row keep their own names apart");
}

/* A row verb names the listing, not the row. The window draws from a snapshot
 * and the guest holds the store that snapshot was copied from, so between the
 * two a fresh page can land and row 3 stop being the listing that was clicked;
 * carrying the id is what makes the two halves name the same thing. This is
 * the transport for it: that the id survives the ring, and that two clicks
 * in flight keep their own, which one shared argument slot would not. */
static void test_row_ids(void)
{
    struct platrevamp_hud_shm h;
    uint32_t out[4] = { 0, 0, 0, 0 }, tail = 0, lo = 0, hi = 0;
    unsigned i, n;
    int32_t arg;

    page_init(&h);
    platrevamp_hud_push_id(&h, PLATREVAMP_HUD_CMD_GTL,
                        (int32_t)(PLATREVAMP_HUD_GTL_BUY | (3u << 8)),
                        0xFEEDFACEu, 5u);
    platrevamp_hud_push_id(&h, PLATREVAMP_HUD_CMD_MAIL,
                        (int32_t)(PLATREVAMP_HUD_MAIL_DELETE | (0u << 8)),
                        7u, 0u);
    n = platrevamp_hud_read_cmds(&h, &tail, out, 4, NULL);
    arg = platrevamp_hud_cmd_arg(out[0]);
    platrevamp_hud_cmd_id(&h, arg, &lo, &hi);
    CHECK(n == 2 && platrevamp_hud_cmd_kind(out[0]) == PLATREVAMP_HUD_CMD_GTL &&
          (arg & 0xFF) == PLATREVAMP_HUD_GTL_BUY &&
          ((arg >> 8) & 0xFF) == 3 && lo == 0xFEEDFACEu && hi == 5u,
          "a shelf verb carries the whole 64-bit listing id and its row label");
    arg = platrevamp_hud_cmd_arg(out[1]);
    platrevamp_hud_cmd_id(&h, arg, &lo, &hi);
    CHECK(platrevamp_hud_cmd_kind(out[1]) == PLATREVAMP_HUD_CMD_MAIL &&
          (arg & 0xFF) == PLATREVAMP_HUD_MAIL_DELETE && lo == 7u && hi == 0u,
          "and a second click in flight keeps its own, not the first's");

    /* The slot rides the argument, so a full ring's worth of verbs each come
     * back with the id they were pushed with. */
    page_init(&h);
    tail = 0;
    for (i = 0; i < PLATREVAMP_HUD_CMD_SLOTS; i++)
        platrevamp_hud_push_id(&h, PLATREVAMP_HUD_CMD_GTL,
                            (int32_t)PLATREVAMP_HUD_GTL_BACK, 1000u + i, 0u);
    for (i = 0; i < PLATREVAMP_HUD_CMD_SLOTS; i++) {
        uint32_t one[1];

        if (platrevamp_hud_read_cmds(&h, &tail, one, 1, NULL) != 1)
            break;
        platrevamp_hud_cmd_id(&h, platrevamp_hud_cmd_arg(one[0]), &lo, &hi);
        if (lo != 1000u + i || hi != 0u)
            break;
    }
    CHECK(i == PLATREVAMP_HUD_CMD_SLOTS,
          "a whole ring of verbs each keep the listing they named");

    /* Nothing written is nothing named, which the guest refuses on rather
     * than falling back to the row index. */
    page_init(&h);
    tail = 0;
    platrevamp_hud_push(&h, PLATREVAMP_HUD_CMD_GTL,
                     (int32_t)(PLATREVAMP_HUD_GTL_BUY | (2u << 8)));
    n = platrevamp_hud_read_cmds(&h, &tail, out, 4, NULL);
    platrevamp_hud_cmd_id(&h, platrevamp_hud_cmd_arg(out[0]), &lo, &hi);
    CHECK(n == 1 && lo == 0 && hi == 0,
          "a verb pushed without one names nothing at all");
}

static void test_font_once(void)
{
    struct platrevamp_hud_shm h;
    struct platrevamp_hud_font f;
    struct platrevamp_hud_snap s;

    page_init(&h);
    memset(&f, 0, sizeof f);
    f.glyph_n = PLATREVAMP_HUD_GLYPHS;
    f.cell = PLATREVAMP_HUD_CELL;
    f.gfx[0][0] = 0xA5;
    f.advance[0] = 7;
    platrevamp_hud_publish_font(&h, &f);
    CHECK(h.font.gfx[0][0] == 0xA5 && h.font.advance[0] == 7,
          "the atlas is written outside the seqlock");

    memset(&s, 0, sizeof s);
    s.font_ready = 1;
    platrevamp_hud_publish(&h, &s);
    CHECK(h.font.gfx[0][0] == 0xA5,
          "a snapshot publish does not clobber the atlas");
}

static void test_chat_format(void)
{
    struct platrevamp_hud_chat c;
    char line[96];

    memset(&c, 0, sizeof c);
    c.type = PLATREVAMP_HUD_CHAT_NOTICE;
    snprintf(c.text, sizeof c.text, "Welcome to PlatRevamp!");
    view_hud_format_chat(&c, line, sizeof line);
    CHECK(strstr(line, "NOTICE") != NULL && strstr(line, "Welcome to PlatRevamp!") != NULL,
          "a notice is tagged NOTICE and keeps the words");
    CHECK(strchr(line, '[') == NULL && strchr(line, ']') == NULL,
          "and does not use brackets the ROM font cannot draw");

    memset(&c, 0, sizeof c);
    c.type = PLATREVAMP_HUD_CHAT_NORMAL;
    snprintf(c.sender, sizeof c.sender, "Rowan");
    snprintf(c.text, sizeof c.text, "hello");
    view_hud_format_chat(&c, line, sizeof line);
    CHECK(strcmp(line, "Rowan: hello") == 0,
          "a player line is sender: text, with no channel tag");
}

int hud_channel_tests_run(void)
{
    printf("hud channel\n");
    test_chat_types_agree();
    test_layout();
    test_publish_read();
    test_ring();
    test_player_cmd();
    test_row_ids();
    test_font_once();
    test_chat_format();
    return failures;
}
