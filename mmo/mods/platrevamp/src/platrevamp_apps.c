/* platrevamp_apps.c — the engine's own screens, opened from the window's HUD bar.
 *
 * origin: engine | platrevamp_apps_pump — StartMenu_OpenApp (our start_menu.c
 * patch): the start menu's own task started at APP_START with the menu list
 * never built, so the application, its exit handler and the whole chain
 * behind it — the bag running a used item's field task (the Explorer Kit's
 * descent), the party menu opening the chosen monster's summary, evolution,
 * mail — are the engine's own code, and an exit that would reopen the list
 * fades the field back in and ends instead.
 *
 * WHY THIS FILE EXISTS. Retail's in-game HUD is ten buttons and five of them
 * name a screen this engine already draws: Bag, Trainer, Pokedex, Party and
 * Settings. Growing host copies of those would be five screens the engine has
 * better, so the window asks (PLATREVAMP_HUD_CMD_SCREEN on the hud page) and this
 * opens the engine's own.
 *
 * WHY NOT A PRIVATE SEQUENCE. The first build of this file ran its own
 * fade / open / wait / restart-map machine and deliberately dropped the
 * application's *result* — which read as a bag where the Explorer Kit does
 * nothing and a party menu whose Summary closes it. The results ARE the
 * screens; the engine's task is the half that knows what to do with them.
 *
 * A request that arrives mid-cutscene is held rather than dropped, because the
 * field is unsettled for the whole of a Message and a press swallowed there
 * reads as a broken button. It is not held indefinitely: see APPS_HOLD_SECONDS
 * below, and the player report that put a limit on it.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "field/field_system.h"
#include "field_system.h"
#include "field_task.h"
#include "party.h"
#include "pokedex.h"
#include "save_player.h"
#include "savedata.h"
#include "start_menu.h"

#include "../../../include/endpoint.h"
#include "../../../include/hud_channel.h"
#include "../../../include/platform.h"

/* start_menu.c's patched direct entry; its app codes, in its order. */
void StartMenu_OpenApp(FieldSystem *fieldSystem, int app, int slot);
enum {
    APPS_DIRECT_BAG = 0,
    APPS_DIRECT_PARTY,
    APPS_DIRECT_DEX,
    APPS_DIRECT_TRAINER,
    APPS_DIRECT_OPTIONS,
    APPS_DIRECT_SUMMARY,
    APPS_DIRECT_POKEGEAR
};

/*
 * HOW LONG A PRESS WAITS, AND WHY IT DOES NOT WAIT FOREVER.
 *
 * The hold above this is right: the field is unsettled for the whole of a line
 * of dialog, and a press dropped there reads as a button that does nothing.
 * But the other end of it is worse, and a player reported that end. Press Bag
 * during a cutscene, forget about it, watch the scene finish, and the bag
 * opens by itself over whatever came next. A screen the player is no longer
 * asking for is not the answer to a screen that would not open.
 *
 * So a press waits for the field to settle, and stops waiting. Three seconds
 * covers what it was for -- a box or two, dismissed at reading speed -- and
 * does not reach the far side of a scene.
 *
 * SECONDS, NOT FRAMES. "A moment ago" is something a person feels in seconds,
 * and a frame is not a fixed amount of time in this build: an unpaced run puts
 * thousands of them into the same few seconds, which would make the window
 * whatever the frame rate happened to be. mmo_plat_seconds() and not time(),
 * which the DS network library defines here and which answers 0 all session.
 */
#define APPS_HOLD_SECONDS 3

static int s_want = -1;     /* the screen the window asked for */
static int s_want_slot;     /* SUMMARY's party slot, from the argument */
static long s_want_at;      /* when it was asked for, for the wait above */
static int s_running;       /* a direct-opened sequence is still on its way */
static int s_held_why = -1; /* why the last held request could not open */

static const char *screen_name(int screen)
{
    switch (screen) {
    case PLATREVAMP_HUD_SCREEN_BAG:     return "bag";
    case PLATREVAMP_HUD_SCREEN_PARTY:   return "party";
    case PLATREVAMP_HUD_SCREEN_DEX:     return "pokedex";
    case PLATREVAMP_HUD_SCREEN_TRAINER: return "trainer card";
    case PLATREVAMP_HUD_SCREEN_OPTIONS: return "options";
    case PLATREVAMP_HUD_SCREEN_START:   return "start menu";
    case PLATREVAMP_HUD_SCREEN_SUMMARY: return "summary";
    case PLATREVAMP_HUD_SCREEN_POKEGEAR: return "pokegear";
    default:                         return "?";
    }
}

