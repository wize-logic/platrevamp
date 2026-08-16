/* platrevamp_boot.c — the client's entry points inside the engine process.
 *
 * Compiled by the port's own mod mechanism with the game's flags, headers and
 * ABI (pc/mods/README.md), and linked into the same single-namespace i386
 * binary as the engine. It holds the client handle for the life of
 * the process and advances it exactly one non-blocking step per frame, from the
 * engine's main loop, beside the engine's own comms update.
 *
 * It also draws the session's connection state into the guest frame, so the
 * netcode's progress is visible on screen rather than only in a log line. The
 * client's own header is reached by a relative include (a mod's sources compile
 * with the game's include path); the engine's video headers are on that path.
 */

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#include <nitro.h>  /* OS_GetInitArena* — the bounds of the emulated DS main RAM */

#include "pc_video.h"
#include "pc_gpu2d.h"

#include "savedata.h"
#include "system.h"  /* gSystem: the engine's already-sampled pad and pen */

/* The field-avatar API used to draw remote players. All read-only engine headers;
 * the mod compiles against them with the game's own include path and ABI. */
#include "field/field_system.h" /* FieldSystem: mapObjMan, playerAvatar, task */
#include "field_task.h"         /* FieldSystem_IsRunningFieldMap */
#include "player_avatar.h"      /* PlayerAvatar_New/Delete/TryFace/GetMapObject/GetXPos */
#include "player_move.h"        /* PlayerAvatar_SetMapObjMovement/GetMovementActionAnimCode */
#include "map_object.h"         /* MapObject_SetLocalID, MapObjMan_LocalMapObjByIndex, _Delete */
#include "generated/movement_actions.h" /* enum MovementAction */
#include "constants/map_object.h"       /* DIR_* */
#include "generated/object_events_gfx.h" /* OBJ_EVENT_GFX_* for the appearance probe */

#include "../../../include/client.h"
#include "../../../include/entity.h"
#include "../../../include/osk.h"
#include "../../../include/status_channel.h"

/* The port's one supported accessor for the live field system (added by
 * pc/patches/src/field_system.c.patch); NULL when no map is loaded. */
extern FieldSystem *pc_lab_field_system(void);

/* platrevamp_label.c: a peer's name projected onto the world and painted over it. */
extern void platrevamp_label_set(int slot, const char *latin1);
extern void platrevamp_label_clear(int slot);
extern void platrevamp_label_clear_all(void);
extern void platrevamp_label_draw_for(int slot, const MapObject *obj);
extern void platrevamp_label_frame(uint64_t frame);

/* platrevamp_sprite.c: the engine's own sprite-archive answers, dumped for the
 * client's copy of that arithmetic to be checked against. Off unless asked for,
 * and asked before the client exists because it needs no session. */
extern void platrevamp_sprite_dump_once(void);

static void appearance_dump_once(void)
{
    static int done;
    const char *mode = getenv("PLATREVAMP_APPEARANCE_DUMP");
    int state, gender;

    if (done || mode == NULL || mode[0] == '\0' || mode[0] == '0')
        return;
    done = 1;

    printf("appearance-dump: gender x state sprites\n");
    for (gender = 0; gender < 2; gender++) {
        for (state = 0; state <= 2; state++) {
            printf("appearance-dump: gender %d state %d gfx %d\n",
                   gender, state, Player_GetSpriteFromStateAndGender(state, gender));
        }
    }
    printf("appearance-dump: PLAYER_M %d PLAYER_F %d DP_M %d DP_F %d HIKER %d LASS %d\n",
           OBJ_EVENT_GFX_PLAYER_M, OBJ_EVENT_GFX_PLAYER_F,
           OBJ_EVENT_GFX_DP_PLAYER_M, OBJ_EVENT_GFX_DP_PLAYER_F,
           OBJ_EVENT_GFX_HIKER, OBJ_EVENT_GFX_LASS);
    fflush(stdout);
}

/* pc/patches/src/game_start.c.patch: the game's own new-game save init
 * (StartNewSave) behind a non-static wrapper. Reused rather than restated so
 * the start location, trainer id, appearance and the INIT_NEW_GAME flag script
 * are all correct by construction — the same path the port's save lab boots. */
extern void pc_lab_start_new_save(SaveData *saveData);

/* The session lives for the whole process. The handle is a single pointer in the
 * mod's own BSS — not an engine named heap and not overlay-backed memory — so a
 * map change or a battle transition, which free field-scoped heaps, never touch
 * it. It is created once at construction and pumped once per frame; it is
 * deliberately never freed, because process exit reclaims it and there is no
 * engine shutdown hook a mod is invited to run on.
 *
 * The session's own internal allocations — the socket buffers, the 32 KiB
 * inflate window, the frame/event queues, the entity table — all come from the
 * process (libc) heap: the client library calls malloc/calloc/realloc/free and
 * nothing else (grep mmo/src). That heap is a wholly separate allocator from the
 * engine's. Every engine named heap (HEAP_ID_FIELD1, HEAP_ID_BATTLE, the
 * per-application and overlay heaps) is carved from the emulated DS main RAM via
 * OS_AllocFromMainArena*, and Heap_Free/Heap_Destroy only ever operate inside
 * those bounds. libc's heap is outside them, so no map warp, battle transition or
 * overlay swap can reach client state. platrevamp_check_state_arena() below turns
 * that from an argument into a runtime assertion. */
static platrevamp_client *g_client;

/* Set once a session has actually been started. The HUD draws only while this is
 * true, so a boot with no server configured is byte-for-byte the vanilla port —
 * the overlay never perturbs the frame until there is a connection to report. */
static int g_started;

/* The last failure/teardown message, shown under the status while the session is
 * FAILED or DISCONNECTED (2.10's typed teardown paths land here). */
static char g_message[128];

/* The page the window and the launcher read this session's state off
 * (status_channel.h). Created only when a session is actually configured, so a
 * boot with no server leaves no page behind and looks exactly like the vanilla
 * port from the outside as well as on screen. NULL whenever there is nowhere to
 * publish — no channel named, or the page would not open — and every use is
 * guarded, because a session that cannot be reported is still a session worth
 * playing. */
static struct platrevamp_status_shm *g_status;
static uint32_t g_status_flags;

/* Whether the connection state is also painted into the guest frame. It is the
 * answer for a run nobody is watching — a frame dump, a scripted boot — where
 * the published page has no reader; a run with a window has a better surface
 * for it, so the launcher sets PLATREVAMP_HUD=0 and the game's pixels stay the
 * game's. Default on, so nothing that relied on it loses it silently. */
static int g_hud_on = 1;

/* The on-screen keyboard — the client's free-text entry path (osk.c), drawn on
 * the lower (touch) screen and driven by the pad and pen the engine already
 * samples into gSystem. It has no consumer wired into a real UI yet (chat and
 * the trade search box are later phases); PLATREVAMP_OSK=1 brings it up as a
 * standalone demo so the typing path can be seen and driven in the guest frame.
 * Default off, so a plain boot never touches it and stays byte-identical. */
static osk_state g_osk;
static int       g_osk_on;

/* PLATREVAMP_FAKE_ENTITY: inject a synthetic remote entity through the real render
 * glue so the avatar path can be seen without a second live player. Default off. */
static int g_fake_entity;

/* PLATREVAMP_FAKE_CROWD=N: the same injection, N at once, so the overworld's crowd
 * ceilings can be measured without N players. Default 0 = off. */
static int g_fake_crowd;

/* PLATREVAMP_FAKE_NAME: the name a synthetic peer is labelled with, numbered per
 * slot. NULL leaves the default. Only reaches the fake paths — a real peer's
 * name comes off its spawn packet. */
static const char *g_fake_name;

/* -------------------------------------------------------------------------- *
 * A 5x7 uppercase bitmap font and a direct-to-surface text overlay.
 *
 * The engine has no lightweight on-screen-text path — its own text is charcode
 * through the window/BG system, which needs heaps and overlay-safe memory this
 * client has not yet arranged (Phase 2.6). A HUD is not that: it is a handful of
 * glyphs painted straight into the host RGB surface the renderer just filled,
 * before the frame is published. Text is uppercased before drawing, so the font
 * is uppercase-only; an unknown printable becomes a box rather than a silent gap.
 * -------------------------------------------------------------------------- */

