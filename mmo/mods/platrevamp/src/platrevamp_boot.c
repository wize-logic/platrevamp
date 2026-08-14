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

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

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

#include "../../../include/client.h"
#include "../../../include/entity.h"
#include "../../../include/osk.h"

/* The port's one supported accessor for the live field system (added by
 * pc/patches/src/field_system.c.patch); NULL when no map is loaded. */
extern FieldSystem *pc_lab_field_system(void);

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

static void platrevamp_render(uint64_t frame)
{
    pc_gpu2d_render(frame);

    if (g_osk_on)
        draw_osk();

    if (g_client != NULL && g_started) {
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
 * This is a measurement seam, not the real entry point. It is the smallest
 * switch that makes the frame pump observable — point it at a dead address and
 * watch the window keep drawing while the connect hangs, or at the local MonMMO
 * server and watch the login handshake advance a step per frame. Booting
 * straight into a real connected session, with proper config rather than an env
 * var, comes later. */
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

static void maybe_start_from_env(void)
{
    static char host[256];
    static char user[64];
    static char pass[64];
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
    cfg.mode = PLATREVAMP_MODE_LOGIN_HOLD;

    if (platrevamp_client_start(g_client, &cfg) != 0) {
        printf("platrevamp: could not start a session to %s\n", host);
    } else {
        printf("platrevamp: connecting to %s (port %u) as %s\n",
               host, port ? port : 2106, cfg.user);
    }
    /* The connect is under way (or already FAILED); either is a state worth
     * showing, so the HUD is live from here on. */
    g_started = 1;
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
static void forget_avatars(void)
{
    memset(g_avatars, 0, sizeof g_avatars);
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
            PlayerAvatar_Delete(g_avatars[slot]);
            g_avatars[slot] = NULL;
        }
        stale = MapObjMan_LocalMapObjByIndex(fs->mapObjMan, ev->entity.localid);
        if (stale != NULL)
            MapObject_Delete(stale);

        av = PlayerAvatar_New(fs->mapObjMan, ev->entity.x, ev->entity.z,
                              ev->entity.dir, 0x0, ev->entity.gender,
                              ev->entity.version, NULL);
        if (av == NULL)
            break;
        MapObject_SetLocalID(PlayerAvatar_GetMapObject(av), (u32)ev->entity.localid);
        g_avatars[slot] = av;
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
            PlayerAvatar_Delete(g_avatars[slot]);
            g_avatars[slot] = NULL;
        }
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

/* Called once per frame from the engine's main loop, beside CommSys_Update.
 * platrevamp_client_pump does exactly one poll(timeout=0) and a bounded frame
 * decode: a dead or silent server costs this frame a single non-blocking system
 * call, never a stall. Events are drained so the queue cannot grow unbounded and
 * the latest teardown message is kept for the on-screen HUD. */
void platrevamp_mod_frame(void)
{
    static int primed;
    if (g_client == NULL)
        return;

    if (!primed) {
        primed = 1;
        platrevamp_check_state_arena();
        maybe_start_from_env();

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
     * map's remote avatars are gone; forget them and clear the model so the new
     * map's re-streamed entities spawn into the fresh table without colliding
     * with stale ids. Done ahead of the pump so this frame's server messages land
     * in an already-cleared model. */
    FieldSystem *fs = pc_lab_field_system();
    if (fs != NULL) {
        int mid = fs->location != NULL ? (int)fs->location->mapHeaderID : -1;
        if (g_field_epoch.valid && (g_field_epoch.fs != fs || g_field_epoch.mapId != mid)) {
            forget_avatars();
            platrevamp_client_reset_entities(g_client);
        }
        g_field_epoch.fs = fs;
        g_field_epoch.mapId = mid;
        g_field_epoch.valid = 1;
    }

    platrevamp_client_pump(g_client);

    int settled = field_settled(fs);

    platrevamp_event ev;
    while (platrevamp_client_poll_event(g_client, &ev)) {
        switch (ev.kind) {
        case PLATREVAMP_EV_STATUS:
            printf("platrevamp: status %s\n", platrevamp_status_name(ev.status));
            break;
        case PLATREVAMP_EV_JOINED:
            printf("platrevamp: joined the game\n");
            break;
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
            forget_avatars();
            break;
        }
    }

    if (g_fake_entity)
        drive_fake_entity(fs);
}