void platrevamp_apps_request(int arg)
{
    /* The low byte is the screen; SUMMARY carries its party slot above it
     * (hud_channel.h). */
    int screen = arg & 0xFF;
    int slot = (arg >> 8) & 0xFF;

    if (screen < 0 || screen >= PLATREVAMP_HUD_SCREEN_N) {
        printf("platrevamp: hud asked for screen %d, which is not one\n", screen);
        return;
    }
    /* The newest ask wins. Two presses while a cutscene runs should open one
     * screen when it ends, not queue a pile of them. */
    s_want = screen;
    s_want_slot = slot;
    s_want_at = mmo_plat_seconds();
    printf("platrevamp: hud asked for the %s screen\n", screen_name(screen));
}

/* Nonzero while a screen this file opened is on the way up, up, or on the
 * way down: the HUD is drawn over the guest and has to stand aside. */
int platrevamp_apps_busy(void)
{
    return s_running || s_want >= 0;
}

static int direct_code(int screen)
{
    switch (screen) {
    case PLATREVAMP_HUD_SCREEN_BAG:     return APPS_DIRECT_BAG;
    case PLATREVAMP_HUD_SCREEN_PARTY:   return APPS_DIRECT_PARTY;
    case PLATREVAMP_HUD_SCREEN_DEX:     return APPS_DIRECT_DEX;
    case PLATREVAMP_HUD_SCREEN_TRAINER: return APPS_DIRECT_TRAINER;
    case PLATREVAMP_HUD_SCREEN_OPTIONS: return APPS_DIRECT_OPTIONS;
    case PLATREVAMP_HUD_SCREEN_SUMMARY: return APPS_DIRECT_SUMMARY;
    case PLATREVAMP_HUD_SCREEN_POKEGEAR: return APPS_DIRECT_POKEGEAR;
    default:                         return -1;
    }
}

/* A screen this save cannot open yet is refused here, out loud: the window
 * draws the button disabled off the page's own facts, but a command can
 * still arrive (a stale click, a headless push), and the engine's own menu
 * would simply not have offered the row. */
static int refused(FieldSystem *fs, int screen)
{
    extern int platrevamp_underground_active(void);
    extern int platrevamp_pokegear_available(void);
    extern int platrevamp_dev_features(void);

    /* The Underground opens none of them, and this is a crash rather than a
     * cosmetic refusal. The cavern holds its own resources on the field's
     * heaps and its own two SysTasks reading them, and it hands the player
     * the two LCDs the other way round; an engine app tears all of that down
     * around itself and comes back onto the overworld's arrangement. Retail
     * never has to deal with it: there is no start menu underground at all,
     * X is the Explorer Kit's own menu, so no path in the game reaches these
     * screens from down there. Ours reached them because the map is running
     * like any other and nothing in the path knew where it was. */
    if (platrevamp_underground_active()) {
        printf("platrevamp: the %s screen does not open in the Underground\n",
               screen_name(screen));
        return 1;
    }
    /* The device is HeartGold's: not a Sinnoh release's at all (endpoint.h,
     * platrevamp_dev_features), and in a working build it rides the package
     * that carries Johto, so a build without one has no device to open. */
    if (screen == PLATREVAMP_HUD_SCREEN_POKEGEAR && !platrevamp_dev_features()) {
        printf("platrevamp: the pokegear is not in this build; the screen stays shut\n");
        return 1;
    }
    if (screen == PLATREVAMP_HUD_SCREEN_POKEGEAR && !platrevamp_pokegear_available()) {
        printf("platrevamp: no package carries the pokegear; the screen stays shut\n");
        return 1;
    }
    if (screen == PLATREVAMP_HUD_SCREEN_DEX &&
        !Pokedex_IsObtained(SaveData_GetPokedex(fs->saveData))) {
        printf("platrevamp: no pokedex on this save; the screen stays shut\n");
        return 1;
    }
    if (screen == PLATREVAMP_HUD_SCREEN_PARTY ||
        screen == PLATREVAMP_HUD_SCREEN_SUMMARY) {
        Party *party = SaveData_GetParty(fs->saveData);
        int need = screen == PLATREVAMP_HUD_SCREEN_SUMMARY ? s_want_slot + 1 : 1;

        if (party == NULL || Party_GetCurrentCount(party) < need) {
            printf("platrevamp: no party member there; the screen stays shut\n");
            return 1;
        }
    }
    return 0;
}