/* Each glyph is 7 rows, low 5 bits used, bit 4 = leftmost column. */
static const struct { char c; unsigned char rows[7]; } FONT[] = {
    { ' ', { 0x00,0x00,0x00,0x00,0x00,0x00,0x00 } },
    { 'A', { 0x0E,0x11,0x11,0x1F,0x11,0x11,0x11 } },
    { 'B', { 0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E } },
    { 'C', { 0x0E,0x11,0x10,0x10,0x10,0x11,0x0E } },
    { 'D', { 0x1E,0x11,0x11,0x11,0x11,0x11,0x1E } },
    { 'E', { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F } },
    { 'F', { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x10 } },
    { 'G', { 0x0E,0x11,0x10,0x17,0x11,0x11,0x0E } },
    { 'H', { 0x11,0x11,0x11,0x1F,0x11,0x11,0x11 } },
    { 'I', { 0x0E,0x04,0x04,0x04,0x04,0x04,0x0E } },
    { 'J', { 0x07,0x02,0x02,0x02,0x02,0x12,0x0C } },
    { 'K', { 0x11,0x12,0x14,0x18,0x14,0x12,0x11 } },
    { 'L', { 0x10,0x10,0x10,0x10,0x10,0x10,0x1F } },
    { 'M', { 0x11,0x1B,0x15,0x15,0x11,0x11,0x11 } },
    { 'N', { 0x11,0x11,0x19,0x15,0x13,0x11,0x11 } },
    { 'O', { 0x0E,0x11,0x11,0x11,0x11,0x11,0x0E } },
    { 'P', { 0x1E,0x11,0x11,0x1E,0x10,0x10,0x10 } },
    { 'Q', { 0x0E,0x11,0x11,0x11,0x15,0x12,0x0D } },
    { 'R', { 0x1E,0x11,0x11,0x1E,0x14,0x12,0x11 } },
    { 'S', { 0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E } },
    { 'T', { 0x1F,0x04,0x04,0x04,0x04,0x04,0x04 } },
    { 'U', { 0x11,0x11,0x11,0x11,0x11,0x11,0x0E } },
    { 'V', { 0x11,0x11,0x11,0x11,0x11,0x0A,0x04 } },
    { 'W', { 0x11,0x11,0x11,0x15,0x15,0x15,0x0A } },
    { 'X', { 0x11,0x11,0x0A,0x04,0x0A,0x11,0x11 } },
    { 'Y', { 0x11,0x11,0x0A,0x04,0x04,0x04,0x04 } },
    { 'Z', { 0x1F,0x01,0x02,0x04,0x08,0x10,0x1F } },
    { '0', { 0x0E,0x11,0x13,0x15,0x19,0x11,0x0E } },
    { '1', { 0x04,0x0C,0x04,0x04,0x04,0x04,0x0E } },
    { '2', { 0x0E,0x11,0x01,0x06,0x08,0x10,0x1F } },
    { '3', { 0x1F,0x02,0x04,0x02,0x01,0x11,0x0E } },
    { '4', { 0x02,0x06,0x0A,0x12,0x1F,0x02,0x02 } },
    { '5', { 0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E } },
    { '6', { 0x06,0x08,0x10,0x1E,0x11,0x11,0x0E } },
    { '7', { 0x1F,0x01,0x02,0x04,0x08,0x08,0x08 } },
    { '8', { 0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E } },
    { '9', { 0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C } },
    { '.', { 0x00,0x00,0x00,0x00,0x00,0x0C,0x0C } },
    { ':', { 0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00 } },
    { '-', { 0x00,0x00,0x00,0x1F,0x00,0x00,0x00 } },
    { '/', { 0x01,0x02,0x02,0x04,0x08,0x08,0x10 } },
    { '!', { 0x04,0x04,0x04,0x04,0x04,0x00,0x04 } },
    { '(', { 0x02,0x04,0x08,0x08,0x08,0x04,0x02 } },
    { ')', { 0x08,0x04,0x02,0x02,0x02,0x04,0x08 } },
    { ',', { 0x00,0x00,0x00,0x00,0x0C,0x04,0x08 } },
    { '?', { 0x0E,0x11,0x01,0x06,0x04,0x00,0x04 } },
    { '\'',{ 0x04,0x04,0x04,0x00,0x00,0x00,0x00 } },
};
/* Drawn for any printable the table has no glyph for. */
static const unsigned char GLYPH_BOX[7] = { 0x1F,0x11,0x11,0x11,0x11,0x11,0x1F };

#define GLYPH_W 5
#define GLYPH_H 7
#define CELL_W  6   /* glyph plus one column of spacing */

static const unsigned char *glyph_for(char c)
{
    unsigned i;

    if (c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 'A');
    for (i = 0; i < sizeof FONT / sizeof FONT[0]; i++) {
        if (FONT[i].c == c)
            return FONT[i].rows;
    }
    return GLYPH_BOX;
}

static void fill_rect(uint32_t *surf, int x, int y, int w, int h, uint32_t color)
{
    int px, py;

    for (py = y; py < y + h; py++) {
        if (py < 0 || py >= PC_VIDEO_HEIGHT)
            continue;
        for (px = x; px < x + w; px++) {
            if (px < 0 || px >= PC_VIDEO_WIDTH)
                continue;
            surf[py * PC_VIDEO_WIDTH + px] = color;
        }
    }
}

static void draw_char(uint32_t *surf, int x, int y, char c, uint32_t color, int s)
{
    const unsigned char *g = glyph_for(c);
    int row, col;

    for (row = 0; row < GLYPH_H; row++) {
        for (col = 0; col < GLYPH_W; col++) {
            if (g[row] & (1u << (GLYPH_W - 1 - col)))
                fill_rect(surf, x + col * s, y + row * s, s, s, color);
        }
    }
}

/* A line of text with a dark bar behind it, so it reads over any picture. */
static void draw_line(uint32_t *surf, int x, int y, const char *text,
                      uint32_t color, int s)
{
    int n = (int)strlen(text);
    int cx = x;
    int i;

    fill_rect(surf, x - 1, y - 1, n * CELL_W * s + 1, GLYPH_H * s + 2, 0x00101018u);
    for (i = 0; i < n; i++) {
        draw_char(surf, cx, y, text[i], color, s);
        cx += CELL_W * s;
    }
}

/* State colours: grey idle, amber in-flight, cyan authed, green in-world, red
 * failed — so the state reads at a glance before the word is even parsed. */
static uint32_t status_color(platrevamp_status st)
{
    switch (st) {
    case PLATREVAMP_DISCONNECTED:    return 0x00808080u;
    case PLATREVAMP_AUTHED:          return 0x0040D0FFu;
    case PLATREVAMP_IN_GAME:         return 0x0040FF60u;
    case PLATREVAMP_FAILED:          return 0x00FF5050u;
    default:                      return 0x00FFD040u;
    }
}

/* The renderer wrapper. pc_gpu2d_render fills the surfaces from guest state;
 * this then paints the HUD on top of the upper screen, before the frame is
 * published or dumped. Installed once the engine's own renderer is in place
 * (platrevamp_mod_frame), and it calls that renderer by name — the sole install
 * site in the port is pc_gpu2d_install, so this reproduces it exactly. */
#define PLATREVAMP_RENDERER_NAME "platrevamp-hud"

/* Which surface is the lower (touch) screen — the one the OSK draws into and the
 * one the pen coordinates address. pc_video_upper_engine() names the top; the
 * other engine is the bottom. */
static int lower_engine(void)
{
    return pc_video_upper_engine() == PC_VIDEO_MAIN ? PC_VIDEO_SUB : PC_VIDEO_MAIN;
}

/* Paint the keyboard and the line typed so far into the lower-screen surface.
 * Geometry and labels come straight from the widget, so the drawn cell and the
 * pen hit-test share one source of truth. */
