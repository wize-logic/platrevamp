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

    CHECK(sizeof(struct platrevamp_hud_chat) == 108u,
          "a chat row is type + 24-byte sender + 80-byte text");
    CHECK(sizeof(struct platrevamp_hud_party) == 48u,
          "a party row is a 24-byte name and six words");
    CHECK(sizeof(struct platrevamp_hud_person) == 28u,
          "a person row is a 24-byte name and the online bit");
    CHECK(sizeof(struct platrevamp_hud_guild) == 1956u,
          "the guild block is name, tag, motd and 64 members");
    CHECK(sizeof(struct platrevamp_hud_map) == 444u,
          "the map block is region, name, tile and 16 peers");
    CHECK(sizeof(struct platrevamp_hud_net) == 200u,
          "the net block is state, latency, reason and battle");
    CHECK(sizeof(struct platrevamp_hud_plate) == 32u,
          "a plate row is an anchor and a 24-byte name");
    CHECK(sizeof s == 12220u, "the snapshot is 12220 bytes, with no padding");
    CHECK(sizeof f == 65672u, "the atlas is 509 glyphs of 16x16 4bpp plus advances");
    CHECK(sizeof h == 78172u,
          "the page is header, snapshot, atlas and a 64-slot ring");
    CHECK(OFF(magic) == 0 && OFF(version) == 4 && OFF(writer) == 8 &&
          OFF(seq) == 12 && OFF(snap) == 16,
          "header words sit at 0, 4, 8, 12 and the snapshot at 16");
    CHECK(OFF(font) == 12236u, "the atlas follows the snapshot");
    CHECK(OFF(cmd_head) == 77908u && OFF(cmd) == 77916u,
          "the command ring follows the atlas");
    CHECK((PLATREVAMP_HUD_CMD_SLOTS & (PLATREVAMP_HUD_CMD_SLOTS - 1u)) == 0,
          "the ring is a power of two");
    CHECK(sizeof h.cmd[0] == 4 && sizeof h.cmd_head == 4 && sizeof h.seq == 4,
          "every field is 32 bits, so both ABIs see one layout");
    CHECK(PLATREVAMP_HUD_LOWER_POKETCH != PLATREVAMP_HUD_LOWER_GUEST &&
          PLATREVAMP_HUD_APP_N == 6u,
          "lower has two values and there are six apps");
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

    platrevamp_hud_publish(&h, &in);
    CHECK(platrevamp_hud_read(&h, &out) &&
          out.lower == PLATREVAMP_HUD_LOWER_POKETCH &&
          out.app == PLATREVAMP_HUD_APP_CHAT &&
          out.chat_n == 1 &&
          strcmp(out.chat[0].sender, "Rowan") == 0 &&
          strcmp(out.chat[0].text, "welcome to Sinnoh") == 0 &&
          out.net.state == PLATREVAMP_ST_IN_GAME &&
          out.composing == 1 &&
          strcmp(out.compose, "hello") == 0,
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

static void test_layout_curve(void)
{
    struct view_hud_layout L;

    view_hud_layout(360, 240, &L);
    CHECK(L.pad == VIEW_HUD_PAD &&
          L.text_px == 12 && L.tab_h == 18 && L.footer_h == 20 &&
          L.body_y == L.pad + L.tab_h + L.pad,
          "an 8-pixel pad, 12px type, compact tabs and footer");
    CHECK(L.tab_w * (int)PLATREVAMP_HUD_APP_N <= 360 - 2 * L.pad && L.tab_w > 0,
          "six tabs fit inside the pad");
    CHECK(view_hud_hit_tab(&L, 360, L.pad + L.tab_w / 2,
                           L.pad + L.tab_h / 2) == 0 &&
          view_hud_hit_tab(&L, 360, L.pad + L.tab_w * 6 - 1,
                           L.pad + L.tab_h / 2) ==
              (int)PLATREVAMP_HUD_APP_N - 1 &&
          view_hud_hit_tab(&L, 360, L.pad, L.body_y + 4) < 0,
          "a click in the rail names a tab, a click in the body names none");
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

static void test_raster_paints(void)
{
    enum { W = 160, H = 120 };
    static uint32_t px[W * H];
    struct platrevamp_hud_snap s;
    struct view_hud_draw d;

    memset(&s, 0, sizeof s);
    s.lower = PLATREVAMP_HUD_LOWER_POKETCH;
    s.app = PLATREVAMP_HUD_APP_NET;
    s.net.state = PLATREVAMP_ST_IN_GAME;
    s.net.latency_ms = -1;
    snprintf(s.net.battle, sizeof s.net.battle, "IN BATTLE");

    memset(&d, 0, sizeof d);
    d.snap = &s;
    view_hud_raster(px, W, H, &d);
    CHECK(px[(H / 2) * W + (W / 2)] != 0,
          "a host panel paints its ground instead of staying blank");
}

static void test_compose_echo(void)
{
    enum { W = 240, H = 180 };
    static uint32_t typed[W * H], empty[W * H];
    struct platrevamp_hud_snap s;
    struct view_hud_draw d;
    int i, diff = 0;

    memset(&s, 0, sizeof s);
    s.lower = PLATREVAMP_HUD_LOWER_POKETCH;
    s.app = PLATREVAMP_HUD_APP_CHAT;
    s.composing = 1;
    snprintf(s.compose, sizeof s.compose, "hello");
    memset(&d, 0, sizeof d);
    d.snap = &s;
    view_hud_raster(typed, W, H, &d);

    s.compose[0] = '\0';
    view_hud_raster(empty, W, H, &d);
    for (i = 0; i < W * H; i++)
        if (typed[i] != empty[i])
            diff++;
    CHECK(diff > 0,
          "the compose line paints the typed text, not a placeholder");
}

int hud_channel_tests_run(void)
{
    printf("hud channel\n");
    test_chat_types_agree();
    test_layout();
    test_publish_read();
    test_ring();
    test_font_once();
    test_layout_curve();
    test_chat_format();
    test_raster_paints();
    test_compose_echo();
    return failures;
}