/* Whether the press this is still holding has been held too long. Says so
 * once, where the waiting line said why it was waiting, so a log reads as one
 * story: asked for, waited on for a reason, then let go of. */
static int hold_expired(void)
{
    if (mmo_plat_seconds() - s_want_at <= APPS_HOLD_SECONDS)
        return 0;
    printf("platrevamp: the %s screen waited %d seconds for the field and was"
           " dropped; it is not opened over whatever came next\n",
           screen_name(s_want), APPS_HOLD_SECONDS);
    s_want = -1;
    s_held_why = -1;
    return 1;
}

/* PLATREVAMP_CARD_AT="<frame>:<region>" opens the trainer card from the field at
 * that frame, as the window's menu would (hud_channel.h, the TRAINER screen
 * with the region in the slot byte) -- a headless film of the card needs no
 * window to press the button. Read once. */
static long s_card_at = -1;
static int s_card_region;
static long s_card_frames;

static void card_lab(void)
{
    static int read_once;

    if (!read_once) {
        const char *v = platrevamp_dev_env("PLATREVAMP_CARD_AT");

        read_once = 1;
        if (v != NULL && sscanf(v, "%ld:%d", &s_card_at, &s_card_region) >= 1)
            printf("platrevamp: card lab: region %d at frame %ld\n", s_card_region, s_card_at);
    }
    if (s_card_at >= 0 && ++s_card_frames == s_card_at) {
        platrevamp_apps_request(PLATREVAMP_HUD_SCREEN_TRAINER | (s_card_region << 8));
        s_card_at = -1;
    }
}

/* PLATREVAMP_POKEGEAR_AT=<frame> opens the Pokegear from the field at that
 * frame, as the window's button would: a headless film of the device needs
 * no window to press M. Read once. */
static long s_gear_at = -1;
static long s_gear_frames;

static void gear_lab(void)
{
    static int read_once;

    if (!read_once) {
        const char *v = platrevamp_dev_env("PLATREVAMP_POKEGEAR_AT");

        read_once = 1;
        if (v != NULL && sscanf(v, "%ld", &s_gear_at) == 1)
            printf("platrevamp: pokegear lab: opens at frame %ld\n", s_gear_at);
    }
    if (s_gear_at >= 0 && ++s_gear_frames == s_gear_at) {
        platrevamp_apps_request(PLATREVAMP_HUD_SCREEN_POKEGEAR);
        s_gear_at = -1;
    }
}

void platrevamp_apps_pump(FieldSystem *fs)
{
    if (fs == NULL)
        return;
    card_lab();
    gear_lab();

    /* The sequence is over when the field map is back with no task on it —
     * true after the plain close's fade-in, and after a used item's own
     * field task (the descent, a surf) has run out too. */
    if (s_running && FieldSystem_IsRunningFieldMap(fs) && fs->task == NULL)
        s_running = 0;

    if (s_want < 0)
        return;

    /* The engine's own start menu is a field task and cleans up after
     * itself; the page keeps the command for compatibility. */
    if (s_want == PLATREVAMP_HUD_SCREEN_START) {
        if (refused(fs, s_want)) {
            s_want = -1;
            return;
        }
        if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
            || FieldSystem_HasChildProcess(fs)) {
            hold_expired();
            return;
        }
        StartMenu_Open(fs);
        printf("platrevamp: start menu opened from the hud\n");
        s_want = -1;
        return;
    }

    /* The same three conditions every screen in this tree opens under: no
     * field task (a line of dialog is one), the map running, and no other
     * app already up. */
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs)) {
        int why = (fs->task != NULL ? 1 : 0)
                  | (FieldSystem_IsRunningFieldMap(fs) ? 0 : 2)
                  | (FieldSystem_HasChildProcess(fs) ? 4 : 0);

        /* Said once per reason, not once per frame: a request held for a
         * whole cutscene must not be a log of ten thousand lines, and one
         * held forever must not be silent. */
        if (why != s_held_why) {
            s_held_why = why;
            printf("platrevamp: the %s screen is waiting (task %d, map %d,"
                   " app %d)\n", screen_name(s_want), (why & 1) ? 1 : 0,
                   (why & 2) ? 0 : 1, (why & 4) ? 1 : 0);
        }
        hold_expired();
        return;
    }
    s_held_why = -1;
    if (refused(fs, s_want)) {
        s_want = -1;
        return;
    }
    StartMenu_OpenApp(fs, direct_code(s_want), s_want_slot);
    printf("platrevamp: %s screen opened from the hud\n", screen_name(s_want));
    s_want = -1;
    s_running = 1;
}