static void draw_osk(void)
{
    uint32_t *surf = pc_video_surface(lower_engine());
    int i, n;
    char typed[OSK_MAX_TEXT + 1];
    size_t t, tn;

    if (surf == NULL)
        return;

    n = osk_key_count(&g_osk);
    for (i = 0; i < n; i++) {
        osk_key_view v;
        uint32_t bg, fg;

        osk_get_key(&g_osk, i, &v);
        bg = v.selected ? 0x00305888u : 0x00181820u;
        fg = v.selected ? 0x00FFFFFFu : 0x00B0B0C0u;
        fill_rect(surf, v.x, v.y, v.w, v.h, bg);
        draw_char(surf, v.x + (v.w - GLYPH_W) / 2, v.y + (v.h - GLYPH_H) / 2,
                  v.label[0], fg, 1);
    }

    /* The typed line, low byte of each unit (the layout is ASCII). */
    tn = osk_text_len(&g_osk);
    if (tn > OSK_MAX_TEXT)
        tn = OSK_MAX_TEXT;
    for (t = 0; t < tn; t++)
        typed[t] = (char)(g_osk.text[t] & 0x7F);
    typed[tn] = '\0';
    draw_line(surf, 4, 8, tn ? typed : "TYPE...", 0x0040FF60u, 2);
}

/* Defined below, beside the avatar cache it walks. */
static void draw_labels(uint64_t frame);

static void platrevamp_render(uint64_t frame)
{
    pc_gpu2d_render(frame);

    /* Before the HUD, so a status line drawn at the top of the screen is never
     * covered by a nameplate that happens to project under it, and after the
     * engine's renderer, so the 3D transform the labels are projected with is
     * the one this frame was drawn by. */
    draw_labels(frame);

    if (g_osk_on)
        draw_osk();

    if (g_client != NULL && g_started && g_hud_on) {
        platrevamp_status st = platrevamp_client_status(g_client);
        uint32_t *surf = pc_video_surface(pc_video_upper_engine());
        char line[40];
        const char *name = platrevamp_status_name(st);
        size_t k = strlen(name);

        if (k > sizeof line - 6)
            k = sizeof line - 6;
        memcpy(line, "NET: ", 5);
        memcpy(line + 5, name, k);
        line[5 + k] = '\0';
        draw_line(surf, 4, 4, line, status_color(st), 2);

        if ((st == PLATREVAMP_FAILED || st == PLATREVAMP_DISCONNECTED) && g_message[0] != '\0')
            draw_line(surf, 4, 22, g_message, status_color(st), 1);
    }
}

/* Runs before the engine's main(). Allocating the client here is the cheapest
 * honest proof that libplatrevamp is linked, callable and ABI-compatible in this
 * process, and it opens no socket, so a boot with no server behaves like any
 * other boot. The handle is kept (not freed) so the per-frame pump has something
 * to drive. */
__attribute__((constructor)) static void platrevamp_announce(void)
{
    g_client = platrevamp_client_new();

    if (g_client == NULL) {
        printf("platrevamp: " MMO_CLIENT_VERSION " linked, but the client would not allocate\n");
        return;
    }

    printf("platrevamp: %s %s in-process, status %s\n",
        MMO_CLIENT_NAME,
        MMO_CLIENT_VERSION,
        platrevamp_status_name(platrevamp_client_status(g_client)));
}

/* Boot straight into a map, skipping the title screen and the Rowan intro.
 *
 * Called once from NitroMain, before the frame loop, at the point the port
 * decides which application to enqueue. When it returns non-zero the engine
 * enqueues the field new-save application directly (main.c patch), so a cold
 * start lands the player standing in a map instead of walking the local
 * new-game flow — the entry point the join FSM will plug into.
 *
 * The state seated here is a *local* new save (the game's own StartNewSave):
 * a placeholder standing in for the server's WorldState, which a later phase
 * seats into these same blocks once the game session is joined. Until then a
 * boot-into-world binary is a client that opens in the overworld rather than a
 * demo that opens on the title.
 *
 * Gated on PLATREVAMP_BOOT_WORLD, default off, so a plain boot is byte-identical
 * to the vanilla port. Set it with PLATREVAMP_SERVER to boot into a connected
 * session: the field comes up while the netcode holds a live login.
 */
int platrevamp_boot_into_world(void *saveDataVoid)
{
    const char *s = getenv("PLATREVAMP_BOOT_WORLD");

    if (s == NULL || s[0] == '\0' || s[0] == '0')
        return 0;

    pc_lab_start_new_save((SaveData *)saveDataVoid);
    printf("platrevamp: booting straight into the overworld\n");
    return 1;
}

/* Whether the overworld may start a wild encounter on its own. It may not: the
 * server owns whether and when a wild encounter happens, so the field's per-step
 * random roll is cut and a battle begins only when the server sends one. The
 * engine's Field_CheckWildEncounter consults this (a mod patch), so with local
 * encounters off the RNG roll is never even reached.
 *
 * PLATREVAMP_LOCAL_ENCOUNTERS=1 restores the engine's own roll — a measurement seam
 * for comparing the two behaviours, not a mode the client runs in. Default off. */
int platrevamp_local_encounters_enabled(void)
{
    const char *s = getenv("PLATREVAMP_LOCAL_ENCOUNTERS");
    return s != NULL && s[0] != '\0' && s[0] != '0';
}

/* Kick off a session if PLATREVAMP_SERVER names one ("host" or "host:port").
 * Unset or empty is the default: no session starts and the per-frame pump is a
 * no-op on the idle client, so the game boots exactly as the vanilla port does.
 *
 * The session goes all the way to IN_GAME — login, the game-server handoff,
 * character select, JoinResponse and the world-state acks — one non-blocking
 * step per frame. PLATREVAMP_CHARACTER names the row (empty / unset takes the
 * first of the ordered list). PLATREVAMP_GAMEPORT overrides the port the login
 * server advertised, the same override the CLI's --gameport is. */
/* Copy an environment string into a static buffer, or fall back to a default.
 * The client keeps the pointer for the session's lifetime, so it cannot borrow
 * the volatile getenv() return. */
static const char *env_or(const char *name, const char *fallback,
                          char *buf, size_t bufsz)
{
    const char *v = getenv(name);
    if (v == NULL || v[0] == '\0')
        return fallback;
    size_t n = strlen(v);
    if (n >= bufsz)
        n = bufsz - 1;
    memcpy(buf, v, n);
    buf[n] = '\0';
    return buf;
}

/*
 * Open the page this session's state is published on, beside the frame page and
 * named after it. The game creates it because the game is the only party that
 * knows: the window may not exist yet and the launcher never sees the wire.
 *
 * No PC_VIEW is a run nobody is watching — a dump, a script, a headless boot —
 * so there is no page and no cost, exactly as the port treats the frame page.
 * Every failure here is reported and then ignored: a session whose state cannot
 * be published is still a session, and refusing to play because the shell
 * cannot be told about it would be the worse answer.
 */
static void status_page_open(void)
{
    const char *chan = getenv("PC_VIEW");
    char name[128];
    struct platrevamp_status_shm *s;
    void *p;
    int fd;

    if (chan == NULL || chan[0] == '\0')
        return;
    snprintf(name, sizeof name, "%s%s", chan, PLATREVAMP_STATUS_SUFFIX);

    fd = shm_open(name, O_CREAT | O_RDWR, 0600);
    if (fd < 0) {
        fprintf(stderr, "platrevamp: no status page '%s' (%s); the game still "
                        "runs, the shell just cannot say how it is doing\n",
                name, strerror(errno));
        return;
    }
    if (ftruncate(fd, (off_t)sizeof *s) != 0) {
        fprintf(stderr, "platrevamp: cannot size the status page: %s\n",
                strerror(errno));
        close(fd);
        return;
    }
    p = mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) {
        fprintf(stderr, "platrevamp: cannot map the status page: %s\n",
                strerror(errno));
        return;
    }

    /* Zeroed first, then the magic LAST: a reader that finds the page mid-setup
     * sees no magic and waits, rather than reading a previous session's words
     * out of a page this one has not filled in yet. */
    s = (struct platrevamp_status_shm *)p;
    memset(s, 0, sizeof *s);
    s->version = PLATREVAMP_STATUS_VERSION;
    s->writer = (uint32_t)getpid();
    __atomic_store_n(&s->magic, PLATREVAMP_STATUS_MAGIC, __ATOMIC_RELEASE);
    g_status = s;
}

/*
 * Publish the client's state when it has moved. Called every frame; a frame in
 * which nothing changed writes nothing, so a reader's `gen` counts transitions
 * and not frames.
 *
 * WAS_LIVE is sticky once the session authenticates, because it is what turns
 * one state into two sentences: FAILED before it means the server declined,
 * FAILED after it means the link broke, and DISCONNECTED only ends a session at
 * all once there was one to end.
 */
static void status_page_publish(void)
{
    static uint32_t last_state = 0xFFFFFFFFu;
    static char last_reason[PLATREVAMP_STATUS_REASON];
    uint32_t st;
    const char *reason;

    if (g_status == NULL || g_client == NULL || !g_started)
        return;

    st = (uint32_t)platrevamp_client_status(g_client);
    if (st == PLATREVAMP_ST_AUTHED || st == PLATREVAMP_ST_REQUESTING_GAME ||
        st == PLATREVAMP_ST_JOINING_GAME || st == PLATREVAMP_ST_IN_GAME)
        g_status_flags |= PLATREVAMP_STATUS_F_WAS_LIVE;

    /* The message only means anything where it is shown: carrying the last
     * failure's words into a fresh CONNECTING would caption a working connect
     * with the reason the previous one broke. */
    reason = (st == PLATREVAMP_ST_FAILED || st == PLATREVAMP_ST_DISCONNECTED)
                 ? g_message : "";

    if (st == last_state && strncmp(reason, last_reason, sizeof last_reason) == 0)
        return;
    last_state = st;
    snprintf(last_reason, sizeof last_reason, "%s", reason);
    platrevamp_status_publish(g_status, st, g_status_flags, reason);
}

static void maybe_start_from_env(void)
{
    static char host[256];
    static char user[64];
    static char pass[64];
    static char character[64];
    const char *s = getenv("PLATREVAMP_SERVER");
    if (s == NULL || s[0] == '\0')
        return;

    size_t n = strlen(s);
    if (n >= sizeof(host))
        n = sizeof(host) - 1;
    memcpy(host, s, n);
    host[n] = '\0';

    /* Split a trailing ":port"; a bare host keeps the client's default of 2106. */
    u16 port = 0;
    char *colon = strrchr(host, ':');
    if (colon != NULL) {
        *colon = '\0';
        port = (u16)strtoul(colon + 1, NULL, 10);
    }

    /* User and pass are overridable so two clients on one machine can hold two
     * distinct sessions; the default stays the dev "test" account. */
    platrevamp_config cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.host = host;
    cfg.login_port = port;
    cfg.user = env_or("PLATREVAMP_USER", "test", user, sizeof(user));
    cfg.pass = env_or("PLATREVAMP_PASS", "test", pass, sizeof(pass));
    cfg.mode = PLATREVAMP_MODE_GAME_JOIN;
    {
        const char *ch = getenv("PLATREVAMP_CHARACTER");

        if (ch != NULL && ch[0] != '\0') {
            cfg.select_name = env_or("PLATREVAMP_CHARACTER", "",
                                     character, sizeof(character));
            cfg.select_how = PLATREVAMP_SELECT_NAME;
        }
    }
    {
        const char *gp = getenv("PLATREVAMP_GAMEPORT");

        if (gp != NULL && gp[0] != '\0')
            cfg.game_port = (u16)strtoul(gp, NULL, 10);
    }

    if (platrevamp_client_start(g_client, &cfg) != 0) {
        printf("platrevamp: could not start a session to %s\n", host);
    } else {
        printf("platrevamp: connecting to %s (port %u) as %s\n",
               host, port ? port : 2106, cfg.user);
    }
    /* The connect is under way (or already FAILED); either is a state worth
     * showing, so the HUD is live from here on. */
    g_started = 1;
    g_status_flags |= PLATREVAMP_STATUS_F_SESSION;
    status_page_open();
    status_page_publish();
}

/* True if p lies inside the emulated DS main RAM — the region every engine named
 * heap is carved from. Checks both the main arena and the extended arena, since
 * heap.c allocates HEAP_ID_* from OS_AllocFromMainExArenaHi as well as the low
 * arena. OS_GetInitArena* return the arena's full extent at OS init (before any
 * heap is carved), so the range covers every heap the engine can ever create,
 * not just the ones live right now. A disabled ex-arena reports [0,0), skipped. */
static int addr_in_engine_arena(const void *p)
{
    uintptr_t a = (uintptr_t)p;
    const OSArenaId ids[2] = { OS_ARENA_MAIN, OS_ARENA_MAINEX };
    int i;

    for (i = 0; i < 2; i++) {
        uintptr_t lo = (uintptr_t)OS_GetInitArenaLo(ids[i]);
        uintptr_t hi = (uintptr_t)OS_GetInitArenaHi(ids[i]);
        if (lo && hi && a >= lo && a < hi)
            return 1;
    }
    return 0;
}

/* Prove — once, at runtime — that client state lives off the engine's freeable
 * memory, and make the wrong answer fail here instead of at a corrupt read three
 * frames after a map change. Runs on the first frame rather than in the mod
 * constructor because the constructor precedes OS_InitArena, when the bounds do
 * not exist yet. If a future change ever routes client state through an engine
 * named heap, the address lands inside the arena and this aborts at once, naming
 * exactly what is wrong. */
static void platrevamp_check_state_arena(void)
{
    const void *lo = OS_GetInitArenaLo(OS_ARENA_MAIN);
    const void *hi = OS_GetInitArenaHi(OS_ARENA_MAIN);

    if (g_client == NULL)
        return;

    if (addr_in_engine_arena(g_client)) {
        fprintf(stderr,
            "platrevamp: FATAL: client state %p is inside the engine's freeable "
            "arena [%p,%p) — a map change, battle or overlay swap will free it "
            "underneath the session. Client state must come from the process "
            "(libc) heap, never an engine named heap.\n",
            (void *)g_client, lo, hi);
        fflush(NULL);
        abort();
    }

    printf("platrevamp: client state %p is off the engine arena "
           "(main [%p,%p)) — outlives map, battle and overlay teardown\n",
           (void *)g_client, lo, hi);
}

/* Drive the on-screen keyboard from the engine's already-debounced input.
 * gSystem holds this frame's edges (pressedKeys), autorepeat (for held D-pad
 * navigation) and the calibrated pen; the widget turns them into navigation,
 * activation and taps. Reading gSystem here — not in the renderer — keeps the
 * renderer a pure function of mod state, the same rule the HUD follows. */
static void drive_osk(void)
{
    u32 rep = gSystem.pressedKeysRepeatable;
    u32 hit = gSystem.pressedKeys;

    if (rep & PAD_KEY_UP)    osk_move(&g_osk, OSK_UP);
    if (rep & PAD_KEY_DOWN)  osk_move(&g_osk, OSK_DOWN);
    if (rep & PAD_KEY_LEFT)  osk_move(&g_osk, OSK_LEFT);
    if (rep & PAD_KEY_RIGHT) osk_move(&g_osk, OSK_RIGHT);
    if (hit & PAD_BUTTON_A)  osk_activate(&g_osk);
    if (hit & PAD_BUTTON_B)  osk_backspace(&g_osk);

    if (gSystem.touchPressed)
        osk_pen(&g_osk, gSystem.touchX, gSystem.touchY);

    if (osk_committed(&g_osk)) {
        char line[OSK_MAX_TEXT + 1];
        size_t i, n = osk_text_len(&g_osk);
        for (i = 0; i < n; i++)
            line[i] = (char)(g_osk.text[i] & 0x7F);
        line[n] = '\0';
        printf("platrevamp: keyboard committed \"%s\"\n", line);
        osk_reset(&g_osk);
    }
}

/* -------------------------------------------------------------------------- *
 * Remote-avatar glue: turn the client's SPAWN/STEP/TURN/DESPAWN render events
 * into real field avatars.
 *
 * The client owns the reconcile model (entity.c): it already quantises the sparse
 * server stream into one-tile, cadence-paced steps and hands them up as events.
 * This glue is the thin half the model's header describes — it applies each event
 * to a PlayerAvatar the same way the engine's own Underground remote-player code
 * does (PlayerAvatar_New + the 0x100+slot local-id band + a directional walk
 * action), but driven by our socket instead of the dead DS radio. It touches the
 * engine only through the read-only field API, and only while a map is live.
 * -------------------------------------------------------------------------- */

/* One PlayerAvatar per render slot (the model caps slots at the engine's 8-wide
 * remote band). Indexed by event.entity.slot. These pointers live in the field's
 * object table, which a map change tears down and rebuilds (field_map_change.c:
 * MapObjectMan_DeleteAll + _Delete, then MapObjectMan_New) — so after the local
 * player crosses to a new map they are dangling. They are never dereferenced
 * without avatar_live() first confirming the object is still registered in the
 * *current* table, and forgotten (not deleted) when it is not. */
static PlayerAvatar *g_avatars[PLATREVAMP_ENTITY_NETID_CEIL];

/* The map the tracked remote entities belong to. When the local player crosses to
 * a different map the interest set changes wholesale: the server stops sending the
 * old map's players and re-streams the new map's from scratch, so the model must
 * be cleared or a re-sent id collides with a stale one (platrevamp_entity_spawn
 * rejects a duplicate id). mapHeaderID is the interest identity and, being an id
 * rather than a pointer, is immune to the address reuse that makes the object-table
 * pointer an unreliable rebuild signal. A same-map object-table rebuild keeps the
 * same interest set, so the model is deliberately left intact there and the
 * per-event avatar_live() check alone keeps the stale avatar pointers safe. */
static struct {
    FieldSystem *fs;
    int          mapId;
    int          valid;
} g_field_epoch;

/* Drop every cached avatar pointer without deleting through it. Used when the
 * object table they lived in has already been freed by the engine — deleting a
 * dangling PlayerAvatar would be a use-after-free, so the table's own teardown is
 * left to reclaim them and we simply forget the pointers. */
static long g_avatar_deletes; /* remote-band MapObject_Delete calls seen */
static long g_avatar_frees;   /* of those, ones that matched a cached avatar */

static void forget_avatars(void)
{
    memset(g_avatars, 0, sizeof g_avatars);
    platrevamp_label_clear_all();
}

/* A remote player is TWO allocations and only one of them is the map's.
 *
 * `PlayerAvatar_New` puts a MapObject in the map's object table -- which the map
 * change throws away wholesale -- and takes a separate 192 bytes of
 * HEAP_ID_FIELD2 for the PlayerAvatar itself, which it does not, because FIELD2
 * outlives every map change. Dropping the pointer, which is what forgetting an
 * avatar used to mean, left those 192 bytes behind for good. Measured over a
 * map sweep with twelve remote players: FIELD2's free space fell by exactly 2304
 * bytes at every map change and never came back, which is about twenty-seven map
 * changes short of a field that will not load. With no crowd it did not move at
 * all, and that is what named it as ours rather than the engine's.
 *
 * The hook is on MapObject_Delete because that is the only point every path goes
 * through. An ordinary map change does NOT rebuild the object table: it walks it
 * and deletes the objects the new map has no use for, one at a time. A table
 * that IS rebuilt (FieldMapChange_DeleteObjects) reaches the same function via
 * MapObjectMan_DeleteAll, and so does a single remote player leaving.
 *
 * Freeing only the PlayerAvatar here and letting MapObject_Delete carry on with
 * the object half keeps one owner for each allocation. `Heap_FreeExplicit` names
 * the heap it expects, so a pointer that is somehow not a live FIELD2 block trips
 * the engine's own assertion -- which this build now reports -- rather than
 * quietly corrupting a heap. */
void platrevamp_map_object_deleting(void *mapObjVoid)
{
    MapObject *mapObj = mapObjVoid;
    PlayerAvatar *av;
    u32 localid;
    int slot;

    if (mapObj == NULL)
        return;

    localid = MapObject_GetLocalID(mapObj);
    if (localid < PLATREVAMP_ENTITY_LOCALID_BASE)
        return;

    slot = (int)(localid - PLATREVAMP_ENTITY_LOCALID_BASE);
    if (slot >= PLATREVAMP_ENTITY_NETID_CEIL)
        return;

    g_avatar_deletes++;
    av = g_avatars[slot];
    if (av == NULL || PlayerAvatar_GetMapObject(av) != mapObj)
        return;

    g_avatar_frees++;
    g_avatars[slot] = NULL;
    platrevamp_label_clear(slot);
    Heap_FreeExplicit(HEAP_ID_FIELD2, av);
}

/* HEAP_ID_FIELD2 itself is about to be destroyed -- called from the field
 * system's own teardown. Every avatar allocation goes with the heap, so this
 * drops the pointers and frees nothing: freeing into a heap that is being
 * destroyed, or into the different FIELD2 the next field system creates, is how
 * a cache like this corrupts one. It is also what lets the hook above assume the
 * avatar it found is a block of the FIELD2 that is up now. */
void platrevamp_field_heap_destroyed(void)
{
    forget_avatars();
}

/* True if slot's cached avatar is still registered in the current object table.
 * Safe across a table rebuild: it queries the live table by the avatar's local id
 * and never dereferences the cached PlayerAvatar (which a map change may have
 * freed). A rebuilt table holds no object in the 0x100+ remote band until we
 * respawn one, so a stale pointer reads as not-live and is forgotten here,
 * before any caller can dereference it. fs must be non-NULL and settled. */
static int avatar_live(FieldSystem *fs, int slot)
{
    if (g_avatars[slot] == NULL)
        return 0;
    if (MapObjMan_LocalMapObjByIndex(fs->mapObjMan,
                                     PLATREVAMP_ENTITY_LOCALID_BASE + slot) == NULL) {
        g_avatars[slot] = NULL;
        return 0;
    }
    return 1;
}

/* The engine's own "the field is safe to touch this frame" test, copied from
 * pc/src/pc_lab.c's lab_field_settled: a live running map with no map-change task
 * in flight and no child process (a battle or menu) stacked on top. False during
 * the title, a transition or a battle, so a stale/again-NULL field is never
 * dereferenced. */
static int field_settled(FieldSystem *fs)
{
    return fs != NULL
        && fs->task == NULL
        && FieldSystem_IsRunningFieldMap(fs)
        && !FieldSystem_HasChildProcess(fs);
}

/* What a real map load left free, under PLATREVAMP_HEAP_REPORT=1.
 *
 * A measurement instrument and nothing else: the field heaps are sized against
 * APPLICATION's spare (platrevamp_heap.c), and that number is only knowable with a
 * map actually up. Twice per map -- once the frame the field settles, and again
 * once a crowd on it has had time to spawn, because the second number is the one
 * a raised capacity is spent from. */
/* Every labelled remote player, projected and painted, at the moment the frame
 * is otherwise finished. Walks the avatar cache rather than the object table so
 * a label is drawn for exactly the avatars this client put on the map, and takes
 * the same settled test the event path does, because an object table being torn
 * down has nothing worth a position. */
static void draw_labels(uint64_t frame)
{
    FieldSystem *fs = pc_lab_field_system();
    int slot;

    if (!field_settled(fs))
        return;

    platrevamp_label_frame(frame);

    for (slot = 0; slot < PLATREVAMP_ENTITY_NETID_CEIL; slot++) {
        if (!avatar_live(fs, slot))
            continue;
        platrevamp_label_draw_for(slot, PlayerAvatar_GetMapObject(g_avatars[slot]));
    }
}

static int cached_avatars(void)
{
    int slot, n = 0;

    for (slot = 0; slot < PLATREVAMP_ENTITY_NETID_CEIL; slot++) {
        if (g_avatars[slot] != NULL)
            n++;
    }

    return n;
}

/* What the field was actually built with, read back where it can be read back.
 * The object table is the engine's own accessor over the table it built, so this
 * says 64 rather than 80 if the patch that carries our number stopped applying.
 * The other two pools have no getter -- FieldEffectManager keeps its list count
 * private and the texture pool's is inside ov5_021ECC20 -- so those two are what
 * the field asked for at the engine's call site, and are labelled as such. */
static void pool_report(const FieldSystem *fs)
{
    extern int platrevamp_overworld_anim_capacity(void);
    extern int platrevamp_texture_slot_capacity(void);

    fprintf(stderr,
            "platrevamp: pools -- map objects %d built, anims %d asked,"
            " textures %d asked\n",
            MapObjectMan_GetMaxObjects(fs->mapObjMan),
            platrevamp_overworld_anim_capacity(),
            platrevamp_texture_slot_capacity());
    fflush(stderr);
}

static void heap_report_tick(const FieldSystem *fs, int settled, int mapId)
{
    extern void platrevamp_heap_report(const char *when);
    extern int platrevamp_heap_report_enabled(void);
    static int reported_map = -2;
    static long since;

    if (!platrevamp_heap_report_enabled())
        return;

    /* Deliberately not reset when the field stops being settled: the settle test
     * flaps around a transition, and a report per flap buries the one line per
     * map that says anything. */
    if (!settled) {
        return;
    }

    if (reported_map != mapId) {
        reported_map = mapId;
        since = 0;
        platrevamp_heap_report("map settled");
        if (fs != NULL) {
            pool_report(fs);
        }
        fprintf(stderr, "platrevamp: avatars -- %ld remote deletes, %ld freed,"
                " %d cached\n", g_avatar_deletes, g_avatar_frees, cached_avatars());
    } else if (++since == 300) {
        platrevamp_heap_report("300 frames on");
    }
}

/* Map an engine facing DIR_* to the D-pad key the engine's movement-action lookup
 * expects, so a step reuses PlayerAvatar_GetMovementActionAnimCode exactly as
 * CommPlayer_MoveClient does. */
static u16 pad_from_dir(int dir)
{
    switch (dir) {
    case DIR_NORTH: return PAD_KEY_UP;
    case DIR_SOUTH: return PAD_KEY_DOWN;
    case DIR_WEST:  return PAD_KEY_LEFT;
    case DIR_EAST:  return PAD_KEY_RIGHT;
    default:        return 0;
    }
}

/* How many slots of the map's object table nobody is using. The table holds the
 * local player, every scripted NPC the map file lists and every remote player
 * drawn on it, and the engine's answer to a full one is a NULL that
 * PlayerAvatar_AddMapObject asserts on and then writes through -- so a spawn
 * that would fill it is refused here instead, while there is still something to
 * return. MapObjectMan_FindObjectWithStatus is the engine's own walk of the
 * table; MAP_OBJ_STATUS_0 is its in-use bit. */
static int map_objects_free(FieldSystem *fs)
{
    MapObject *obj = NULL;
    int idx = 0;
    int used = 0;

    while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx,
                                             MAP_OBJ_STATUS_0)) {
        used++;
    }

    return MapObjectMan_GetMaxObjects(fs->mapObjMan) - used;
}

/* Slots kept back from remote players for the map's own use: a script that
 * spawns an NPC, a follower, a field effect. They are added without asking, and
 * a crowd that has taken the last slot turns one of those into the NULL write
 * above. Four is a reserve rather than a measurement -- how many objects one
 * script may add at once was not measured -- and the trap in platrevamp_crowd.c is
 * what says so if four turns out to be too few. */
#define PLATREVAMP_MAP_OBJECT_RESERVE 4

/* Apply one render event to the avatar in its slot. fs must already be settled. */
static void apply_entity_event(FieldSystem *fs, const platrevamp_event *ev)
{
    int slot = ev->entity.slot;
    if (slot < 0 || slot >= PLATREVAMP_ENTITY_NETID_CEIL)
        return;

    switch (ev->kind) {
    case PLATREVAMP_EV_ENTITY_SPAWN: {
        MapObject *stale;
        PlayerAvatar *av;

        /* Replace any avatar or leftover object already in this slot's band —
         * the engine does the same reclaim before adding a remote player.
         * avatar_live() forgets a pointer left dangling by a table rebuild
         * without deleting through it, so only a genuinely live avatar is deleted. */
        if (avatar_live(fs, slot)) {
            PlayerAvatar *old = g_avatars[slot];

            /* Uncache before deleting: PlayerAvatar_Delete goes through
             * MapObject_Delete, whose hook frees a still-cached avatar's struct,
             * and PlayerAvatar_Free would then free it a second time. */
            g_avatars[slot] = NULL;
            PlayerAvatar_Delete(old);
        }
        stale = MapObjMan_LocalMapObjByIndex(fs->mapObjMan, ev->entity.localid);
        if (stale != NULL)
            MapObject_Delete(stale);

        /* The cull. Refusing to draw one player is a missing sprite; letting the
         * engine run out of objects is a write through NULL. PLATREVAMP_CROWD_NO_CULL
         * takes it off, which is how tests/crowd_test.sh reaches the engine's own
         * trap on purpose -- a guard nothing ever gets past is a guard nobody has
         * seen work. */
        if (getenv("PLATREVAMP_CROWD_NO_CULL") == NULL
            && map_objects_free(fs) <= PLATREVAMP_MAP_OBJECT_RESERVE) {
            static int said;
            if (!said) {
                said = 1;
                printf("platrevamp: the map's object table is full (%d slots) --"
                       " remote players past this one are not drawn\n",
                       MapObjectMan_GetMaxObjects(fs->mapObjMan));
                fflush(stdout);
            }
            break;
        }

        av = PlayerAvatar_New(fs->mapObjMan, ev->entity.x, ev->entity.z,
                              ev->entity.dir, 0x0, ev->entity.gender,
                              ev->entity.version, NULL);
        if (av == NULL)
            break;
        MapObject_SetLocalID(PlayerAvatar_GetMapObject(av), (u32)ev->entity.localid);
        g_avatars[slot] = av;
        platrevamp_label_set(slot, ev->entity.name);
        {
            MapObject *obj = PlayerAvatar_GetMapObject(av);
            u32 before = MapObject_GetGraphicsID(obj);
            int want = ev->entity.has_body ? ev->entity.gfx : -1;
            const char *fg = getenv("PLATREVAMP_FAKE_GFX");

            /* PLATREVAMP_FAKE_GFX=N applies one id to the whole crowd; a
             * comma-list cycles. A body on the event wins. */
            if (want < 0 && fg != NULL && fg[0] != '\0') {
                int n = 0, pick = slot;
                const char *p = fg;

                while (*p) {
                    char *end;
                    long v = strtol(p, &end, 0);

                    if (end == p)
                        break;
                    if (n == pick) {
                        want = (int)v;
                        break;
                    }
                    n++;
                    p = (*end == ',') ? end + 1 : end;
                    if (*end != ',' && n > pick)
                        want = (int)v;
                }
                if (want < 0 && n > 0) {
                    /* wrap the list */
                    int i = 0;

                    p = fg;
                    pick %= n;
                    while (*p) {
                        char *end;
                        long v = strtol(p, &end, 0);

                        if (end == p)
                            break;
                        if (i == pick) {
                            want = (int)v;
                            break;
                        }
                        i++;
                        p = (*end == ',') ? end + 1 : end;
                    }
                }
            }
            if (want >= 0 && (u32)want != before) {
                sub_02061AB4(obj, want);
                printf("platrevamp: appearance slot %d gfx %u -> %u (live=%d)\n",
                       slot, before, MapObject_GetGraphicsID(obj),
                       avatar_live(fs, slot));
                fflush(stdout);
            } else {
                printf("platrevamp: appearance slot %d gfx %u (gender %d version %d)\n",
                       slot, before, ev->entity.gender, ev->entity.version);
                fflush(stdout);
            }
        }
        break;
    }
    case PLATREVAMP_EV_ENTITY_STEP: {
        PlayerAvatar *av;
        u16 pad;
        u32 anim;

        if (!avatar_live(fs, slot))
            break;
        av = g_avatars[slot];
        pad = pad_from_dir(ev->entity.dir);
        /* actionSpeed 2 = walk, isRunning 1, collision 0 — the normal-step call
         * from CommPlayer_MoveClient. The action both animates and advances the
         * MapObject one tile, keeping the drawn avatar on the model's tile. */
        anim = PlayerAvatar_GetMovementActionAnimCode(av, pad, pad, 2, 1, 0);
        if (anim != 0xff)
            PlayerAvatar_SetMapObjMovement(av, (enum MovementAction)anim, 1);
        break;
    }
    case PLATREVAMP_EV_ENTITY_TURN: {
        if (avatar_live(fs, slot))
            PlayerAvatar_TryFace(g_avatars[slot], ev->entity.dir);
        break;
    }
    case PLATREVAMP_EV_ENTITY_DESPAWN: {
        /* A leave that arrives after a table rebuild has nothing live to delete;
         * avatar_live() forgets the dangling pointer rather than freeing it. */
        if (avatar_live(fs, slot)) {
            PlayerAvatar *going = g_avatars[slot];

            g_avatars[slot] = NULL; /* uncached first; see the spawn path above */
            PlayerAvatar_Delete(going);
        }
        platrevamp_label_clear(slot);
        break;
    }
    default:
        break;
    }
}

/* A synthetic remote entity, so the render path can be seen without a second live
 * player (whose real mutual-sighting is Phase 3.7's two-window oracle). Gated on
 * PLATREVAMP_FAKE_ENTITY; default off, so a plain boot is untouched. It drives the
 * *same* apply_entity_event the socket does: a spawn two tiles north of the local
 * player, then a slow square walk, so a frame dump shows a second avatar moving
 * under the glue. */
static void drive_fake_entity(FieldSystem *fs)
{
    static int active;
    static int phase;      /* 0 = need spawn, then 1.. = walking */
    static int step_timer;
    /* A four-side square: north, east, south, west, each a few tiles. */
    static const int kDirs[4] = { DIR_NORTH, DIR_EAST, DIR_SOUTH, DIR_WEST };

    /* The demo runs during the bedroom intro, which holds a script FieldTask, so
     * it uses a looser "map is up" gate than the socket path's full settled test —
     * enough to prove the avatar draws and steps. */
    if (fs == NULL || !FieldSystem_IsRunningFieldMap(fs) || fs->playerAvatar == NULL)
        return;

    platrevamp_event ev;
    memset(&ev, 0, sizeof ev);
    ev.entity.slot = 0;
    ev.entity.localid = PLATREVAMP_ENTITY_LOCALID_BASE + 0;

    if (!active) {
        int px = PlayerAvatar_GetXPos(fs->playerAvatar);
        int pz = PlayerAvatar_GetZPos(fs->playerAvatar);
        active = 1;
        ev.kind = PLATREVAMP_EV_ENTITY_SPAWN;
        ev.entity.x = px + 2;    /* two tiles east of the player: open, in view */
        ev.entity.z = pz;
        ev.entity.dir = DIR_WEST; /* facing the player */
        snprintf(ev.entity.name, sizeof ev.entity.name, "%s",
                 g_fake_name != NULL ? g_fake_name : "Player");
        apply_entity_event(fs, &ev);
        printf("platrevamp: fake entity spawned at (%d,%d), player at (%d,%d)\n",
               ev.entity.x, ev.entity.z, px, pz);
        return;
    }

    /* One walk step every 12 frames, cycling the square. After two full loops,
     * despawn once to exercise the delete path, then respawn — so the demo covers
     * SPAWN, STEP and DESPAWN, not just the two that draw. */
    if (step_timer > 0) {
        step_timer--;
        return;
    }
    step_timer = 12;

    if (phase == 24) {
        ev.kind = PLATREVAMP_EV_ENTITY_DESPAWN;
        apply_entity_event(fs, &ev);
        printf("platrevamp: fake entity despawned\n");
        active = 0; /* respawn next frame */
        phase = 0;
        return;
    }

    ev.kind = PLATREVAMP_EV_ENTITY_STEP;
    ev.entity.dir = kDirs[(phase / 3) % 4];
    apply_entity_event(fs, &ev);
    phase++;
}

/* A crowd of synthetic remote players, for measuring what the overworld's pools
 * will actually hold (6.7.2). It drives the same apply_entity_event the socket
 * does, so what it fills is what a real crowd fills: one map object and one
 * billboard per body, and one texture slot per distinct appearance however many
 * bodies wear it.
 *
 * Every body stands on the player's own tile, and their genders and version
 * sprites alternate so a crowd exercises more than one graphics id. Stacking is
 * not a cheat -- a crowd on one tile is the case this ceiling exists for -- and
 * it is also the only placement that is certainly legal: a map object whose
 * neighbouring tile is outside the loaded map matrix makes the engine's own
 * tile-behaviour lookup assert (land_data.c:1829, reached every frame from
 * MapObject_SetTileBehaviors), and a warp tile one tile from the map edge is
 * a common place to arrive. Every 12 frames the crowd steps north and south in
 * turn, which puts it through the billboard queues rather than leaving it in the
 * object table, without walking it off the map.
 *
 * It reports, once per map, how many of the requested bodies came back live: a
 * spawn the
 * engine refused leaves a NULL in the slot, and that count IS the measurement. */
static void drive_fake_crowd(FieldSystem *fs)
{
    static int spawned;
    static int step_timer;
    static int phase;
    static const int kDirs[4] = { DIR_NORTH, DIR_EAST, DIR_SOUTH, DIR_WEST };
    int i;

    if (fs == NULL || !FieldSystem_IsRunningFieldMap(fs) || fs->playerAvatar == NULL)
        return;

    /* A map change rebuilds the object table and takes the crowd with it, so the
     * demo re-arms when its first body is no longer registered: one crowd per
     * map, which is what walking a list of maps needs. */
    if (spawned && !avatar_live(fs, 0))
        spawned = 0;

    if (!spawned) {
        int px = PlayerAvatar_GetXPos(fs->playerAvatar);
        int pz = PlayerAvatar_GetZPos(fs->playerAvatar);
        int live = 0;

        spawned = 1;

        for (i = 0; i < g_fake_crowd && i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
            platrevamp_event ev;

            memset(&ev, 0, sizeof ev);
            ev.kind = PLATREVAMP_EV_ENTITY_SPAWN;
            ev.entity.slot = i;
            ev.entity.localid = PLATREVAMP_ENTITY_LOCALID_BASE + i;
            ev.entity.x = px;
            ev.entity.z = pz;
            ev.entity.dir = kDirs[i & 3];
            ev.entity.gender = (i >> 0) & 1;
            ev.entity.version = (i >> 1) & 1;
            /* A name each, so the label path has something to draw without a
             * server. PLATREVAMP_FAKE_NAME supplies one (the whole crowd shares it,
             * numbered), which is how a name wider than the engine's own field
             * or outside ASCII gets driven onto a nameplate headlessly. */
            snprintf(ev.entity.name, sizeof ev.entity.name, "%s%d",
                     g_fake_name != NULL ? g_fake_name : "Player", i);
            apply_entity_event(fs, &ev);
            if (avatar_live(fs, i))
                live++;
        }

        printf("platrevamp: crowd of %d requested at (%d,%d), %d live\n",
               g_fake_crowd, px, pz, live);
        fflush(stdout);
        return;
    }

    if (step_timer > 0) {
        step_timer--;
        return;
    }
    step_timer = 12;

    for (i = 0; i < g_fake_crowd && i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
        platrevamp_event ev;

        memset(&ev, 0, sizeof ev);
        ev.kind = PLATREVAMP_EV_ENTITY_STEP;
        ev.entity.slot = i;
        ev.entity.localid = PLATREVAMP_ENTITY_LOCALID_BASE + i;
        ev.entity.dir = (phase & 1) ? DIR_SOUTH : DIR_NORTH;
        apply_entity_event(fs, &ev);
    }
    phase++;
}

/* Called once per frame from the engine's main loop, beside CommSys_Update.
 * platrevamp_client_pump does exactly one poll(timeout=0) and a bounded frame
 * decode: a dead or silent server costs this frame a single non-blocking system
 * call, never a stall. Events are drained so the queue cannot grow unbounded and
 * the latest teardown message is kept for the on-screen HUD. */
void platrevamp_mod_frame(void)
{
    static int primed;

    platrevamp_sprite_dump_once();
    appearance_dump_once();

    if (g_client == NULL)
        return;

    if (!primed) {
        primed = 1;
        platrevamp_check_state_arena();
        maybe_start_from_env();

        {
            const char *h = getenv("PLATREVAMP_HUD");

            g_hud_on = !(h != NULL && h[0] == '0' && h[1] == '\0');
        }

        {
            const char *o = getenv("PLATREVAMP_OSK");
            g_osk_on = (o != NULL && o[0] != '\0' && o[0] != '0');
            if (g_osk_on) {
                osk_reset(&g_osk);
                printf("platrevamp: on-screen keyboard demo enabled (PLATREVAMP_OSK)\n");
            }
        }

        {
            const char *f = getenv("PLATREVAMP_FAKE_ENTITY");
            g_fake_entity = (f != NULL && f[0] != '\0' && f[0] != '0');
            if (g_fake_entity)
                printf("platrevamp: synthetic remote entity enabled (PLATREVAMP_FAKE_ENTITY)\n");
        }

        {
            const char *n = getenv("PLATREVAMP_FAKE_NAME");

            g_fake_name = (n != NULL && n[0] != '\0') ? n : NULL;
        }

        {
            const char *c = getenv("PLATREVAMP_FAKE_CROWD");

            g_fake_crowd = (c != NULL && c[0] != '\0') ? atoi(c) : 0;
            if (g_fake_crowd > PLATREVAMP_ENTITY_NETID_CEIL) {
                printf("platrevamp: crowd of %d asked for, %d is this client's slot"
                       " ceiling (entity.h)\n",
                       g_fake_crowd, PLATREVAMP_ENTITY_NETID_CEIL);
                g_fake_crowd = PLATREVAMP_ENTITY_NETID_CEIL;
            }
            if (g_fake_crowd > 0) {
                g_fake_entity = 0; /* the crowd owns slot 0 */
                printf("platrevamp: synthetic crowd of %d enabled (PLATREVAMP_FAKE_CROWD)\n",
                       g_fake_crowd);
            }
        }
    }

    if (g_osk_on)
        drive_osk();

    /* Wrap the engine's renderer once it has installed itself, so the HUD is
     * painted into the frame every publish. Idempotent: our own name is skipped,
     * and a re-install by the engine is simply re-wrapped. */
    {
        const char *rn = pc_video_renderer_name();
        if (rn != NULL && strcmp(rn, PLATREVAMP_RENDERER_NAME) != 0)
            pc_video_set_renderer(platrevamp_render, PLATREVAMP_RENDERER_NAME);
    }

    /* Before pumping, notice whether the local player has crossed to a new map.
     * The engine rebuilds the field's object table on a map change, so the old
     * map's remote avatars are gone, so the model is cleared and the new map's
     * re-streamed entities spawn into the fresh table without colliding with
     * stale ids. Done ahead of the pump so this frame's server messages land in
     * an already-cleared model.
     *
     * The avatar cache is deliberately NOT cleared here, and that is a fix rather
     * than an omission: clearing it dropped 192 bytes of HEAP_ID_FIELD2 per
     * remote player per map change, because the engine deletes those map objects
     * some frames LATER and by then there was nothing cached to recognise them
     * by. Measured: 24 remote-band deletions per map change, none of them
     * matched. platrevamp_map_object_deleting() is the owner now, and it clears each
     * entry at the moment the object it names actually goes. */
    FieldSystem *fs = pc_lab_field_system();
    if (fs != NULL) {
        int mid = fs->location != NULL ? (int)fs->location->mapHeaderID : -1;
        if (g_field_epoch.valid && (g_field_epoch.fs != fs || g_field_epoch.mapId != mid)) {
            platrevamp_client_reset_entities(g_client);
        }
        g_field_epoch.fs = fs;
        g_field_epoch.mapId = mid;
        g_field_epoch.valid = 1;
    }

    platrevamp_client_pump(g_client);

    int settled = field_settled(fs);

    heap_report_tick(fs, settled, g_field_epoch.valid ? g_field_epoch.mapId : -1);

    platrevamp_event ev;
    while (platrevamp_client_poll_event(g_client, &ev)) {
        switch (ev.kind) {
        case PLATREVAMP_EV_STATUS:
            printf("platrevamp: status %s\n", platrevamp_status_name(ev.status));
            break;
        case PLATREVAMP_EV_JOINED: {
            const platrevamp_world_state *ws = platrevamp_client_world_state(g_client);

            if (ws != NULL && ws->valid)
                printf("platrevamp: joined the game — region %d bank %d map %d at (%d,%d)\n",
                       ws->region, ws->bank_id, ws->map_id, ws->x, ws->y);
            else
                printf("platrevamp: joined the game\n");
            break;
        }
        case PLATREVAMP_EV_FAILED:
            printf("platrevamp: session failed: %s\n", ev.message);
            snprintf(g_message, sizeof g_message, "%s", ev.message);
            break;
        case PLATREVAMP_EV_DISCONNECTED:
            printf("platrevamp: disconnected: %s\n", ev.message);
            snprintf(g_message, sizeof g_message, "%s", ev.message);
            break;
        case PLATREVAMP_EV_ENTITY_SPAWN:
        case PLATREVAMP_EV_ENTITY_STEP:
        case PLATREVAMP_EV_ENTITY_TURN:
        case PLATREVAMP_EV_ENTITY_DESPAWN:
            /* Only touch the field while it is safe to; a render event that
             * arrives mid-transition is dropped rather than dereferencing a
             * teardown-time object table. Once settled, apply_entity_event still
             * revalidates each cached avatar against the current table, so a
             * table rebuilt under us is caught even after the field settles. */
            if (settled)
                apply_entity_event(fs, &ev);
            break;
        case PLATREVAMP_EV_SELF_CORRECT:
            /* The server snapped the local player back to its authoritative tile.
             * The client owns the reconcile (it has already re-anchored the tile it
             * validates the next step against); the fused build has nothing to snap
             * yet because the local avatar is not driven from server state — the
             * player's own steps are not sent up here and its position is not seated
             * from the world-state block. Both land when server position seats into
             * the engine avatar; snapping the avatar to ev.entity.{x,z} belongs
             * with that wiring, not before it. Dropped, deliberately, until then. */
            break;
        case PLATREVAMP_EV_WARP:
            /* The server warped the local player to a new map and placed it. The
             * client has already reset its remote-entity model for the new map's
             * interest set; forget the host's cached avatar pointers too, since the
             * object table they name is gone. Loading ev.warp.{region,bank,map} into
             * the engine and seating the avatar at ev.warp.{x,z,dir} is the same
             * server-position-into-the-engine-avatar wiring the self-correct case
             * waits on (4.5): until the local avatar is driven from server state its
             * own steps are not sent up, so the server never warps it here, and this
             * event does not fire in the fused build. Handled at the model level;
             * the engine map load rides on that wiring, not before it. */
            printf("platrevamp: warped to region %d bank %d map %d at (%d,%d) dir %d\n",
                   ev.warp.region, ev.warp.bank, ev.warp.map,
                   ev.warp.x, ev.warp.z, ev.warp.dir);
            /* The avatars go the same way they do on a local map change: the
             * engine deletes their map objects and the delete hook frees each
             * one. Clearing the cache here would only lose the names it needs to
             * recognise them by. */
            break;
        }
    }

    /* After the events, so a failure's words are already in g_message when the
     * state that explains them is published. */
    status_page_publish();

    if (g_fake_entity)
        drive_fake_entity(fs);
    if (g_fake_crowd > 0)
        drive_fake_crowd(fs);
}
