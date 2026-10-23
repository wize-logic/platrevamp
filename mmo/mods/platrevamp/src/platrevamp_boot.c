/* platrevamp_boot.c — the client's entry points inside the engine process.
 *
 * Compiled by the port's own mod mechanism with the game's flags, headers and
 * ABI (pc/mods/README.md), and linked into the same single-namespace i386
 * binary as the engine. It holds the client handle for the life of
 * the process and advances it exactly one non-blocking step per frame, from the
 * engine's main loop, beside the engine's own comms update.
 *
 * It also draws the session's connection state into the guest frame when no
 * field is up, so a title, a lobby or a dropped session still has a line --
 * FONT_SYSTEM, the same cell a nameplate uses. With a field up the connection
 * lives on the Poketch. The client's own
 * header is reached by a relative include (a mod's sources compile with the
 * game's include path); the engine's video headers are on that path.
 *
 * THE PLATREVAMP_* VARIABLES THIS FILE READS split three ways, and the split is
 * what platrevamp_dev_env (endpoint.h) is for.
 *
 *   Plumbing, read in every build.  PLATREVAMP_SESSION, PLATREVAMP_USER,
 *   PLATREVAMP_PASS and PLATREVAMP_CHARACTER: the launcher's own handoff, which is
 *   how a session starts at all.
 *
 *   Reports, read in every build.  APPEARANCE_DUMP, INTERACT_REPORT,
 *   PEER_REPORT, SETTLE_TRACE and the HUD switch. They make the program say
 *   more; none of them makes it do anything different, and a player who wants
 *   a log is welcome to one.
 *
 *   Doors, through platrevamp_dev_env and shut in a release.  BOOT_WORLD,
 *   LOCAL_ENCOUNTERS, LOCAL_WARPS, LOCAL_SCRIPTS, LOCAL_TRAINERS,
 *   CROWD_NO_CULL, FAKE_GFX, FAKE_ENTITY, FAKE_NAME, FAKE_CROWD, FAKE_CHARS,
 *   TESTBATTLE, DUEL, TRADE_WITH, SHOP, DIALOG, YESNO, MENU, MOVE, OSK. Each
 *   of these changes what the game does -- a world booted with no server
 *   behind it, an encounter the server never rolled, a fight or a trade asked
 *   for on join, the map-object cull off -- and a player runs the same binary
 *   the suite does. In a build from this tree they all still answer, so every
 *   check and every headless drive is unaffected.
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <armrec_rt.h>  /* armrec_mem_init -- the guest map, claimed before we allocate */
#include <nitro.h>  /* OS_GetInitArena* — the bounds of the emulated DS main RAM */

#include "pc_video.h"
#include "pc_gpu2d.h"

#include "savedata.h"
#include "system.h"  /* gSystem: the engine's already-sampled pad and pen */

/* The field-avatar API used to draw remote players. All read-only engine headers;
 * the mod compiles against them with the game's own include path and ABI. */
#include "field/field_system.h" /* FieldSystem: mapObjMan, playerAvatar, task */
#include "field_system.h"       /* FieldSystem_HasChildProcess */
#include "field_task.h"         /* FieldSystem_IsRunningFieldMap */
#include "overlay005/ov5_021DFB54.h" /* PlayerAvatar_SetTransitionState/RequestChangeState */
#include "player_avatar.h"      /* PlayerAvatar_New/Delete/TryFace/GetMapObject/GetXPos */
#include "player_move.h"        /* PlayerAvatar_SetMapObjMovement/GetMovementActionAnimCode */
#include "map_header_data.h"  /* MapHeaderData_GetNumObjectEvents */
#include "system_flags.h"      /* SystemFlag_CheckHasPartner */
#include "map_matrix.h"         /* MapMatrix_GetWidth / GetHeight: the field's own extent */
#include "map_object.h"         /* MapObject_SetLocalID, MapObjMan_LocalMapObjByIndex, _Delete */
#include "map_object_move.h"    /* MapObject_GetDxFromDir / GetDzFromDir */
#include "map_tile_behavior.h"  /* TileBehavior_IsDoor / IsWarpEntrance* */
#include "terrain_collision_manager.h"
#include "unk_020655F4.h"       /* MovementAction_GetDirFromAction */
#include "generated/map_headers.h"      /* MAP_HEADER_UNDERGROUND */
#include "generated/movement_actions.h" /* enum MovementAction */
#include "generated/movement_types.h"   /* MOVEMENT_TYPE_NONE */
#include "constants/field/map.h"        /* MAP_OBJECT_TILE_SIZE */
#include "constants/map_object.h"       /* DIR_* */
#include "constants/player_avatar.h"    /* PLAYER_AVATAR_WALKING/SURFING */
#include "generated/object_events_gfx.h" /* OBJ_EVENT_GFX_* for the appearance probe */

#include "savedata_misc.h"
#include "string_gf.h"
#include "save_player.h"
#include "trainer_info.h"
#include "vars_flags.h"

#include "field_overworld_state.h"
#include "game_start.h"
#include "location.h"
#include "main.h"
#include "constants/colors.h"
#include "overlay_manager.h"
#include "screen_fade.h"

#include "../../../include/appearance.h"
#include "../../../include/charcode.h"
#include "../../../include/chatwin.h"
#include "../../../include/client.h"
#include "../../../include/platform.h"
#include "../../../include/inproc.h"
#include "../../../include/creator.h"
#include "../../../include/endpoint.h"
#include "../../../include/entity.h"
#include "../../../include/follower.h"
#include "../../../include/entry.h"
#include "../../../include/hud_channel.h"
#include "../../../include/idmap.h"
#include "../../../include/login.h"
#include "../../../include/osk.h"
#include "../../../include/status_channel.h"
#include "../../../include/text_channel.h"

void platrevamp_hud_open(void);
int platrevamp_hud_windowed(void);
void platrevamp_hud_publish_plates(void);
void platrevamp_hud_publish_now(platrevamp_client *c, uint32_t flags,
                             const char *reason, const char *compose,
                             int composing, const char *compose_to,
                             uint32_t send_type);
unsigned platrevamp_hud_take_cmds(uint32_t *dst, unsigned max);
const char *platrevamp_hud_cmd_name(int32_t arg);
/* platrevamp_player.c: one player action by name, the same switch the guest's
 * own tap-a-player menu runs. */
void platrevamp_player_do(int act, const char *name);

/* platrevamp_worldclock.c: the tester's clock key, in minutes. */
void platrevamp_world_clock_shift(int minutes);

/* platrevamp_presence.c: the two lines Discord is shown -- where the player is and
 * who they are -- when the front door turned it on. */
void platrevamp_presence_tick(FieldSystem *fs, platrevamp_client *c);
void platrevamp_presence_shutdown(void);

/* The rival's default name. Platinum's own, and the same constant the server
 * answered `bufferRivalName` with while it ran the cutscenes. */
#define PLATREVAMP_RIVAL_NAME "Barry"

/* mmo/mods/platrevamp/src/platrevamp_script.c — the local script VM's own state:
 * the server's seat written into VarsFlags, and what the VM writes reported
 * back. No header of its own; three rows are cheaper than a fourth file. */
void platrevamp_script_state_reset(void);
/* platrevamp_follow_talk.c. An A press on the tile the follower is standing on:
 * 1 when the talk took it. */
int platrevamp_follow_talk_try(void *fieldSystemVoid);

/* platrevamp_follow.c. fs is a FieldSystem*; fieldReady is this file's own
 * field_ready_for_peers, so there is one definition of settled in the build. */
void platrevamp_follow_tick(void *fieldSystemVoid, int fieldReady);
void platrevamp_follow_reset(void);
void platrevamp_script_state_tick(void *fieldSystemVoid, platrevamp_client *c);
void platrevamp_script_state_flush(void *fieldSystemVoid, platrevamp_client *c);
/* The paced report, run now rather than at the next half second: what the
 * last frames of a scene wrote leaves with the rest of the scene. */
void platrevamp_script_state_commit(void *fieldSystemVoid, platrevamp_client *c);

/* platrevamp_import.c: the first monster in a save this build has no tables for,
 * and a sentence naming it and the package it needs. 0 when there is none. */
int platrevamp_offline_save_unsupported(SaveData *save, char *why, size_t cap);

FS_EXTERN_OVERLAY(game_start);

typedef char platrevamp_boot_charcode_width_check[sizeof(mmo_charcode) == sizeof(charcode_t) ? 1 : -1];

/* The port's one supported accessor for the live field system (added by
 * pc/patches/src/field_system.c.patch); NULL when no map is loaded. */
extern FieldSystem *pc_lab_field_system(void);
extern int platrevamp_encounter_start(FieldSystem *fs, const platrevamp_client *c,
                                   int foe_species, int foe_level);
extern void platrevamp_encounter_poll(FieldSystem *fs, platrevamp_client *c);
extern void platrevamp_party_field_sync(FieldSystem *fs, const platrevamp_client *c);
extern void platrevamp_party_report_if_touched(FieldSystem *fs, platrevamp_client *c);
extern void platrevamp_pc_field_sync(FieldSystem *fs, const platrevamp_client *c);
extern void platrevamp_pc_reconcile_tick(FieldSystem *fs, platrevamp_client *c);
extern int platrevamp_encounter_scene_up(void);

/* platrevamp_static.c: an A press on a person whose script stages a wild fight. */
extern int platrevamp_static_press_try(FieldSystem *fs);

/* platrevamp_label.c: a peer's name projected onto the world and painted over it. */
extern void platrevamp_label_set(int slot, const char *name);
extern const char *platrevamp_label_text(int slot);
extern void platrevamp_label_clear(int slot);
extern void platrevamp_label_clear_all(void);
extern void platrevamp_label_draw_for(int slot, const MapObject *obj);
extern void platrevamp_label_frame(uint64_t frame);
extern void platrevamp_label_hold(uint64_t frame);

/* platrevamp_bag.c: the engine bag and shop are displays of server state. */
extern void platrevamp_bag_attach(platrevamp_client *c);
extern void platrevamp_bag_mark_dirty(void);
extern void platrevamp_bag_sync(SaveData *save, int bag_app_open);
extern void platrevamp_bag_aim_cursor(FieldSystem *fs);
extern void platrevamp_shop_mark_pending(void);
extern void platrevamp_apps_request(int screen);   /* platrevamp_apps.c */
extern void platrevamp_apps_pump(FieldSystem *fs);
extern int platrevamp_shop_try_open(FieldSystem *fs);
extern void platrevamp_bag_try_open(FieldSystem *fs);

/* platrevamp_dialog.c: the engine message box is a display of a server box. */
extern void platrevamp_dialog_attach(platrevamp_client *c);
extern void platrevamp_dialog_mark_pending(void);
extern int platrevamp_dialog_try_open(FieldSystem *fs);
extern int platrevamp_dialog_ask_local(FieldSystem *fs, const char *utf8,
                                    void (*cb)(int yes));

/* platrevamp_link.c: PvP is the engine's own link battle, with the server as the
 * wire between the two engines. */
extern int platrevamp_link_battle_open(FieldSystem *fs, platrevamp_client *c);
extern void platrevamp_link_battle_poll(FieldSystem *fs, platrevamp_client *c);
extern void platrevamp_link_battle_closed(platrevamp_client *c);

/* platrevamp_move.c: play server movement sequences on map objects. */
typedef MapObject *(*platrevamp_move_resolve)(FieldSystem *fs, s64 entity_id,
                                           int is_self, int slot);
extern void platrevamp_script_move_attach(platrevamp_client *c);
extern void platrevamp_script_move_mark_pending(void);
extern void platrevamp_script_move_pump(FieldSystem *fs,
                                     platrevamp_move_resolve resolve);
extern int platrevamp_script_move_holds(s64 entity_id);

/* platrevamp_chat.c: the headless log and the upper compose strip (host
 * framebuffer). Windowed, chat is the viewer's own box off the hud page. */
extern void platrevamp_chat_draw(const mmo_chatwin *w, const mmo_chatwin_line *log,
                              int n, const osk_state *osk);

/* platrevamp_font.c: leave the glyph table hostile, under PLATREVAMP_GLYPH_CLOBBER.
 * Host-surface text (HUD, keyboard) is the ROM font, not a second 5x7. */
extern void platrevamp_glyph_clobber(void);
extern int platrevamp_font_ready(void);
extern int platrevamp_font_cell_h(void);
extern int platrevamp_font_draw_utf8(uint32_t *surf, int x, int y, const char *s,
                                  uint32_t fg);
extern int platrevamp_font_width_utf8(const char *s);

/* platrevamp_poketch.c: the vanilla device is switched on only where the story
 * says it was handed over; the window hides the second screen either way. */
extern void platrevamp_poketch_seat(SaveData *save, const platrevamp_script_state *st);
extern void platrevamp_poketch_report(FieldSystem *fs);

/* platrevamp_mail.c: the engine mail app is a display of the server mailbox. */
extern void platrevamp_mail_attach(platrevamp_client *c);
extern void platrevamp_mail_request(s64 mail_id);
extern void platrevamp_mail_window_cmd(unsigned arg);
extern int platrevamp_mail_try_open(FieldSystem *fs);
extern void platrevamp_mail_pump(FieldSystem *fs);

/* platrevamp_union.c: the communication club's join list is the link. */
extern void platrevamp_union_attach(platrevamp_client *c);
extern void platrevamp_union_mark_pending(void);
extern int platrevamp_union_try_open(FieldSystem *fs);
extern void platrevamp_trade_attach(platrevamp_client *c);
extern void platrevamp_contest_link_attach(platrevamp_client *c);
extern void platrevamp_trade_offer(const char *name);
extern void platrevamp_trade_pump(FieldSystem *fs);
/* The link contest's relay. Pumped OUTSIDE the settled gate on
 * purpose: a contest is a field task with an application over it,
 * so the field is never settled while one is running, and the
 * traffic that runs it has to keep moving through all of that. */
extern void platrevamp_contest_link_pump(void);
/* The headless link-contest station: asks for a group, runs the contest the
 * seat starts, and holds the pen the acting round wants. Off unless
 * PLATREVAMP_LAB_CONTEST_LINK names one. mmo/mods/platrevamp/src/platrevamp_contest_lab.c */
extern void platrevamp_contest_lab_attach(platrevamp_client *c);
extern void platrevamp_contest_lab_frame(FieldSystem *fs, int settled);
extern void platrevamp_trade_tick(void);
extern void platrevamp_gtl_attach(platrevamp_client *c);
extern void platrevamp_gtl_mark_pending(void);
extern int platrevamp_gtl_local_command(const char *line);
extern int platrevamp_gtl_try_open(FieldSystem *fs);
extern void platrevamp_gtl_window_cmd(unsigned arg);
extern void platrevamp_gtl_tick(void);
extern void platrevamp_player_attach(platrevamp_client *c);
extern int platrevamp_player_try_open(FieldSystem *fs, const char *name);
extern void platrevamp_widget_attach(platrevamp_client *c);
extern void platrevamp_widget_mark_pending(void);
extern int platrevamp_widget_try_open(FieldSystem *fs);
extern void platrevamp_cries_debug_tick(int settled);
extern void platrevamp_poly_overflow_tick(void); /* platrevamp_debug.c */

/* platrevamp_debug.c: SELECT is the tester's door — warps to the Contest Hall
 * and the Underground, and the story flags either of them reads. */
extern void platrevamp_debug_attach(platrevamp_client *c);
extern void platrevamp_underground_attach(platrevamp_client *c);
extern void platrevamp_fishing_attach(platrevamp_client *c);           /* platrevamp_fishing.c */
extern void platrevamp_apricorn_attach(platrevamp_client *c);          /* platrevamp_apricorn.c */
extern void platrevamp_apricorn_tick(FieldSystem *fs);
extern void platrevamp_fieldmove_attach(platrevamp_client *c);         /* platrevamp_fieldmove.c */
extern void platrevamp_card_attach(platrevamp_client *c);              /* platrevamp_card.c */
extern void platrevamp_look_attach(platrevamp_client *c);              /* platrevamp_look.c */
extern int platrevamp_look_body_gfx(int gfx, int gender);           /* platrevamp_look.c */
extern int platrevamp_look_state_gfx(int look, int playerState);    /* platrevamp_look.c */
extern void platrevamp_look_set_offline(int look);                  /* platrevamp_look.c */
extern void platrevamp_fieldmove_tick(FieldSystem *fs);
extern int platrevamp_encounter_field_busy(const FieldSystem *fs);  /* platrevamp_encounter.c */
extern void platrevamp_encounter_defer(int foe_species, int foe_level);
extern int platrevamp_encounter_deferred(void);
extern void platrevamp_fishing_tick(FieldSystem *fs, platrevamp_client *c);
extern int platrevamp_fishing_take_battle(FieldSystem *fs, const platrevamp_client *c,
                                       int foe_species, int foe_level);
extern void platrevamp_debug_request_open(void);
extern int platrevamp_debug_try_open(FieldSystem *fs);

/* platrevamp_underground.c: the two engine answers it gives are static in that
 * file, so a field going away has to say so. */
extern void platrevamp_underground_forget(void);
extern int platrevamp_underground_active(void);
extern void platrevamp_underground_tick(int latency_ms);
extern void platrevamp_underground_note_step(int running);

/* platrevamp_offline.c: the engine's own save, out to the file the front door
 * named, so a session can be carried on with no server. The ask is held until
 * the field is standing still, so the tick is what answers it. */
extern void platrevamp_offline_export_request(const char *character);
extern int platrevamp_offline_export_tick(platrevamp_client *c);
/* platrevamp_import.c: a save read on the way out, and one offered on the way in.
 * Answers 1 on the frame the session should end on a save the server took. */
extern int platrevamp_import_tick(platrevamp_client *c);
/* platrevamp_playtime.c: the play-time clock, wound from the host's clock
 * because the port fires no timer for the engine's own counter. */
extern void platrevamp_playtime_tick(void);
extern int platrevamp_pokegear_map(int header, int *region, int *wx, int *wy,
                                int *radio, int *calls, int *enc); /* platrevamp_pokegear.c */
extern void platrevamp_grade_frame(FieldSystem *fs); /* platrevamp_grade.c */

/* platrevamp_sprite.c: the engine's own sprite-archive answers, dumped for the
 * client's copy of that arithmetic to be checked against. Off unless asked for,
 * and asked before the client exists because it needs no session. */
extern void platrevamp_sprite_dump_once(void);
extern void platrevamp_sprite_bind_overlay(void);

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
extern void pc_lab_start_map_change(FieldSystem *fieldSystem, const Location *location);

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
static int g_guild_log_asked;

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

/* Whether the connection state is also painted into the guest frame. It is
 * the no-field surface — title, lobby, a dropped session. A running field
 * has the device, and the connection lives there. A run with a window has
 * a better surface still, so the launcher sets PLATREVAMP_HUD=0. Default on,
 * so nothing that relied on it loses it silently. */
static int g_hud_on = 1;

/* The on-screen keyboard — the client's free-text field (osk.c), drawn on
 * the lower (touch) screen and driven by the pad, the pen, and the host
 * keyboard on the .text page. A real surface (creator name, chat, search)
 * opens it through entry.h; PLATREVAMP_OSK=1 brings it up as a standalone
 * demo so both hands can be seen in the guest frame. Default off. */
static osk_state g_osk;
static int       g_osk_on;
static mmo_entry_surface g_osk_surface = MMO_ENTRY_CHAT;

/* The character list / creator a person meets, drawn on the lobby
 * after the title. The title is only the splash. */
static mmo_creator g_creator;
static int         g_creator_osk;
static int         g_in_lobby;
static int         g_leave_lobby;
static int         g_leave_field;

/* Seat the avatar on the server's map. Set when JOINED names a tile;
 * title_exit (named character) or the lobby (the pick path) consumes it. */
static Location g_seat;
static int      g_have_seat;
static int      g_leave_title;

/* The chat window a joined session draws. Hidden on the title. */
static mmo_chatwin g_chat;
/* Set for as long as the engine keyboard is up for a chat line, so START does
 * not toggle underneath it and nothing of ours paints over it. */
static int         g_chat_entry;
/* A defocused line. Clicking out of the box, Escape and START all put the
 * field away without eating what was typed — the draft is poured back in
 * the next time the field opens. Only a send clears it. */
static uint16_t    g_chat_draft[OSK_MAX_TEXT];
static size_t      g_chat_draft_len;
static char        g_whisper_name[PLATREVAMP_ENTITY_NAME_MAX];
/* The channel a composed line goes out on, a wire MMO_CHAT_* the window's
 * active tab picks (PLATREVAMP_HUD_CMD_CHANNEL). NORMAL until told anything,
 * which is also every headless session. */
static int         g_chat_send_type = MMO_CHAT_NORMAL;
/* Who the Whispers channel replies to: the last player whispered at or heard
 * from. Empty until a whisper happens; a reply with nobody to go to is sent
 * with an empty target so the server's own "Whisper who?" lands in the log. */
static char        g_last_whisper[PLATREVAMP_ENTITY_NAME_MAX];

/* The window's typing page, attached when it exists. The window creates it;
 * we never do — a headless boot has no typist and must not leave a page
 * behind. g_text_tail is ours, so a client stopped in a debugger costs the
 * window nothing. */
static struct platrevamp_text_shm *g_text;
static uint32_t                 g_text_tail;

/* PLATREVAMP_FAKE_ENTITY: inject a synthetic remote entity through the real render
 * glue so the avatar path can be seen without a second live player. Default off. */
static int g_fake_entity;

/* PLATREVAMP_FAKE_CROWD=N: the same injection, N at once, so the overworld's crowd
 * ceilings can be measured without N players. Default 0 = off. */
static int g_fake_crowd;

/* PLATREVAMP_FAKE_FOLLOWERS: give the synthetic crowd a Pokemon each, one distinct
 * species per slot, so the peer-follower half and both of its culls can be
 * driven without twelve players carrying twelve different parties. The ids are
 * the follower band's own, so a run with no filled package seats nothing and
 * says so -- which is the same answer a real crowd gets there. Default off. */
static int g_fake_followers;

/* PLATREVAMP_FAKE_NAME: the name a synthetic peer is labelled with, numbered per
 * slot. NULL (unset) leaves the default "Player"; empty is an empty name, so
 * the label path's visible fallback can be driven without a server. Only
 * reaches the fake paths — a real peer's name comes off its spawn packet. */
static const char *g_fake_name;

/* A server-started battle the window cannot present yet. The overworld stays
 * up; this hold is the visible state and the run intent is how it ends.
 * g_battle_ran is so B / the safety send fire once per fight. Wild fights
 * auto-run after a hold so grass cannot freeze a player; a trainer or player
 * fight waits for A/X/Y/L (moves) or B (run / forfeit). */
static int g_battle_ran;
static int g_battle_hold_frames;
static int g_battle_wild;

/* PLATREVAMP_TESTBATTLE: after join, ask the server for a wild fight so a
 * headless boot can watch the hold. Sends twice — the second is the
 * proof the first was settled. Default off. */
static int g_testbattle;
static int g_testbattle_delay;
static int g_testbattle_round;

#define BATTLE_HOLD_RUN_FRAMES 120
#define TESTBATTLE_ASK_DELAY   60
#define TESTBATTLE_ROUNDS      2

/* How many fights PLATREVAMP_TESTBATTLE asks for. A numeric value in the env
 * var IS the round count, so a probe that wants one fight and a settled
 * aftermath can say so; any other on-value keeps the two-round default. */
static int testbattle_rounds(void)
{
    const char *t = platrevamp_dev_env("PLATREVAMP_TESTBATTLE");
    int n;

    if (t == NULL)
        return TESTBATTLE_ROUNDS;
    n = atoi(t);
    return n > 0 ? n : TESTBATTLE_ROUNDS;
}

/* Host-surface fill. The HUD and the no-device keyboard paint ROM-font glyphs
 * on top of these bars; the clip at PC_VIDEO_WIDTH is why they cannot reach a
 * wide frame's extra columns (ENGINE_LIMITS §10). */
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

/* A line of ROM-font text with a dark bar behind it, so it reads over any
 * picture. Quiet if FONT_SYSTEM is not loaded yet -- NitroMain initialises it
 * before the first VBlank, and the HUD only paints after a session starts. */
static void draw_line(uint32_t *surf, int x, int y, const char *text,
                      uint32_t color)
{
    int w, h;

    if (text == NULL || !platrevamp_font_ready())
        return;
    w = platrevamp_font_width_utf8(text);
    h = platrevamp_font_cell_h();
    fill_rect(surf, x - 1, y - 1, w + 2, h + 2, 0x00101018u);
    platrevamp_font_draw_utf8(surf, x, y, text, color);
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
        if (platrevamp_font_ready()) {
            int tw = platrevamp_font_width_utf8(v.label);
            int th = platrevamp_font_cell_h();
            int tx = v.x + (v.w - tw) / 2;
            int ty = v.y + (v.h - th) / 2;

            platrevamp_font_draw_utf8(surf, tx, ty, v.label, fg);
        }
    }

    /* The typed line, low byte of each unit (the layout is ASCII). */
    tn = osk_text_len(&g_osk);
    if (tn > OSK_MAX_TEXT)
        tn = OSK_MAX_TEXT;
    for (t = 0; t < tn; t++)
        typed[t] = (char)(g_osk.text[t] & 0x7F);
    typed[tn] = '\0';
    draw_line(surf, 4, 8, tn ? typed : "TYPE...", 0x0040FF60u);
}

static int creator_live(void)
{
    return g_in_lobby && g_creator.step != MMO_CREATOR_HIDDEN;
}

/* Defined below, beside the avatar cache it walks. */
static void draw_labels(uint64_t frame);

/* --- the duel offer ------------------------------------------------------ *
 *
 * A challenge is an offer, and the offer is a question in front of the
 * challenged player. It is held here rather than answered on arrival because
 * the box needs a settled field: the packet can land mid-warp, mid-dialog or
 * inside a battle scene, and the player still has to be asked. */
static char g_duel_name[PLATREVAMP_ENTITY_NAME_MAX];
static int g_duel_offered;
static int g_duel_asked;

/* PLATREVAMP_DUEL=<name>, and the frames to wait after a join before sending it. */
static const char *g_duel_target;
static int g_duel_delay = -1;

/* PLATREVAMP_TRADE_WITH=<name>: the trade's own env door, the same shape. */
static const char *g_trade_target;
static int g_trade_delay = -1;
#define DUEL_ASK_DELAY 120

static void duel_answered(int yes)
{
    g_duel_offered = 0;
    g_duel_asked = 0;
    if (g_client == NULL)
        return;
    printf("platrevamp: duel %s\n", yes ? "accepted" : "declined");
    platrevamp_client_reply_duel(g_client, yes);
}

static void drive_duel_offer(FieldSystem *fs)
{
    char line[PLATREVAMP_ENTITY_NAME_MAX + 40];

    if (!g_duel_offered || g_duel_asked || g_client == NULL)
        return;
    /* The server drops the offer on its own clock; if it has already gone,
     * so has the question. */
    if (platrevamp_client_duel_pending(g_client) == NULL) {
        g_duel_offered = 0;
        return;
    }
    snprintf(line, sizeof line, "%s wants to battle!",
             g_duel_name[0] ? g_duel_name : "Someone");
    if (platrevamp_dialog_ask_local(fs, line, duel_answered))
        g_duel_asked = 1;
}
static void draw_chat(void);

static void platrevamp_render(uint64_t frame)
{
    pc_gpu2d_render(frame);

    /* An instrument, off unless asked for: the state a screen that printed in
     * another colour leaves the glyph table in. Everything of ours below sets
     * the table for itself, and this is what says so out loud. */
    platrevamp_glyph_clobber();

    /* Before the HUD, so a status line drawn at the top of the screen is never
     * covered by a nameplate that happens to project under it, and after the
     * engine's renderer, so the 3D transform the labels are projected with is
     * the one this frame was drawn by. */
    draw_labels(frame);
    /* The window's own copy of those plates, published in the frame that
     * projected them. */
    platrevamp_hud_publish_plates();

    if (g_osk_on || g_creator_osk
        || (mmo_chatwin_composing(&g_chat) && !platrevamp_hud_windowed()))
        draw_osk();

    if (!platrevamp_hud_windowed())
        draw_chat();
    if (g_client != NULL) {
        const platrevamp_guild *g = platrevamp_client_guild(g_client);

        /* Join seeds 0x80 silently, so EV_GUILD is not the only
         * chance to ask for the log the glance shows. One request
         * until a page arrives or we leave. */
        if (g->in_guild && !g->log_valid && !g_guild_log_asked) {
            g_guild_log_asked = 1;
            (void)platrevamp_client_guild_log(g_client, 0);
        }
        if (!g->in_guild)
            g_guild_log_asked = 0;
    }

    if (g_in_lobby)
        return;

    /* The NET line, wherever the session stands: the poketch app that
     * used to carry it on the field is gone with the poketch mods. It is
     * headless furniture — a run with nobody watching — so a windowed
     * session never draws it, whatever PLATREVAMP_HUD says: the window's own
     * UI is the home of session state, and two captions saying the same
     * thing is one too many. */
    if (g_client != NULL && g_started && g_hud_on
        && !platrevamp_hud_windowed()) {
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
        draw_line(surf, 4, 4, line, status_color(st));

        if ((st == PLATREVAMP_FAILED || st == PLATREVAMP_DISCONNECTED) && g_message[0] != '\0')
            draw_line(surf, 4, 22, g_message, status_color(st));
        else if (st == PLATREVAMP_IN_GAME && g_client != NULL) {
            platrevamp_battle_state battle = platrevamp_client_battle_state(g_client);

            if (battle == PLATREVAMP_BATTLE_ENTERING)
                draw_line(surf, 4, 22, "BATTLE...", 0x00FFD040u);
            else if (battle == PLATREVAMP_BATTLE_ACTIVE
                     && !platrevamp_encounter_scene_up())
                draw_line(surf, 4, 22,
                          g_battle_wild ? "IN BATTLE - B TO RUN"
                                        : "FIGHT A/X/Y/L  B FORFEIT",
                          0x00FF8040u);
        }
    }
}

void platrevamp_save_session_prepare(void); /* platrevamp_save.c */

/* The rest of the constructor, which the one-program build calls on the
 * game's own thread instead (launcher/onebin.c). */
void platrevamp_mod_boot(void);

/* The guest map, claimed once: from the constructor in either kind of
 * process, so nothing a library allocates while the front door is up can land
 * on it, and asked again (as a no-op) by the deferred boot. Returns 0 when the
 * map is held. */
static int guest_claim(void)
{
    static int claimed;

    if (claimed != 0)
        return claimed > 0 ? 0 : -1;
    /*
     * THE GUEST'S ADDRESSES ARE CLAIMED BEFORE THIS FILE ALLOCATES ANYTHING.
     *
     * The engine identity-maps the console's memory at fixed addresses -- ITCM
     * at 0x01FF8000, main RAM at 0x02000000 -- and main() claims them early. A
     * constructor is earlier than early: this one runs before main(), and what
     * it allocates comes off a heap the system places wherever it likes.
     *
     * What actually broke the Windows build was a DLL rather than this heap
     * (sockets.c carries that measurement), so this call is not the fix for
     * it. It is here because the ordering hazard is real and this is the file
     * that creates it: anything allocated before main() can land on an address
     * the guest needs, and the failure reads as "VirtualAlloc failed for ITCM"
     * with nothing pointing back here. armrec_mem_init() is idempotent and
     * says so, so main()'s own call becomes a no-op and claiming first costs
     * one call.
     */
    /*
     * The priority on this constructor and the release below are one
     * mechanism. 101 is the lowest a constructor may ask for, so this runs
     * before every default-priority one -- and the engine registers one per
     * translation unit through nitro/sinit.h, so "default priority" there
     * means about a thousand of them in an order no one chose. The hold comes
     * from earlier still, the PE entry point, because the offender measured on
     * Windows allocates after the C runtime starts and before any constructor.
     * Releasing here and claiming on the next line leaves nothing in between.
     */
    if (mmo_plat_guest_release() != 0)
        printf("platrevamp: the guest range was not held: %s\n",
               mmo_plat_guest_hold_status());

    if (armrec_mem_init() != 0) {
        printf("platrevamp: the guest memory map could not be claimed: %s\n",
               armrec_mem_strerror());
        /*
         * That message names the address that was refused and not the thing
         * holding it, which is the whole of what makes this failure hard: it
         * is the same line whether the offender is a thread stack, a section
         * or a DLL, and only the last of those has ever been identified by
         * reading. So the map is printed here, once, at the moment of the
         * refusal -- ITCM at 0x01FF8000 through past OAM, which is the range
         * the guest needs and the range a 32-bit host fills bottom-up.
         */
        printf("platrevamp: the entry point: %s\n", mmo_plat_guest_hold_status());
        mmo_plat_map_report("the guest map was refused; who holds it:",
                            0x00010000UL, 0x0B000000UL);
        return claimed = -1;
    }

    claimed = 1;
    return 0;
}

/* Runs before the engine's main(). Allocating the client here is the cheapest
 * honest proof that libplatrevamp is linked, callable and ABI-compatible in this
 * process, and it opens no socket, so a boot with no server behaves like any
 * other boot. The handle is kept (not freed) so the per-frame pump has something
 * to drive. A session also drops PC_SAVE here: the card is first asked during
 * InitSystem, which is after this constructor and before platrevamp_boot_kind.
 *
 * STARTED AS THE FRONT DOOR (inproc.h), only the guest map is claimed here and
 * the rest waits for platrevamp_mod_boot. Everything below it reads the session's
 * environment -- PLATREVAMP_SESSION, PLATREVAMP_EXPORT, PC_SAVE, the display rows --
 * and in that process the session does not exist yet: the front door states
 * it, starts the game on a thread, and the thread calls platrevamp_mod_boot
 * before the engine's main(), which is the same moment this constructor stands
 * for in a process that is only the game. */
__attribute__((constructor(101))) static void platrevamp_announce(void)
{
    if (mmo_inproc_front_door()) {
        guest_claim();
        return;
    }
    platrevamp_mod_boot();
}

void platrevamp_mod_boot(void)
{
    static int done;

    if (done)
        return;
    done = 1;
    /* The launcher points stdout at the playthrough log; without this the
     * trace sits in a stdio block until the buffer happens to fill, and the
     * line that explains a crash is the one still buffered when it dies. */
    setvbuf(stdout, NULL, _IOLBF, 0);

    /* Before the guest map is claimed, which is the earliest failure this
     * program has and one a player has never been able to report: a window
     * that closed. The report lands in the logs folder beside the trace above
     * (platform.h). */
    mmo_plat_crash_install("client");

    if (guest_claim() != 0)
        return;

    platrevamp_save_session_prepare();

    g_client = platrevamp_client_new();

    if (g_client == NULL) {
        printf("platrevamp: " MMO_CLIENT_VERSION " linked, but the client would not allocate\n");
        return;
    }

    printf("platrevamp: %s %s in-process, status %s\n",
        MMO_CLIENT_NAME,
        MMO_CLIENT_VERSION,
        platrevamp_status_name(platrevamp_client_status(g_client)));
    /* WHAT THIS RUN WAS ACTUALLY HANDED, because a display setting that does
     * not seem to be doing anything is a question the log could not answer:
     * the port only names --hd3d when the machine cannot keep up with it, so a
     * run at the wrong internal resolution and a run at the right one read the
     * same. Reported rather than acted on -- these belong to the port and the
     * launcher, and this is the process that got them. */
    {
        const char *hd = getenv("PC_HD3D");
        const char *asp = getenv("PC_ASPECT");
        const char *pace = getenv("PC_PACE");

        printf("platrevamp: host display — hd3d %s, aspect %s, pace %s\n",
               hd != NULL && hd[0] != '\0' ? hd : "1 (unset)",
               asp != NULL && asp[0] != '\0' ? asp : "native (unset)",
               pace != NULL && pace[0] != '\0' ? pace : "1 (unset)");
    }
    platrevamp_bag_attach(g_client);
    platrevamp_dialog_attach(g_client);
    platrevamp_script_move_attach(g_client);
    platrevamp_mail_attach(g_client);
    platrevamp_union_attach(g_client);
    platrevamp_trade_attach(g_client);
    platrevamp_contest_link_attach(g_client);
    platrevamp_contest_lab_attach(g_client);
    platrevamp_gtl_attach(g_client);
    platrevamp_player_attach(g_client);
    platrevamp_widget_attach(g_client);
    platrevamp_debug_attach(g_client);
    platrevamp_underground_attach(g_client);
    platrevamp_fishing_attach(g_client);
    platrevamp_apricorn_attach(g_client);
    platrevamp_fieldmove_attach(g_client);
    platrevamp_card_attach(g_client);
    platrevamp_look_attach(g_client);
}

/* A session is wanted when PLATREVAMP_SESSION says so. That is the play path:
 * the window joins, the title says our name, and Continue / New Game is not
 * offered, because a session has no player save.
 *
 * It is a yes/no and nothing else. WHICH server is not asked here and is not
 * asked anywhere -- the address is compiled into the netcode (endpoint.h) --
 * so this is only the difference between playing and booting the port, which
 * is what a frame dump and the engine checks still want. */
static int session_configured(void)
{
    const char *s = getenv("PLATREVAMP_SESSION");

    return s != NULL && s[0] != '\0' && s[0] != '0';
}

/* PLAY OFFLINE's front door is this game's character select, not Platinum's
 * title (the owner's ask, 2026-09-08: "exactly like the menu from PlatRevamp,
 * just without 'new character'"). Four reports of "it just boots regular
 * pokemon platinum" were about that screen and never about the save behind it,
 * and a caption could not have fixed it: the player still meets NEW GAME
 * first, and NEW GAME overwrites the character that was just carried out.
 *
 * THE FOURTH REPORT WAS A FRESH INSTALL, and the first cut of this had an
 * exception that swallowed it whole: with no save it stood aside and let the
 * port's title stand, "because that is where NEW GAME lives". A player who
 * unzips a build and presses PLAY OFFLINE has no save, so the one screen they
 * were promised was the one screen they could not reach. There is no exception
 * now. With a save the row is the character; with none it is NEW GAME, which
 * is the same row an account with no characters meets online.
 *
 * Non-zero once the list below has been seated; the whole of the offline
 * branch reads it. */
static int g_offline_lobby;

/* And which of the two the player picked, because they end in different engine
 * applications: a saved game continues, a new one starts the cartridge's own
 * new game. OFFLINE_NEW_OPENING is the one-press row (mmo_creator_direct_new)
 * that hands the name and gender to Rowan's opening; OFFLINE_NEW_CREATED is the
 * mod's own creator, which has already asked them. */
enum { OFFLINE_NEW_NONE = 0, OFFLINE_NEW_OPENING, OFFLINE_NEW_CREATED };
static int g_offline_new_game;

/* What the creator answered for an offline new character, held from A on the
 * body to the moment the lobby hands over to the game. */
static char g_offline_name[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
static int g_offline_gender;
static int g_offline_look = -1;

/* The look waits here for the trainer id GameStartNewSave rolls, so the file
 * beside the save can name which trainer wears it (offline_look_settle). */
static int g_offline_look_unsaved;

/* Whether the front door pressed PLAY OFFLINE.
 *
 * The lobby is that ROW's screen, not "any boot with no server". A bare boot of
 * this binary with a save on the chip is how the engine checks, the save lab
 * and half the suite measure things, and they want the port's own title with
 * the port's own timings; the first cut of this took the lobby on every
 * session-less boot and pushed four unrelated tests out of step. So the front
 * door says which row it is, the same way it says whether there is a session,
 * and everything else is left alone. */
static int offline_row(void)
{
    const char *s = getenv("PLATREVAMP_OFFLINE");

    return s != NULL && s[0] != '\0' && s[0] != '0';
}

/* The list is seated, so leave the title for it without waiting to be asked.
 *
 * ONLINE NOBODY PRESSES ANYTHING EITHER: the title is up while the join runs,
 * and `creator_take_list()` sets the same flag the moment the character list
 * arrives, so the screen a player meets is the character select and the title
 * was a loading screen they passed through. Offline the list is known before
 * the title is even enqueued, so the wait is zero and the press was pure
 * ceremony -- and it was ceremony in front of the one screen this whole row
 * exists to show. `platrevamp_title_hold` still answers a press that beats the
 * fade. */
static void offline_lobby_taken(void)
{
    g_offline_lobby = 1;
    g_leave_lobby = 1;
}

/* One row: the character on the chip, or NEW GAME where there is none.
 *
 * SaveData_Init does the load (savedata.c: SaveData_LoadCheck then
 * SaveDataState_Load, dataExists set there), so by the time NitroMain asks for
 * a boot kind the TrainerInfo is real. OFFLINE.md said the opposite -- that
 * SaveData_Load runs only in GameStartLoadSave_Init -- and that was the one
 * measurement this phase owed; it is why the port's own CONTINUE box can draw
 * a name and a badge count before anything is picked (main_menu.c).
 *
 * The row needs a name and a gender and nothing else: an appearance may be
 * empty (game.h) and the lobby only draws a body on the APPEAR step, which
 * neither of these two lists ever reaches. */
/* A map this client did not ship. The porter appends a ported header after the
 * engine's own last one, so 594 is the first (tools/portmap.py). Four places
 * ask: the sight scan, the script gate, the A press and the select card. */
#define PLATREVAMP_PORTED_HEADER_FIRST 594

/* The region the save stands in now, for the select card. A ported map is
 * Johto or Kanto by the device's own table (platrevamp_pokegear.c); one the
 * table does not place came over with HeartGold, whose home is Johto. */
static int offline_save_region(SaveData *saveData)
{
    Location *loc = FieldOverworldState_GetPlayerLocation(
        SaveData_GetFieldOverworldState(saveData));
    int region = 0;

    if (loc == NULL || (int)loc->mapHeaderID < PLATREVAMP_PORTED_HEADER_FIRST)
        return MMO_REGION_SINNOH;
    if (platrevamp_pokegear_map((int)loc->mapHeaderID, &region, NULL, NULL,
                             NULL, NULL, NULL))
        return region == 1 ? MMO_REGION_KANTO : MMO_REGION_JOHTO;
    return MMO_REGION_JOHTO;
}

/* THE BODY AN OFFLINE CHARACTER CHOSE, kept beside the save.
 *
 * Online the body is the server's record; offline there is no record, and the
 * cartridge's save has no field for a look it never had. So it is a line in
 * `<PC_SAVE>.look`, naming the trainer id it belongs to: a save carried in from
 * elsewhere, or a new game begun some other way, has another id and comes up
 * in its own gender's Platinum trainer rather than in somebody else's look. */
static int offline_look_path(char *out, size_t cap)
{
    const char *save = getenv("PC_SAVE");
    int n;

    if (save == NULL || save[0] == '\0' || strcmp(save, "none") == 0)
        return -1;
    n = snprintf(out, cap, "%s.look", save);
    return (n > 0 && (size_t)n < cap) ? 0 : -1;
}

static void offline_look_restore(TrainerInfo *info)
{
    char path[1100];
    unsigned long id = 0;
    int look = -1;
    FILE *f;

    platrevamp_look_set_offline(-1);
    if (info == NULL || offline_look_path(path, sizeof path) != 0)
        return;
    f = fopen(path, "r");
    if (f == NULL)
        return;
    if (fscanf(f, "look %d id %lu", &look, &id) == 2
        && (u32)id == TrainerInfo_ID(info) && look >= 0
        && look < MMO_APPEAR_LOOK_COUNT) {
        platrevamp_look_set_offline(look);
        printf("platrevamp: offline look %d for this save\n", look);
    }
    fclose(f);
}

/* Written once the field is up, because the trainer id it is keyed on is
 * rolled by GameStartNewSave, after the lobby has already handed over. A
 * Platinum body writes the file too, so an older look beside the same save
 * cannot come back. */
static void offline_look_settle(FieldSystem *fs)
{
    char path[1100];
    FILE *f;

    if (!g_offline_look_unsaved || fs == NULL || fs->saveData == NULL)
        return;
    g_offline_look_unsaved = 0;
    if (offline_look_path(path, sizeof path) != 0)
        return;
    f = fopen(path, "w");
    if (f == NULL) {
        printf("platrevamp: cannot keep the offline look in %s\n", path);
        return;
    }
    fprintf(f, "look %d id %lu\n", g_offline_look,
            (unsigned long)TrainerInfo_ID(SaveData_GetTrainerInfo(fs->saveData)));
    fclose(f);
}

static int offline_lobby_seat(SaveData *saveData)
{
    mmo_character_list list;
    TrainerInfo *info = NULL;
    char why[64];

    if (saveData == NULL || session_configured() || !offline_row())
        return 0;

    memset(&list, 0, sizeof list);
    if (SaveData_DataExists(saveData))
        info = SaveData_GetTrainerInfo(saveData);

    mmo_creator_reset(&g_creator);
    g_offline_new_game = OFFLINE_NEW_NONE;

    if (info == NULL) {
        /* Nothing has been played or carried out here yet. One row, NEW
         * CHARACTER, and A on it walks the same creator an account with no
         * characters meets online: the name, the gender, the body. What it
         * answers starts the cartridge's own new game without Rowan asking
         * any of it again (offline_new_character). */
        mmo_creator_set_list(&g_creator, &list);
        offline_lobby_taken();
        printf("platrevamp: offline character select: nothing saved here, so NEW CHARACTER\n");
        return 1;
    }
    offline_look_restore(info);

    list.count = 1;
    list.held = 1;
    list.entry[0].id = (s64)TrainerInfo_ID(info);
    list.entry[0].gender = (int)TrainerInfo_Gender(info);
    list.entry[0].region = offline_save_region(saveData);
    mmo_charcode_to_utf8((const mmo_charcode *)TrainerInfo_Name(info),
                         list.entry[0].name, sizeof list.entry[0].name);

    mmo_creator_fix_list(&g_creator, 1);
    mmo_creator_set_list(&g_creator, &list);
    offline_lobby_taken();
    printf("platrevamp: offline character select: \"%s\" (%s)\n",
           list.entry[0].name[0] ? list.entry[0].name : "?",
           list.entry[0].gender == 1 ? "girl" : "boy");

    /* The row is shown either way -- "your character, and here is why it will
     * not open" is a better screen than an empty one -- but a save naming a
     * species the loaded packages cannot draw is refused here rather than
     * crashing later. A refusal on a fixed list is what makes the row
     * unpickable (creator.c), so this is the whole of the door. */
    if (platrevamp_offline_save_unsupported(saveData, why, sizeof why) != 0) {
        printf("platrevamp: this save cannot be opened: %s\n", why);
        mmo_creator_refuse(&g_creator, why);
    }
    return 1;
}

/* Boot straight into a map, skipping the title and the Rowan intro.
 *
 * Gated on PLATREVAMP_BOOT_WORLD. That is a measurement seam (the save lab
 * and the crowd/heap boots), not the path a player meets: a local new
 * save is not the game. The play path is platrevamp_boot_kind() == 2, and
 * platrevamp_dev_env is why a release cannot be talked into this one.
 */
int platrevamp_boot_into_world(void *saveDataVoid)
{
    const char *s = platrevamp_dev_env("PLATREVAMP_BOOT_WORLD");

    if (s == NULL || s[0] == '\0' || s[0] == '0')
        return 0;

    pc_lab_start_new_save((SaveData *)saveDataVoid);
    platrevamp_poketch_seat((SaveData *)saveDataVoid, NULL);
    printf("platrevamp: booting straight into the overworld\n");
    return 1;
}

/* Which application NitroMain should enqueue.
 *
 *   0  the port's own opening (Nintendo / Game Freak / Pokemon), then
 *      its title and Continue / New Game. Nobody asked for either of the
 *      front door's two rows, so this is a bare boot of the binary: the
 *      engine checks, the save lab, and every measurement that wants the
 *      port's own screens and the port's own timings.
 *   1  PLATREVAMP_BOOT_WORLD: field new-save. The save lab and the fused
 *      checks that need a map.
 *   2  our title: skip the opening logos, sit on it, do not offer
 *      Continue / New Game. Two ways in, one per row of the front door.
 *      PLAY -- the join runs beside the title and a successful join leaves
 *      it for the server's map. Or PLAY OFFLINE, where the title leads to
 *      the character select: one row, which is the saved character where
 *      there is one and NEW GAME where there is not.
 */
int platrevamp_boot_kind(void *saveDataVoid)
{
    platrevamp_sprite_bind_overlay();

    if (platrevamp_boot_into_world(saveDataVoid))
        return 1;
    if (session_configured()) {
        printf("platrevamp: session title\n");
        return 2;
    }
    if (offline_lobby_seat(saveDataVoid)) {
        printf("platrevamp: offline title\n");
        return 2;
    }

    return 0;
}

/* Replace the title's PRESS START string with the game's name. No-op on a
 * plain boot -- no session and no offline save -- so the port's own title,
 * which is where NEW GAME lives, stays the port's. */
void platrevamp_title_name(void *stringVoid)
{
    String *s = stringVoid;
    mmo_charcode buf[24];

    if ((!session_configured() && !g_offline_lobby) || s == NULL)
        return;
    mmo_utf8_to_charcode("PLATINUM REVAMPED", buf, sizeof buf / sizeof buf[0]);
    String_Clear(s);
    String_CopyChars(s, (const charcode_t *)buf);
}

/* Stay on our title: do not walk Continue / New Game, do not clear the
 * save, do not replay the opening. A / Start, the clear-save combo and
 * the opening replay all become the lobby instead.
 *
 * [exit] is which of the title's three ways off is asking, numbered here and
 * passed as a literal by the patch (PLATREVAMP_TITLE_* below). In a session all
 * three are ours, because there is no local save to clear or continue.
 *
 * Offline, two of the three are. START MENU is the lobby's. THE OPENING REPLAY
 * IS HELD TOO, and it is the one that would have kept the whole complaint
 * alive: the port replays its opening cutscene after 900 idle frames, so a
 * player who reads the offline title for fifteen seconds watches Nintendo,
 * GAME FREAK and the Pokemon logo -- which is "it just boots pokemon platinum"
 * as literally as the sentence can be meant. Our title does not wander off.
 *
 * The clear-save combo is the one that passes through. It is the ONLY way back
 * to a new game once a save exists (the lobby has no create row, by the owner's
 * ask), it is three buttons held on purpose rather than something anyone hits
 * by accident, and the port's own confirmation screen guards it.
 *
 * The numbers are ours and not `enum TitleScreenNextApp` on purpose. The first
 * cut passed the enum and compared against 0, which is `NEXT_APP_NONE` and not
 * the start menu, so offline fell through to the port's main menu and the drive
 * walked title -> CONTINUE into the field with no lobby line in the log at
 * all. A caller that knows statically which exit it is should say so. */
#define PLATREVAMP_TITLE_START_MENU 0
#define PLATREVAMP_TITLE_CLEAR_SAVE 1
#define PLATREVAMP_TITLE_REPLAY     2

int platrevamp_title_hold(int exit)
{
    if (!session_configured()) {
        if (!g_offline_lobby || exit == PLATREVAMP_TITLE_CLEAR_SAVE)
            return 0;
        if (exit == PLATREVAMP_TITLE_START_MENU)
            g_leave_lobby = 1;
        return 1;
    }
    if (!g_have_seat)
        g_leave_lobby = 1;
    return 1;
}

/* The join named a map and a tile. Title_Main asks this every frame;
 * once it is true the title fades out and Title_Exit seats the field
 * (named character) or the lobby (the pick path). */
static int g_seated;

/* The pending seat came from a server warp (0xE_ MapTransition + LoadMap),
 * not from a desync correction. A warp faded the screen out and told the
 * engine a transition began, so it must end in a real map change even when
 * the destination is the header — or the tile — the player already stands
 * on; snapping leaves the transition half-done, the screen dark, and
 * LandDataManager_Tick asserting on a target that teleported under it. */
static int g_seat_reload;

/* A STEP ONTO A TILE THE ENGINE WARPS FROM -- an exit mat, a stair, an
 * escalator -- is answered twice. The server warps on the step itself (a
 * Movement into a warp tile), the engine a frame or a press later
 * (field_control.c asks the tile and the held direction), and the server's
 * answer arrives in between. Seating that answer with a reload cut the exit
 * to black and the walk out of the far door was never seen; a door walked
 * INTO is a face, not a step, so those kept their animation -- the "more
 * than half the time" the owner measured on 2026-09-02. So a seat that
 * names the map the warp event under the player leads to is TAKEN AS THE
 * ENGINE'S OWN TRANSITION (engine_transition_to_seat): the same task the
 * engine would have started, door swing and all, and the landing settles
 * the seat where the server said. The first cut at this held the seat on a
 * frame count and let the engine go first, which reloaded the exit tile
 * under a player four steps away whenever the engine's landing was taken
 * for the server's arrival; the engine's transition is the one thing that
 * cannot be raced. The other order -- the engine landed first and reported
 * it -- makes the server's answer a confirmation, not a reload, for as long
 * as such an answer can still be on its way. */
static int g_local_landing_header = -1;
static int g_local_landing_frames;
#define LOCAL_LANDING_FRAMES 240
/* What the server said the player was riding when that report went out. While
 * this still matches, the report has not been answered and the mount the engine
 * has is newer than the one the server is talking about (apply_local_mount). */
static int g_landing_mount;
static int local_is_surfing(void);
/* And the third order: the engine STARTED its own transition and the server's
 * answer arrives while it is still in flight. Nothing has landed, so the
 * confirmation above cannot fire, and the seat reloaded the map the engine
 * was in the middle of bringing up -- a second fade to black on the far side
 * of the exit, half the warps of the owner's r1169 log ("re-loading header 411
 * at (116,886); 0,0 tiles"). field_control.c asks platrevamp_allow_local_warp
 * before it takes a warp, which is the first moment this side knows the engine
 * is going; a server warp naming that same header while the intent stands is
 * the same answer to the same step, and belongs to the transition already
 * running rather than to a new one. */
static int g_engine_warp_header = -1;
static int g_engine_warp_frames;
/* The seat the engine's own transition is fulfilling. Its landing is not
 * snapped to the server's tile: the transition ends on the door tile and
 * the walk out of the door is a step that follows, so a seat applied the
 * frame the task ended put the player one tile out before that step and
 * two after it, and the server snapped them back (owner, r1016). The
 * engine's landing is reported as a local warp once the walk is over, and
 * the server's record moves to it. */
static int g_seat_engine;

/* The join's character, written into the save the engine will show. Gender
 * has to land before FieldMapChange_CreateObjects reads it; the id is
 * rewritten after GameStartNewSave rolls its own. PLATREVAMP_PLAYER_NAME still
 * wins inside TrainerInfo_SetName, so the name check can drive a wide name
 * without a session. */
static char s_player_name[33];
static s64 s_player_id;
static int s_player_gender = -1;
static int s_pending_gfx = -1;
static int s_player_announced;
static int s_money_seat;

/* The cash field is the server's while a session has seated it. Give/Take/Set
 * in the engine are the local shop, script and mint paths; they must not
 * change the number the server just sent. The seat path below is the one
 * write that is allowed through. No session (the lab, a vanilla boot) keeps
 * the original writers. */
int platrevamp_trainer_money_may_write(void)
{
    const platrevamp_world_state *ws;

    if (s_money_seat)
        return 1;
    if (g_client == NULL)
        return 1;
    ws = platrevamp_client_world_state(g_client);
    if (ws == NULL || !ws->valid)
        return 1;
    return 0;
}

/* The gates Give/Take call. Both report the delta and LET THE WRITE PROCEED
 * — refusing was the mart selling nothing and buying for free, the same
 * lesson the bag gates learned the same afternoon. Silent while the SERVER
 * shop is open, because that flow pays over its own RPC. SetMoney keeps the
 * old refusal: it is absolute, and the seat is the one absolute writer. */
static int money_report(int delta)
{
    const platrevamp_shop *shop;

    if (platrevamp_trainer_money_may_write())
        return 1;
    shop = platrevamp_client_shop(g_client);
    if (shop == NULL || !shop->valid || !shop->open) {
        if (platrevamp_client_send_money_delta(g_client, delta) == 0)
            printf("platrevamp: money %s by %d — telling the server\n",
                   delta < 0 ? "spent" : "earned", delta < 0 ? -delta : delta);
    }
    return 1;
}

int platrevamp_trainer_money_gate_give(u32 amount)
{
    return money_report((int)amount);
}

int platrevamp_trainer_money_gate_take(u32 amount)
{
    return money_report(-(int)amount);
}

/*
 * Not static any more: platrevamp_offline.c seats the OFFLINE wallet over the
 * online one for the length of the export save, because the two homes keep
 * separate wallets and the image this session writes is about to become the
 * offline game. The seat is the one absolute writer of money -- SetMoney
 * outside it is refused (platrevamp_trainer_money_may_write) -- so a caller that
 * needs the engine's own number to change has to come through here.
 */
void platrevamp_seat_trainer_money(TrainerInfo *info, s32 money)
{
    u32 value;

    if (info == NULL)
        return;
    value = money < 0 ? 0u : (u32)money;
    s_money_seat = 1;
    TrainerInfo_SetMoney(info, value);
    s_money_seat = 0;
    printf("platrevamp: money %u\n", TrainerInfo_Money(info));
}

/* The rival's name, into the block the engine's own BufferRivalName reads.
 *
 * On a cartridge this is typed at a naming screen during Rowan's opening. A
 * session skips that opening, so nothing ever wrote `MiscSaveBlock`'s copy and
 * every `{STRVAR}` slot a scene filled with it came out empty — the rival with
 * no name, which is what a player sees the first time Barry says anything.
 *
 * The server used to answer this itself, as `ScriptContext.bufferRivalName`
 * over a region constant, back when it ran the cutscene. It does not run the
 * cutscene any more, so the constant has to live where the VM can read it.
 * Seated beside the trainer, on the same event, because both are "who this save
 * says the people are".
 *
 * A DEFAULT AND ONLY A DEFAULT, which is what the empty test below buys. MISC
 * now crosses whole and is stored per character (platrevamp_save_blocks.c), so the
 * name a character already has is the name they keep; the constant fills a
 * block nobody has written yet. Writing it unconditionally would put this
 * build's idea of the rival back over a stored one every join, which is the
 * two-writer problem that kept the whole block off the wire in the first place.
 *
 * ASKED ON EVERY SEAT, AND THAT IS STILL THE POINT. `seat_trainer` runs twice:
 * once before `GameStartNewSave` is enqueued, and again from the field once that
 * path has rolled its own. `MiscSaveBlock_Init` is in between, and it does not
 * merely clear the block -- it fills `rivalName` with MMO_CHAR_EOS explicitly. A
 * one-shot latch here therefore wrote the name into the copy that gets wiped and
 * never into the one a scene reads, which is a rival with no name on the play
 * path while a --world boot, whose ordering is the other way round, looked
 * fixed. Cheap enough to redo; the log line is what is kept to once. */
void platrevamp_rival_name_default(SaveData *save)
{
    static int announced;
    MiscSaveBlock *misc;
    const charcode_t *have;
    mmo_charcode buf[TRAINER_NAME_LEN + 2];
    String *name;

    if (save == NULL)
        return;
    misc = SaveData_MiscSaveBlock(save);
    if (misc == NULL)
        return;
    have = MiscSaveBlock_RivalName(misc);
    if (have != NULL && have[0] != MMO_CHAR_EOS)
        return;
    name = String_Init(TRAINER_NAME_LEN + 2, HEAP_ID_APPLICATION);
    if (name == NULL)
        return;
    mmo_utf8_to_charcode(PLATREVAMP_RIVAL_NAME, buf,
                         (int)(sizeof buf / sizeof buf[0]));
    String_CopyChars(name, (const charcode_t *)buf);
    MiscSaveBlock_SetRivalName(misc, name);
    String_Free(name);
    if (!announced) {
        announced = 1;
        printf("platrevamp: rival is %s\n", PLATREVAMP_RIVAL_NAME);
    }
}

/* The badges the server says this character has earned, into TrainerInfo.
 * This engine's own field-move routines ask the save (CheckBadgeAcquired in
 * front of every rock, tree and boulder), and so does every Sinnoh gate; the
 * world state carries the ids in the engine's own numbering, the first gym's
 * badge 0. Without this a visitor with eight badges could smash nothing. */
static void seat_badges(SaveData *save)
{
    const platrevamp_world_state *ws = platrevamp_client_world_state(g_client);
    TrainerInfo *info;
    int i, seated = 0;

    if (ws == NULL || !ws->valid || save == NULL)
        return;
    info = SaveData_GetTrainerInfo(save);
    if (info == NULL)
        return;
    for (i = 0; i < ws->badge_count && i < MMO_WS_BADGE_MAX; i++) {
        int id = ws->badges[i];

        if (id < 0 || id >= 8)
            continue;
        if (!TrainerInfo_HasBadge(info, id)) {
            TrainerInfo_SetBadge(info, id);
            seated++;
        }
    }
    if (seated > 0)
        printf("platrevamp: %d badge(s) seated (%d earned)\n", seated, ws->badge_count);
}

static void seat_trainer(SaveData *save)
{
    const platrevamp_world_state *ws;
    TrainerInfo *info;
    uint8_t utf16[66];
    mmo_charcode name[33];
    size_t n;

    if (save == NULL || g_client == NULL)
        return;
    ws = platrevamp_client_world_state(g_client);
    if (ws == NULL || !ws->valid)
        return;
    if (ws->name[0] == '\0' && ws->character_id == 0)
        return;

    info = SaveData_GetTrainerInfo(save);
    if (info == NULL)
        return;

    if (ws->name[0] != '\0') {
        n = 0;
        while (ws->name[n] != '\0' && n < 32) {
            utf16[n * 2] = (uint8_t)ws->name[n];
            utf16[n * 2 + 1] = 0;
            n++;
        }
        mmo_utf16le_to_charcode(utf16, n * 2, name, 33);
        TrainerInfo_SetName(info, (const charcode_t *)name);
    }
    if (ws->gender == 0 || ws->gender == 1)
        TrainerInfo_SetGender(info, ws->gender);
    /* The trainer id is deliberately NOT written here. It used to be the low
     * half of the character's entity id, and the server keeps a kind tag in
     * exactly those bits, so every player's card read IDNo 36864. The id is
     * the one GameStartNewSave rolls, kept across joins as a save block
     * (platrevamp_save_blocks.c); the full character id is what the log and the
     * world-state snapshot carry. */
    platrevamp_seat_trainer_money(info, ws->money);
    platrevamp_rival_name_default(save);

    if (!s_player_announced
        || s_player_id != ws->character_id
        || s_player_gender != ws->gender
        || strcmp(s_player_name, ws->name) != 0) {
        printf("platrevamp: player is %s (%s) id %lld\n",
               ws->name[0] ? ws->name : "?",
               ws->gender ? "female" : "male",
               (long long)ws->character_id);
        snprintf(s_player_name, sizeof s_player_name, "%s", ws->name);
        s_player_id = ws->character_id;
        s_player_gender = ws->gender;
        s_player_announced = 1;
    }
}

int platrevamp_title_leave(void)
{
    return g_leave_title || g_leave_lobby;
}

static void seat_and_enter_field(SaveData *saveData)
{
    Location *loc;

    if (saveData == NULL || !g_have_seat)
        return;

    pc_lab_start_new_save(saveData);
    platrevamp_poketch_seat(saveData, platrevamp_client_script_state(g_client));
    loc = FieldOverworldState_GetPlayerLocation(SaveData_GetFieldOverworldState(saveData));
    *loc = g_seat;
    /* Name and gender must land before GameStartNewSave: it derives the
     * Union Room appearance from gender, and FieldMapChange builds the
     * avatar from TrainerInfo_Gender. */
    seat_trainer(saveData);
    EnqueueApplication(FS_OVERLAY_ID(game_start), &gGameStartNewSaveAppTemplate);
    printf("platrevamp: leaving %s for header %d at (%d,%d)\n",
           g_in_lobby ? "lobby" : "title",
           (int)g_seat.mapHeaderID, g_seat.x, g_seat.z);
}

BOOL platrevamp_lobby_init(ApplicationManager *appMan, int *state);
BOOL platrevamp_lobby_main(ApplicationManager *appMan, int *state);
BOOL platrevamp_lobby_exit(ApplicationManager *appMan, int *state);

static const ApplicationManagerTemplate sLobbyApp = {
    platrevamp_lobby_init,
    platrevamp_lobby_main,
    platrevamp_lobby_exit,
    FS_OVERLAY_ID_NONE
};

int platrevamp_title_exit(int nextApp, void *saveDataVoid)
{
    SaveData *saveData = saveDataVoid;

    (void)nextApp;
    if (saveData == NULL)
        return 0;

    /* A named character joined while the title was still up: skip the
     * lobby and seat the field the way a CLI join does. */
    if (g_leave_title && g_have_seat) {
        seat_and_enter_field(saveData);
        g_leave_title = 0;
        return 1;
    }

    if (g_leave_lobby) {
        EnqueueApplication(FS_OVERLAY_ID_NONE, &sLobbyApp);
        printf("platrevamp: leaving title for character select\n");
        g_leave_lobby = 0;
        return 1;
    }
    return 0;
}

static void creator_submit(void);

mmo_creator *platrevamp_lobby_creator(void)
{
    return &g_creator;
}

void platrevamp_lobby_commit(void)
{
    creator_submit();
}

/* Whether this lobby is PLAY OFFLINE's, for the lobby's own naming screen. */
int platrevamp_lobby_offline(void)
{
    return g_offline_lobby;
}

int platrevamp_lobby_ready_to_field(void)
{
    return g_leave_field && (g_have_seat || g_offline_lobby);
}

/* The cartridge's own new game, with the creator's answers where Rowan's
 * opening would have asked for them: the same clear, start location, 3000 and
 * bag (pc_lab_start_new_save is StartNewSave), then the name, the gender and
 * the rival's default, then GameStartNewSave -- which is where the opening
 * itself ends, rolling the trainer id and dressing the save for the field. */
static void offline_new_character(SaveData *save)
{
    TrainerInfo *info;
    mmo_charcode name[TRAINER_NAME_LEN + 1];

    pc_lab_start_new_save(save);
    info = SaveData_GetTrainerInfo(save);
    mmo_utf8_to_charcode(g_offline_name, name, TRAINER_NAME_LEN + 1);
    TrainerInfo_SetName(info, (const charcode_t *)name);
    TrainerInfo_SetGender(info, g_offline_gender);
    platrevamp_rival_name_default(save);
    platrevamp_look_set_offline(g_offline_look);
    g_offline_look_unsaved = 1;
    EnqueueApplication(FS_OVERLAY_ID(game_start), &gGameStartNewSaveAppTemplate);
    printf("platrevamp: leaving the lobby for a new offline game as \"%s\"\n",
           g_offline_name);
}

void platrevamp_lobby_enter_field(SaveData *save)
{
    if (g_offline_lobby) {
        /* Two templates, and the wrong one on either side is the whole of what
         * this branch is for. gGameStartLoadSaveAppTemplate is the port's own
         * CONTINUE and ends in gFieldSystemContinueTemplate; the NEW SAVE the
         * online seat enqueues would clear the character just picked.
         * gGameStartRowanIntroAppTemplate is the port's own NEW GAME -- clear,
         * start location, 3000, then the opening that asks the name -- which is
         * what the row past the end asked for. */
        if (g_offline_new_game == OFFLINE_NEW_CREATED) {
            offline_new_character(save);
        } else if (g_offline_new_game == OFFLINE_NEW_OPENING) {
            EnqueueApplication(FS_OVERLAY_ID(game_start),
                               &gGameStartRowanIntroAppTemplate);
            printf("platrevamp: leaving the lobby for a new offline game\n");
        } else {
            EnqueueApplication(FS_OVERLAY_ID(game_start),
                               &gGameStartLoadSaveAppTemplate);
            printf("platrevamp: leaving the lobby for the offline save\n");
        }
        g_offline_new_game = OFFLINE_NEW_NONE;
    } else if (g_have_seat)
        seat_and_enter_field(save);
    g_in_lobby = 0;
    g_leave_field = 0;
}

void platrevamp_lobby_set_active(int on)
{
    g_in_lobby = on;
}

/* Hide the Platinum wordmark, the grayscale Pokemon logo, and GAME
 * FREAK Presents. The PRESS START layer carries the name we just set.
 * Offline with a save this is the same front door as the session's and it
 * says so; offline with none it is the port's title untouched, because that
 * screen's job there is NEW GAME. */
int platrevamp_title_present(void)
{
    return session_configured() || g_offline_lobby;
}

/* Whether this build was asked to talk to a server at all. The one predicate
 * that answers before anything has connected, which is what a caller deciding
 * between the engine's own behaviour and the server's needs -- the vanilla port
 * boots through here too and must keep every one of its own answers. */
int platrevamp_session_configured(void)
{
    return session_configured();
}

/* Whether the overworld may start a wild encounter on its own.
 *
 * In a session it may not: the server owns whether and when a wild encounter
 * happens, so the field's per-step random roll is cut and a battle begins only
 * when the server sends one. The engine's Field_CheckWildEncounter consults
 * this (a mod patch), so with local encounters off the RNG roll is never even
 * reached -- and that one gate is the whole door, because grass, caves, water,
 * the radar, a swarm and the Marsh all arrive through the same call.
 *
 * With no session there is nobody else to ask. Offline play is the cartridge's
 * own game, and grass that never rustles is not it, so the roll is the
 * engine's again. Everything downstream of it already works without a server:
 * the fight is computed and presented in this process either way.
 *
 * PLATREVAMP_LOCAL_ENCOUNTERS overrides in both directions, which is the seam for
 * comparing the two behaviours on one boot. It is not a mode the client runs
 * in, and it is a development build's: forced on during a session it hands the
 * engine's own roll back (Field_CheckWildEncounter), and a monster caught out
 * of that fight is granted by the container reconcile like any other
 * (platrevamp_encounter.c), so a shipped build that honoured it would let a
 * player mint encounters the server never rolled. */
int platrevamp_local_encounters_enabled(void)
{
    const char *s = platrevamp_dev_env("PLATREVAMP_LOCAL_ENCOUNTERS");

    if (s != NULL && s[0] != '\0')
        return s[0] != '0';

    return !session_configured();
}

/* The server has moved this session into a battle. The window does not
 * present the fight yet (the scene still needs a local emit to pace it),
 * so a step sent now is a walk the server will not take. */
static int session_in_battle(void)
{
    if (g_client == NULL || !g_started)
        return 0;
    return platrevamp_client_battle_state(g_client) != PLATREVAMP_BATTLE_NONE;
}

/* A script owns the avatar. A step now is a leak the server snaps back. */
static int session_in_dialog(void)
{
    if (g_client == NULL || !g_started)
        return 0;
    return platrevamp_client_in_dialog(g_client);
}

/* Local warps, field-task scripts and on-frame cutscenes are the engine's,
 * session or no session. They were the server's until 2026-08-20, and the
 * reversal is the whole point of the local-script switch: a cutscene is 1,124
 * files of bytecode this binary already carries and a VM that already runs it,
 * against a hand-ported corpus that had to grow a primitive for every command
 * and re-learn every engine rule about movement types, spawn rows and task
 * state one bug at a time. The scene plays here; what it wrote is reported
 * (platrevamp_script.c) and the server keeps the record.
 *
 * PLATREVAMP_LOCAL_WARPS / PLATREVAMP_LOCAL_SCRIPTS still override either way, so
 * the old arrangement is one variable away for a comparison.
 *
 * What is still not local, and must not be turned on with these: a trainer
 * that starts a battle. The party is the server's and a local fight would
 * open the engine's battle over a party this save does not hold, so the
 * sight check keeps its own predicate below. */
int platrevamp_local_warps_enabled(void)
{
    const char *s = platrevamp_dev_env("PLATREVAMP_LOCAL_WARPS");
    if (s != NULL && s[0] != '\0')
        return s[0] != '0';
    return 1;
}

int platrevamp_local_field_scripts_enabled(void)
{
    const char *s = platrevamp_dev_env("PLATREVAMP_LOCAL_SCRIPTS");
    if (s != NULL && s[0] != '\0')
        return s[0] != '0';
    return 1;
}

/* Whether a trainer who sees the player may start a fight without the server.
 * ON, and it has been since the party seat became faithful.
 *
 * The comment that used to sit here said the opposite and outlived its
 * function by long enough to cost a session a wrong answer on 2026-08-30:
 * somebody read it, did not read the body under it, and wrote down that
 * trainer battles were blocked on a missing route. They are not. The old
 * refusal was real — the engine would have fought with a party the save did
 * not hold — and the save party is the server's record now. The outcome and
 * the prize money report over the local-play block, and the server's own
 * trainer sight stands down per session, so a trainer is fought once rather
 * than twice: the visible engine one, and then a hidden turn-engine one driven
 * blind from the overworld, which is what a playtest used to get. */
int platrevamp_local_trainer_battles_enabled(void)
{
    const char *s = platrevamp_dev_env("PLATREVAMP_LOCAL_TRAINERS");
    if (s != NULL && s[0] != '\0')
        return s[0] != '0';
    return 1;
}

/* The Underground's own scripts are comm scripts: the map's on-frame table
 * reaches ScrCmd_SetCommPlayerDir on its first frame, and every one of that
 * family dereferences the CommPlayerManager the DS comm boot allocates. This
 * client goes down there without that boot for now
 * (mmo/mods/platrevamp/src/platrevamp_underground.c), so the cavern's scripts are
 * refused for as long as we are in it -- an honest nothing, rather than a
 * segfault on the frame we land. */
static int script_would_be_underground(void)
{
    FieldSystem *fs = pc_lab_field_system();

    /* Asked of the MAP, not of the descent. A session that ended underground is
     * put back there by the server the moment it joins, and that arrival is a
     * seat rather than a trip -- so the cavern's on-frame script reached
     * ScrCmd_SetCommPlayerDir before anything of the Underground's was up, and
     * the first frame after the map loaded was a segfault. */
    if (fs != NULL && fs->location != NULL
        && (int)fs->location->mapHeaderID == MAP_HEADER_UNDERGROUND)
        return 1;
    return platrevamp_underground_active();
}

int platrevamp_allow_local_warp(int header)
{
    if (platrevamp_local_warps_enabled()) {
        printf("platrevamp: local warp to header %d\n", header);
        /* The server is answering the step onto this tile at the same time;
         * from here until the landing, its answer is this warp, not another. */
        g_engine_warp_header = header;
        g_engine_warp_frames = LOCAL_LANDING_FRAMES;
        return 1;
    }
    printf("platrevamp: refused local warp to header %d\n", header);
    return 0;
}

/* A local scene may move the player without the step hook hearing it; the
 * settle after any local script reports where it left us (see
 * report_scene_position below). */
static int g_scene_ran;

/* The other half of the same settle: a local scene may also FIGHT, and the
 * party it left behind is the server's to record. Kept apart from g_scene_ran
 * because the two errands are discharged in different places — a scene that
 * ended on a local warp has already had its position carried by the arrival
 * report, and clearing one flag for both is what threw a rival battle's
 * level-up away. */
static int g_scene_fought;

/*
 * A SCENE IS ONE WRITE. WHY LOGGING OUT OF ONE USED TO STRAND A CHARACTER.
 *
 * A cartridge cannot save during a cutscene, so turning the machine off in the
 * middle of one costs the scene and nothing else: the last save is from before
 * it, and it plays again. A session has no save button, the server is being
 * told what the VM writes every half second, so half a scene became the record
 * instead. The flag that says the scene played was already stored while the
 * scene that sets it had not yet moved the npc, opened the path or handed over
 * the monster, and a character that came back to that could not make the scene
 * happen again: it was over as far as the story was concerned, and it had not
 * happened. Force-closing the game and leaving by the menu both did it.
 *
 * So the writes are held. From the frame a local script starts until the first
 * frame the field is at rest again, the four record ops (the ledger in
 * client.c) are collected rather than sent, and they leave together at the end.
 * A session that ends in between sends none of them, which puts the cartridge's
 * bargain back: either the whole scene is the record, or none of it is and the
 * scene plays again.
 *
 * WHERE THE PLAYER STANDS needs nothing added, and that is why this works at
 * all: a scene walks the avatar with ApplyMovement, which the step hook does
 * not report, and both position reports below are gated on the field being
 * settled, which it never is inside a scene. Position already committed at the
 * end of a scene and nowhere else. The ledger makes everything else agree.
 *
 * WHAT IS DELIBERATELY NOT HELD. A battle's outcome and the party sweep behind
 * it are already sent only from a settled field (platrevamp_encounter.c), so a
 * scene that fights carries its fight the way it carries its tile. Chat, steps
 * and keepalives are not records of this character at all.
 */
/* "The field is at rest", defined once further down and wanted up here by the
 * ledger. One definition of settled in the build, which is the whole point of
 * it being a function. */
static int field_settled(FieldSystem *fs);

/* WHERE A ROLLED-BACK SCENE PUTS THE PLAYER, and why it is not where they are
 * standing when it starts.
 *
 * A step is reported the moment it begins, from the tile it is leaving, so by
 * the time the tile it lands on fires a coord event the server already holds
 * that tile. Roll a scene back and the player comes round standing ON its
 * trigger, and a coord event fires on the step onto a tile and not on being
 * there: they walk away and the event never happens at all. The scene was
 * unplayed and unplayable, which is skipping the story rather than repeating
 * it (owner, 2026-09-15).
 *
 * So the restore point is the tile the last step LEFT, and the server is put
 * back on it for as long as the scene is held. Stepping forward from there
 * crosses the trigger again. The map is checked because the last step may have
 * been on the other side of a door: a scene that starts on arrival needs no
 * step back, since the arrival script runs again when the map loads.
 */
static struct {
    int valid;
    int header;
    int x, z, dir;
} g_step_from;

static int g_scene_hold;        /* the ledger is open for a scene */
/* The link died while this scene was playing, so what it had written is already
 * gone from the server's side and the scene is now running against a record
 * that does not know about it. Everything it writes from here is dropped too,
 * and the re-seat that undoes it waits for the scene to finish rather than
 * pulling the block out from under a running script. */
static int g_scene_void;
static int g_scene_hold_busy;   /* the field has been unsettled since it opened */
static int g_scene_hold_rest;   /* settled frames since it opened, before that */
static int g_scene_hold_frames; /* how long it has been open, for the one line */

/* The script gate runs before the engine has built the script's field task, so
 * the frame a scene is armed on can still look settled. Wait a few frames for
 * the field to go busy before believing a settled one: a script that never
 * started then closes the ledger here instead of leaving it open. */
#define SCENE_HOLD_GRACE 8
/* A ledger open this long is worth a line in the log. Nothing is wrong at this
 * point: a shop menu or a battle inside a scene holds for as long as the player
 * takes over it, and that is the ledger working. The line is here so that a
 * scene which has genuinely wedged can be told apart from one that is only
 * slow, without a second build. */
#define SCENE_HOLD_LOUD  900

/* Put the server back on the tile the step before this scene left, so a scene
 * that never commits is one the player can walk into again. Sent on the warp
 * report's own op, which is what says "I am here now" without asking for a map;
 * the scene's own end report corrects it to wherever the scene finished, and a
 * scene that never finishes leaves this standing, which is the point.
 *
 * Nothing is sent when there is nothing to step back to, and the server refuses
 * a tile that is not a real place, so the worst case is the behaviour before
 * this existed. */
static void scene_entry_report(void)
{
    FieldSystem *fs = pc_lab_field_system();
    int header;

    if (g_client == NULL || !g_seated || fs == NULL || fs->location == NULL
        || fs->playerAvatar == NULL)
        return;
    header = (int)fs->location->mapHeaderID;
    if (!g_step_from.valid || g_step_from.header != header)
        return;
    if (PlayerAvatar_GetXPos(fs->playerAvatar) == g_step_from.x
        && PlayerAvatar_GetZPos(fs->playerAvatar) == g_step_from.z)
        return; /* the scene did not start on a step; nowhere to go back to */
    if (platrevamp_client_send_script_warp(g_client, header, g_step_from.x,
                                        g_step_from.z, g_step_from.dir) == 0)
        printf("platrevamp: a scene starts here; the server is held one step back"
               " at (%d,%d) until it commits\n", g_step_from.x, g_step_from.z);
}

/* `from_the_ground` is the scene that a coord event or the on-frame table
 * started, the only kind whose trigger the player has to walk over again. A
 * scene an npc or a sign started is re-entered by pressing A, which needs no
 * step back and would otherwise shuffle the player a tile in front of everyone
 * else on the map every time they read a sign. */
static void scene_hold_arm(int from_the_ground)
{
    /* Nothing to hold for an offline game: its record is a save file written
     * on the player's own say-so, and the engine's start menu is already out of
     * reach inside a script, which is the cartridge's own version of this. */
    if (g_client == NULL || !session_configured() || g_scene_hold)
        return;
    if (from_the_ground)
        scene_entry_report();
    g_scene_hold = 1;
    g_scene_void = 0;
    g_scene_hold_busy = 0;
    g_scene_hold_rest = 0;
    g_scene_hold_frames = 0;
    platrevamp_client_hold_records(g_client, 1);
}

/* A session starting over: whatever a scene was holding belonged to the session
 * that is gone. */
static void scene_hold_reset(void)
{
    g_scene_hold = 0;
    g_scene_void = 0;
    g_scene_hold_busy = 0;
    g_scene_hold_rest = 0;
    g_scene_hold_frames = 0;
    if (g_client != NULL)
        platrevamp_client_drop_records(g_client);
}

/* One frame of the ledger, `settled` being this frame's answer to "the field is
 * at rest". Everything the scene wrote goes out the first time it is.
 *
 * Returns 1 on the frame it closes a scene the session did not survive, so the
 * caller can drop that scene's other errands with it. */
static int scene_hold_tick(FieldSystem *fs, int settled)
{
    if (!g_scene_hold || g_client == NULL)
        return 0;
    g_scene_hold_frames++;
    if (!settled) {
        g_scene_hold_busy = 1;
        if (g_scene_hold_frames == SCENE_HOLD_LOUD)
            printf("platrevamp: a scene has been holding its writes for %d frames,"
                   " %d record(s) waiting\n", g_scene_hold_frames,
                   platrevamp_client_held_records(g_client));
        return 0;
    }
    if (!g_scene_hold_busy && ++g_scene_hold_rest < SCENE_HOLD_GRACE)
        return 0;

    g_scene_hold = 0;
    if (g_scene_void) {
        /* The link died partway through this one. The server lost the first
         * half when the session did, so sending the second half would record a
         * scene nobody played. It goes in the bin with the first, and the seat
         * waiting behind this (platrevamp_script.c) puts the block back to what
         * the server holds, so the scene plays again. */
        printf("platrevamp: the scene outlived its session, %d record(s) dropped"
               " and it will play again\n",
               platrevamp_client_held_records(g_client));
        g_scene_void = 0;
        platrevamp_client_drop_records(g_client);
        return 1;
    }
    /* Collected while the ledger is still open, so the scene's last writes
     * leave with the rest of it rather than half a second behind. */
    platrevamp_script_state_commit(fs, g_client);
    if (platrevamp_client_held_records(g_client) > 0)
        printf("platrevamp: the scene is over, %d record(s) go out together\n",
               platrevamp_client_held_records(g_client));
    platrevamp_client_hold_records(g_client, 0);
    return 0;
}

/* There is a scene on the field right now: the ledger is open and the field has
 * not come back to rest. Exactly the condition scene_hold_tick releases on, so
 * this is true for precisely as long as the ledger holds and false the frame it
 * lets go.
 *
 * IT USED TO ASK FOR A RUNNING FIELD MAP AS WELL, and that was wrong in the one
 * place it mattered. A scene that opens a battle or an application takes the
 * field map down for as long as it runs; the ledger went on holding, correctly,
 * while this went quiet, so the window offered Exit in the middle of a scene it
 * was supposed to be standing in front of. Measured from the owner's Windows
 * log, 2026-09-15: `local script 2` held its writes for 900 frames with the
 * field map down the whole time, and the window closed inside it. The extra
 * question was there to stop the greying outliving its scene; a dead link is
 * already covered by the IN_GAME test below, and a session starting over by
 * scene_hold_reset, so it was buying nothing and costing this. */
static int scene_on_screen(void)
{
    FieldSystem *fs = pc_lab_field_system();

    return g_scene_hold && fs != NULL && !field_settled(fs);
}

/* The link died while this scene was playing and it is still playing. Two
 * callers, and they want it for the same reason: the rest of the scene is
 * dropped rather than sent (scene_hold_tick), and the re-seat that undoes it
 * waits for the script to finish rather than emptying the block underneath one
 * (platrevamp_script.c). */
int platrevamp_scene_orphaned(void)
{
    return g_scene_void && scene_on_screen();
}

/* Whether the window should stand down the rows that end a session. Leaving
 * during a scene is safe, the scene simply plays again, but it is not what the
 * player meant to do, and a cartridge's start menu is not reachable from inside
 * a cutscene either.
 *
 * Only while there is a session to lose the scene from. A link that has already
 * gone has nothing left to protect, and an Exit greyed out over a dead session
 * would be the one case where this could strand somebody rather than save them
 * something. */
int platrevamp_scene_in_progress(void)
{
    return scene_on_screen() && g_client != NULL
        && platrevamp_client_status(g_client) == PLATREVAMP_IN_GAME;
}

/* The link is gone, and with it everything this scene had written: the report
 * never left, and on the far side the character is still standing where the
 * scene started. If the scene is STILL PLAYING, that leaves the engine running
 * a script against a record that has never heard of it, so the ledger stays
 * open across the break and the rest of the scene goes the same way as the
 * first half. Idempotent, because the rejoin calls it again to put the hold
 * back: `platrevamp_client_start` empties the ledger with the rest of the session
 * blocks on its way through. */
static void scene_hold_orphan(void)
{
    if (!g_scene_hold)
        return;
    if (!scene_on_screen()) {
        scene_hold_reset();
        return;
    }
    if (!g_scene_void) {
        g_scene_void = 1;
        printf("platrevamp: the link died inside a scene, so what it wrote is"
               " dropped and the scene will play again\n");
    }
    if (g_client != NULL) {
        platrevamp_client_drop_records(g_client);
        platrevamp_client_hold_records(g_client, 1);
    }
}

static int on_ported_map(const FieldSystem *fs)
{
    return fs != NULL && fs->location != NULL
        && fs->location->mapHeaderID >= PLATREVAMP_PORTED_HEADER_FIRST;
}

/* The same question for the engine's script commands, which have no field
 * system in hand (platrevamp_card.c's badge read). */
int platrevamp_on_ported_map(void)
{
    return on_ported_map(pc_lab_field_system());
}

/* WHO PLAYS A TRAINER ENCOUNTER. Nobody is blocked any more, and the reason
 * this hook exists at all is worth keeping.
 *
 * It used to answer "nobody in sight" on a ported map, because the scan sets
 * SCRIPT_ID(SINGLE_BATTLES, MAX_TRAINERS) and this port refused everything in
 * that range -- so the approach task was never made and the engine's own
 * ScriptManager_SetApproachingTrainer wrote into it anyway. That was the black
 * screen of 2026-08-31.
 *
 * The range resolves now: the porter widens `scripts_battles` so every carried
 * trainer has an entry, all of them pointing at the one body this game already
 * uses for its own 928 (porttrainers.widen_battle_scripts). So the whole scene
 * is the engine's again -- the exclamation mark, the walk, the encounter
 * music, the line out of the carried message tables, the fight from the
 * carried party, the defeated flag -- which is what a ported region's own
 * cartridge would have played, and it is the same path Sinnoh has always
 * taken.
 *
 * Kept as a hook rather than deleted with the patch: this is the seam the
 * question "who plays the encounter" is answered at, and it has changed sides
 * once already. */
int platrevamp_trainer_sight_blocked(FieldSystem *fieldSystem)
{
    (void)fieldSystem;
    return 0;
}

/* `object` is the map object the scene was started ON: an npc or a sign the
 * player pressed A against. NULL is a scene the GROUND started, a coord event
 * under the tile just stepped onto, and that is the only kind that can be
 * skipped by being rolled back onto its own trigger (see g_step_from). */
int platrevamp_allow_local_script(unsigned scriptID, void *object)
{
    if (script_would_be_underground()) {
        printf("platrevamp: refused underground script %u\n", scriptID);
        return 0;
    }
    if (platrevamp_local_field_scripts_enabled()) {
        /* 3000..6999 USED TO BE REFUSED HERE and are not any more. They are
         * the engine's own single- and double-battle ranges, where an object
         * keeps a trainer NUMBER rather than a script and the loader turns it
         * into an entry of `scripts_battles`. A carried trainer's number is
         * past this game's own 928, so the entry did not exist and the read
         * ran off the table -- which is what segfaulted on a beaten trainer.
         *
         * The porter widens that member now, every appended entry pointing at
         * the one body the first 928 already share, so the id resolves and the
         * engine plays its own encounter with the carried tables. */
        printf("platrevamp: local script %u\n", scriptID);
        g_scene_ran = 1;
        g_scene_fought = 1;
        /* Nothing this scene writes is the server's record until it ends. */
        scene_hold_arm(object == NULL);
        return 1;
    }
    printf("platrevamp: refused local script %u\n", scriptID);
    return 0;
}

/* A-press on a sign or npc. Coord events also refuse a local script;
 * those must not send this. */
static int platrevamp_remote_at(FieldSystem *fs, int x, int z, char *name, int cap);

/* Whether a miss is reported. An A press in the open field is frequent enough
 * that the line only earns its place while someone is asking why a plate did
 * not answer: PLATREVAMP_INTERACT_REPORT=1. */
static int interact_report(void)
{
    static int on = -1;

    if (on < 0) {
        const char *s = getenv("PLATREVAMP_INTERACT_REPORT");
        on = (s != NULL && s[0] != '\0' && s[0] != '0');
    }
    return on;
}

/* The tile the player faces, asked about before either half's script path sees
 * the A press: a remote player standing there is a person rather than a script,
 * and the menu they open is this client's own.
 *
 * It lives apart from platrevamp_on_field_interact because that one is only
 * reached on a session whose scripts are the server's. The engine runs its own
 * scenes now (0xCD says which half does), so the field's A press stopped
 * reaching us at all and a peer stopped being answerable -- which is not a
 * scripting question and must not be gated on one. Returns 1 when the menu is
 * up, and the caller stops there. */
int platrevamp_field_interact_peer(void)
{
    FieldSystem *fs;
    int px, pz, dir;
    char name[PLATREVAMP_ENTITY_NAME_MAX];

    if (g_client == NULL || !g_started)
        return 0;
    if (platrevamp_client_in_dialog(g_client))
        return 0;
    fs = pc_lab_field_system();
    if (fs == NULL || fs->playerAvatar == NULL
        || !FieldSystem_IsRunningFieldMap(fs)
        || fs->task != NULL || FieldSystem_HasChildProcess(fs))
        return 0;

    px = PlayerAvatar_GetXPos(fs->playerAvatar);
    pz = PlayerAvatar_GetZPos(fs->playerAvatar);
    dir = PlayerAvatar_GetFacingDir(fs->playerAvatar);
    if (!platrevamp_remote_at(fs, px + MapObject_GetDxFromDir(dir),
                           pz + MapObject_GetDzFromDir(dir),
                           name, (int)sizeof name)) {
        /* Whoever IS on that tile, named. A press that does nothing is either
         * a tile with nobody on it or a person the engine did not build, and
         * only this line tells the two apart. */
        if (interact_report()) {
            MapObject *self = PlayerAvatar_GetMapObject(fs->playerAvatar);
            const MapObjectManager *man =
                self != NULL ? MapObject_MapObjectManager(self) : NULL;
            MapObject *faced = man != NULL
                ? sub_0206326C(man, px + MapObject_GetDxFromDir(dir),
                               pz + MapObject_GetDzFromDir(dir), 0)
                : NULL;

            printf("platrevamp: A at (%d,%d) dir %d on header %d -- no player"
                   " on that tile; engine object %s", px, pz, dir,
                   fs->location != NULL ? (int)fs->location->mapHeaderID : -1,
                   faced != NULL ? "yes" : "no");
            if (faced != NULL)
                printf(", script %u, trainer type %u",
                       (unsigned)MapObject_GetScript(faced),
                       (unsigned)MapObject_GetTrainerType(faced));
            printf("\n");
            /* And what the map thinks it has. A ported map whose package is
             * not loaded still answers with a header id, because the engine's
             * own bounds check hands back Jubilife City -- so the counts here
             * are the difference between "the person is missing" and "this is
             * not the map you think it is". */
            printf("platrevamp:   the header names %u object event(s) and"
                   " %d sign(s)\n",
                   (unsigned)MapHeaderData_GetNumObjectEvents(fs),
                   MapHeaderData_GetNumBgEvents(fs));
        }
        return 0;
    }
    if (!platrevamp_player_try_open(fs, name)) {
        printf("platrevamp: A on \"%s\" and the player menu would not open\n",
               name);
        return 0;
    }
    printf("platrevamp: player menu on \"%s\"\n", name);
    return 1;
}

void platrevamp_on_field_interact(void)
{
    if (g_client == NULL || !g_started)
        return;
    if (platrevamp_field_interact_peer())
        return;
    if (platrevamp_client_in_dialog(g_client))
        return;
    /* The engine's own VM has the A press when it is running scripts; only a
     * server-scripted session sends the tile. */
    if (platrevamp_local_field_scripts_enabled())
        return;
    platrevamp_client_interact_tile(g_client);
}

/* An A press on a ported map's trainer, from inside the engine's own interact
 * path (patches/src/overlay005/field_control.c.patch), once it has worked out
 * who the player faces.
 *
 * Talking to a trainer is how a trainer house works and how half of Kanto's
 * routes are cleared, and until now it did nothing at all: the engine finds
 * the person, hands their script to the manager, and the gate above refuses
 * it, which is where the press ends. A session running its own field scripts
 * never sends the tile either -- platrevamp_on_field_interact returns for exactly
 * that reason -- so the server, which holds this trainer's table and their
 * party, never heard the press.
 *
 * So send it here, where the object in front of the player is already known
 * and the refusal is certain. Only the A press reaches this: a coord event
 * refuses the same script range and must not send a tile the player is not
 * standing in front of.
 *
 * Answers 1 when the press was ours, and the caller stops. */
/* A ported clerk's shelf, asked for.
 *
 * The port pairs the source cartridge's two mart commands with this game's own
 * two, because reading both bodies shows one routine -- but the LIST each one
 * would open is this cartridge's, and the bag and the money it would be paid
 * with are the server's. So on a ported map the mart command sends the tile
 * instead, and the server opens the shelf it knows that clerk sells
 * (InteractionService.openPortedMart). The screen comes up a moment later,
 * once the script has released the field -- platrevamp_shop_try_open will not
 * draw over a running task.
 *
 * Answers 1 when the ask went out, and the engine's own mart is skipped. On a
 * map of our own it answers 0 and nothing changes.
 */
int platrevamp_mart_ask(void)
{
    const FieldSystem *fs = pc_lab_field_system();

    if (g_client == NULL || !g_seated || !on_ported_map(fs))
        return 0;
    printf("platrevamp: a ported clerk on header %d -- the shelf is the"
           " server's\n", (int)fs->location->mapHeaderID);
    platrevamp_shop_mark_pending();
    platrevamp_client_interact_tile(g_client);
    return 1;
}

/* A static site's fight ended won, or with the Pokemon caught, on this
 * engine; the server is told before the RUN that closes its own instance. */
int platrevamp_static_won_send(void)
{
    if (g_client == NULL || !g_seated)
        return 0;
    return platrevamp_client_ug_talk_send(g_client, MMO_UG_TALK_STATIC_WON, 0,
                                       NULL, 0) == 0;
}

/* A static site's press, sent for platrevamp_static.c: the same tile the mart
 * command sends, with no shop marked pending. Answers whether it went. */
int platrevamp_static_press_send(void)
{
    if (g_client == NULL || !g_seated || platrevamp_client_in_dialog(g_client))
        return 0;
    platrevamp_client_interact_tile(g_client);
    return 1;
}

/* The engine's Strength push stays on this tile (walk-on-spot) and never
 * reaches PlayerAvatar_SetMovement, so the server would never hear it.
 * Report the same step a headless client sends when it walks into the rock. */
void platrevamp_maybe_strength_push(void *playerAvatar, int dir, int playerEvent)
{
    PlayerAvatar *av = playerAvatar;
    MapObject *self, *obj;
    const MapObjectManager *man;
    int x, z;

    if (av == NULL || dir < 0)
        return;
    if ((playerEvent & PLAYER_EVENT_USED_STRENGTH) == 0)
        return;
    if (g_client == NULL || !g_seated)
        return;
    self = PlayerAvatar_GetMapObject(av);
    if (self == NULL)
        return;
    man = MapObject_MapObjectManager(self);
    x = PlayerAvatar_GetXPos(av) + MapObject_GetDxFromDir(dir);
    z = PlayerAvatar_GetZPos(av) + MapObject_GetDzFromDir(dir);
    obj = sub_0206326C(man, x, z, 0);
    if (obj == NULL)
        return;
    if ((int)MapObject_GetGraphicsID(obj) != OBJ_EVENT_GFX_STRENGTH_BOULDER)
        return;
    printf("platrevamp: strength-push from (%d,%d) dir %d\n",
           PlayerAvatar_GetXPos(av), PlayerAvatar_GetZPos(av), dir);
    platrevamp_client_send_move(g_client, PlayerAvatar_GetXPos(av),
                             PlayerAvatar_GetZPos(av), dir, 0);
}

/* A ride that starts from the water is a field task with no script behind it,
 * and neither PlayerAvatar_SetMovement nor the end of a script ever fires for
 * one -- so the server keeps the tile the ride started on. There are two:
 * riding a waterfall DOWN (walking into the falls from above), and stepping
 * ashore, which dismounts. Riding one UP is a script (FIELD_MOVES 6) and
 * reports itself.
 *
 * On Victory Road's B1F the descent was a loop: fall, step, refused from a tile
 * the player had left, snapped back to the top, fall again. The dismount was
 * quieter and worse -- the server still had the player on the water, so it kept
 * telling the client it was surfing, and the avatar stood on the shore in the
 * surfing state it cannot walk out of.
 *
 * Marking the scene reports the landing on the next settled frame, which is the
 * same 0xCC every local scene ends with; on a ride the engine refused after all
 * the position has not moved and the report is a no-op. */
void platrevamp_maybe_water_ride(void *playerAvatar)
{
    PlayerAvatar *av = playerAvatar;

    if (av == NULL || g_client == NULL || !g_seated)
        return;
    if (PlayerAvatar_GetPlayerState(av) != PLAYER_AVATAR_SURFING)
        return;
    printf("platrevamp: a ride from (%d,%d) the step hook cannot see\n",
           PlayerAvatar_GetXPos(av), PlayerAvatar_GetZPos(av));
    g_scene_ran = 1;
}

/* Who takes an A press over the field, in the order the press is offered.
 *
 * A person standing in front of the player is this client's own menu whichever
 * half is running scripts: a person is not a script. Failing that, a session
 * whose scripts are the server's reports the press and the engine's own
 * interaction never runs. Failing that the engine's does run, and the only
 * thing this client adds to it is that a script staging a wild fight has to
 * cross first, because the fight is the server's even when the scene is not.
 *
 * 1 when the press was taken here and the engine should stop. */
int platrevamp_field_interact_taken(FieldSystem *fs)
{
    if (platrevamp_field_interact_peer()) {
        return 1;
    }

    /* Then your own Pokemon, and BEFORE the scripts of either half. It is on
     * a tile of the map like anything else and it has no script, so an engine
     * that reached its interaction first would find an object with nothing to
     * run and the press would end there -- which is what a follower did until
     * now. HeartGold runs a script (std_following_mon) on exactly this press;
     * ours is C on this side of it, and the difference stops there. */
    if (platrevamp_follow_talk_try(fs)) {
        return 1;
    }

    if (!platrevamp_local_field_scripts_enabled()) {
        platrevamp_on_field_interact();
        return 1;
    }

    platrevamp_static_press_try(fs);
    return 0;
}

/* A move the field made for the player rather than one they walked: a Strength
 * boulder going in, or a ride the step hook cannot see. Both are reported off
 * the same frame. */
void platrevamp_forced_move_taken(void *playerAvatar, int dir, int playerEvent)
{
    platrevamp_maybe_strength_push(playerAvatar, dir, playerEvent);
    platrevamp_maybe_water_ride(playerAvatar);
}

/* A warp walked into NORTHWARD. This game's own maps have none, a north
 * entrance is a door, so the engine's warp chain never asked about the tile,
 * and a visitor stood on HeartGold's station stairs, or its Pokemon Center
 * stairs, facing a wall.
 *
 * The chain asks twice and the two questions are not the same one. The first
 * pass only decides whether the player is walking the right way for the tile
 * they are on, and it answers for any map: that arm returns before
 * Field_MapConnection, which is not a query: it writes the save's entrance
 * location, so folding the map test in here would move that write on a map
 * with a north tile the client did not port. The second pass is the one that
 * takes the warp, and only a ported map may. */
int platrevamp_warp_north_tile(u8 tileBehavior)
{
    return TileBehavior_IsWarpEntranceNorth(tileBehavior) || TileBehavior_IsWarpNorth(tileBehavior);
}

int platrevamp_warp_north_taken(u8 tileBehavior)
{
    return platrevamp_warp_north_tile(tileBehavior) && platrevamp_on_ported_map();
}

int platrevamp_allow_on_frame_script(unsigned scriptID)
{
    static int logged;

    if (script_would_be_underground())
        return 0;
    if (platrevamp_local_field_scripts_enabled()) {
        printf("platrevamp: on-frame script %u\n", scriptID);
        g_scene_ran = 1;
        g_scene_fought = 1;
        scene_hold_arm(1);
        return 1;
    }
    /* The var that would retire this table entry never moves, so the
     * engine asks every frame. Name it once. */
    if (!logged) {
        printf("platrevamp: refused on-frame script %u\n", scriptID);
        logged = 1;
    }
    return 0;
}

/* A local script's GivePokemon succeeded (called from the ScrCmd patch). The
 * engine's party already holds the monster; the server's must too, or the
 * character it decides battles and wild encounters from stays empty — which is
 * exactly what the first full intro playtest hit: a starter granted at the
 * lake, and no grass encounter would ever roll because the server's party had
 * nothing alive in it. */
void platrevamp_script_grant_report(int species, int level, int hp,
                                 int container, int slot, u32 seed,
                                 u32 iv_bits, int shiny,
                                 const void *nick_charcodes)
{
    const char *why = NULL;
    uint8_t nick[2 * 12];
    size_t nick_bytes = 0;
    u16 dex;

    if (g_client == NULL || !session_configured()
        || !platrevamp_local_field_scripts_enabled())
        return;
    dex = mmo_id_species_to_server((u16)species, &why);
    if (dex == MMO_ID_NONE) {
        printf("platrevamp: script gave species %d lv %d but it has no wire id"
               " (%s) — the server was not told\n",
               species, level, why != NULL ? why : "untranslatable");
        return;
    }
    if (nick_charcodes != NULL) {
        mmo_charcode_result r = mmo_charcode_to_utf16le(
            (const mmo_charcode *)nick_charcodes, nick, sizeof nick);
        nick_bytes = r.written * 2;
    }
    printf("platrevamp: grant species %d lv %d -> %s slot %d — telling the"
           " server (dex %u%s)\n", species, level,
           container == PLATREVAMP_CONTAINER_PARTY ? "party" : "pc", slot, dex,
           nick_bytes ? ", named" : "");
    platrevamp_client_send_script_grant(g_client, (int)dex, level, hp,
                                     container, slot, seed, iv_bits, shiny,
                                     nick_bytes ? nick : NULL, nick_bytes);
}

void platrevamp_script_gave_pokemon(int species, int level)
{
    extern void platrevamp_pc_note_script_grant(FieldSystem *fs, u32 *seed,
                                             u32 *iv_bits, int *shiny);
    u32 seed, iv_bits;
    int shiny;

    /* Told to the box sync before it goes out, or the settle at the end of the
     * scene sweeps the party, finds a monster in no table of its own, and
     * grants the same starter a second time. It hands back the individual the
     * engine just built, so a gift is reported the way a capture is. */
    platrevamp_pc_note_script_grant(pc_lab_field_system(), &seed, &iv_bits,
                                 &shiny);
    platrevamp_script_grant_report(species, level, -1,
                                PLATREVAMP_CONTAINER_PARTY, -1, seed, iv_bits,
                                shiny, NULL);
}

/* A local script gave the player the running shoes. They live in PlayerData,
 * outside VarsFlags, so the shadow diff never sees them — and the play path
 * rolls a fresh save every join, so without a row in the server's record a
 * rejoin walked everywhere again. Reported as the synthetic flag the seat
 * knows to put back (client.h, MMO_SCRIPT_FLAG_RUNNING_SHOES). */
void platrevamp_running_shoes_given(void)
{
    mmo_script_flag row;

    if (g_client == NULL || !session_configured()
        || !platrevamp_local_field_scripts_enabled())
        return;
    row.id = MMO_SCRIPT_FLAG_RUNNING_SHOES;
    row.on = 1;
    if (platrevamp_client_send_script_state(g_client, &row, 1, NULL, 0,
                                         NULL, 0) == 0)
        printf("platrevamp: running shoes given — telling the server\n");
}

/* PlayerAvatar_SetMovement is the funnel every pad-driven action goes
 * through. FACE_* is the standing idle, called every frame — ignore it.
 * WALK_ON_SPOT_* is a turn or a wall bump: FaceDirection. A walk, run or
 * jump that leaves the tile is Movement. Scripted motion uses
 * LocalMapObj_SetAnimationCode directly and does not come through here. */
static int action_is_idle_face(int a)
{
    return a >= MOVEMENT_ACTION_FACE_NORTH && a <= MOVEMENT_ACTION_FACE_EAST;
}

static int action_is_on_spot(int a)
{
    if (a >= MOVEMENT_ACTION_WALK_ON_SPOT_SLOWER_NORTH
        && a <= MOVEMENT_ACTION_WALK_ON_SPOT_FASTER_EAST)
        return 1;
    if (a >= MOVEMENT_ACTION_JUMP_ON_SPOT_SLOW_NORTH
        && a <= MOVEMENT_ACTION_JUMP_ON_SPOT_FAST_EAST)
        return 1;
    return 0;
}

/* How many tiles one step action moves the avatar.
 *
 * Not a reading of the name: MovementAction_Init{Jump,...} takes a per-frame
 * distance and a frame count, and a tile is sixteen units, so the count is
 * (distance * frames) / 16 off the engine's own numbers --
 *
 *   JUMP_NEAR_*        2 units x  8 frames = 1 tile
 *   JUMP_FAR_*         2 units x 16 frames = 2 tiles   (a ledge)
 *   JUMP_DISTORTION_*  2 units x 24 frames = 3 tiles   (a distortion-world gap)
 *   JUMP_FARTHER_*     4 units x 12 frames = 3 tiles   (a ramp in top gear)
 *   JUMP_NEAR_SLOW_*   1 unit  x 16 frames = 1 tile    (a ramp in the lower one)
 *
 * Everything else a step -- every walk and run -- covers one. */
static int action_step_tiles(int a)
{
    if (a >= MOVEMENT_ACTION_JUMP_FAR_NORTH && a <= MOVEMENT_ACTION_JUMP_FAR_EAST)
        return 2;
    if (a >= MOVEMENT_ACTION_JUMP_DISTORTION_WORLD_NORTH
        && a <= MOVEMENT_ACTION_JUMP_DISTORTION_WORLD_EAST)
        return 3;
    if (a == MOVEMENT_ACTION_JUMP_FARTHER_WEST || a == MOVEMENT_ACTION_JUMP_FARTHER_EAST)
        return 3;
    return 1;
}

static int action_is_step(int a)
{
    if (action_is_idle_face(a) || action_is_on_spot(a))
        return 0;
    if (a >= MOVEMENT_ACTION_WALK_SLOWER_NORTH && a <= MOVEMENT_ACTION_WALK_FASTER_EAST)
        return 1;
    if (a >= MOVEMENT_ACTION_JUMP_NEAR_FAST_NORTH && a <= MOVEMENT_ACTION_JUMP_FAR_EAST)
        return 1;
    if (a >= MOVEMENT_ACTION_WALK_SLIGHTLY_FAST_NORTH && a <= MOVEMENT_ACTION_RUN_EAST)
        return 1;
    if (a >= MOVEMENT_ACTION_JUMP_NEAR_SLOW_WEST && a <= MOVEMENT_ACTION_JUMP_FARTHER_EAST)
        return 1;
    if (a >= MOVEMENT_ACTION_WALK_EVER_SO_SLIGHTLY_FAST_NORTH
        && a <= MOVEMENT_ACTION_WALK_EVER_SO_SLIGHTLY_FAST_EAST)
        return 1;
    if (a >= MOVEMENT_ACTION_JUMP_DISTORTION_WORLD_NORTH
        && a <= MOVEMENT_ACTION_JUMP_DISTORTION_WORLD_EAST)
        return 1;
    if (a >= MOVEMENT_ACTION_105 && a <= MOVEMENT_ACTION_116)
        return 1;
    if (a >= MOVEMENT_ACTION_121 && a <= MOVEMENT_ACTION_132)
        return 1;
    return 0;
}

/* A door or warp-entrance bump stays on the tile (the engine treats it
 * as collision) but the server warps on the Movement packet, not a face.
 * Mirrors PlayerAvatar_WillWarp: warp-entrance underfoot in this
 * direction, or a door on the next tile. */
static int warp_bump(PlayerAvatar *av, int dir)
{
    MapObject *obj;
    FieldSystem *fs;
    u8 behavior;
    int x, z;

    if (av == NULL || dir == DIR_NONE)
        return 0;
    obj = PlayerAvatar_GetMapObject(av);
    if (obj == NULL)
        return 0;
    fs = MapObject_FieldSystem(obj);
    if (fs == NULL)
        return 0;

    x = PlayerAvatar_GetXPos(av);
    z = PlayerAvatar_GetZPos(av);
    behavior = TerrainCollisionManager_GetTileBehavior(fs, x, z);
    /* Entrance and arrow/stair warps both fire while standing here.
     * The next tile is often a wall, so this is an on-spot bump. */
    switch (dir) {
    case DIR_NORTH:
        if (TileBehavior_IsWarpEntranceNorth(behavior)
            || TileBehavior_IsWarpNorth(behavior))
            return 1;
        break;
    case DIR_SOUTH:
        if (TileBehavior_IsWarpEntranceSouth(behavior)
            || TileBehavior_IsWarpSouth(behavior))
            return 1;
        break;
    case DIR_WEST:
        if (TileBehavior_IsWarpEntranceWest(behavior)
            || TileBehavior_IsWarpWest(behavior)
            || TileBehavior_IsWarpStairsWest(behavior))
            return 1;
        break;
    case DIR_EAST:
        if (TileBehavior_IsWarpEntranceEast(behavior)
            || TileBehavior_IsWarpEast(behavior)
            || TileBehavior_IsWarpStairsEast(behavior))
            return 1;
        break;
    default:
        break;
    }

    x += MapObject_GetDxFromDir(dir);
    z += MapObject_GetDzFromDir(dir);
    behavior = TerrainCollisionManager_GetTileBehavior(fs, x, z);
    return TileBehavior_IsDoor(behavior) == TRUE;
}

/* A body that is not a player's sheet has no run cycle (a person's is four
 * walks): keep the run speed, use walk frames. The player's own two and a
 * composed look -- a hero sheet laid out like the player's, with its run
 * -- keep the run. */
int platrevamp_remap_movement(void *playerAvatar, int movementAction)
{
    PlayerAvatar *av = playerAvatar;
    MapObject *obj;
    int gfx;

    if (av == NULL)
        return movementAction;
    obj = PlayerAvatar_GetMapObject(av);
    if (obj == NULL)
        return movementAction;
    gfx = (int)MapObject_GetGraphicsID(obj);
    if (gfx == MMO_APPEAR_GFX_PLAYER_M || gfx == MMO_APPEAR_GFX_PLAYER_F
        || mmo_appearance_look_of_gfx(gfx) >= 0)
        return movementAction;
    if (movementAction >= MOVEMENT_ACTION_RUN_NORTH
        && movementAction <= MOVEMENT_ACTION_RUN_EAST)
        return (int)MOVEMENT_ACTION_WALK_FAST_NORTH
            + (movementAction - (int)MOVEMENT_ACTION_RUN_NORTH);
    return movementAction;
}

/* Why a step was refused, when "there is a wall there" is not the answer.
 *
 * The engine refuses a step by committing WALK_ON_SPOT_SLOW_* -- the branch
 * in PlayerAvatar_SetMovement_NormalOverworld that plays the wall sound --
 * and nothing above it ever hears about the step, so a refusal the geometry
 * does not explain is invisible from both ends of the wire. On 2026-09-11 a
 * player came out of a wild battle onto Route 201, took the server's
 * correction onto (145,844), and from there was refused in all four
 * directions for forty seconds before closing the game; the log held the
 * bumps and not one word about what was stopping them. There is no wall
 * there: that tile and all four of its neighbours carry the same terrain
 * attribute, 0x0002, flat open grass with the collision bit clear.
 *
 * All three of the engine's silent reasons are readable from here:
 *
 *   - the height the avatar believes it is at. A tile is refused when its
 *     ground is 20 units off the avatar's own y (GetVerticalDirection), and
 *     a correction is a teleport that keeps the height it stood at -- land
 *     on a floor that is not yours and every neighbour is a cliff.
 *   - land data that is not resident. An unloaded tile answers behaviour
 *     0xff, and 0xff blocks (sub_02064004), so a wedged streamer walls a
 *     player in on ground that is drawn and walkable.
 *   - another map object on the tile: a peer, an npc, a follower.
 *   - a dynamic map feature answering for the tile. WillPlayerCollide asks
 *     DynamicMapFeatures_CheckCollision before it reads the terrain at all,
 *     and its answer wins, so one left behind by a map that had them
 *     refuses tiles on a map that has none.
 *
 * The four are told apart by what the neighbour lines say: 0xff and source
 * 0 is land data, a ground far from the height we stand at is the height,
 * an object names itself, and a neighbour that looks entirely ordinary and
 * is still refused is the dynamic feature.
 *
 * Ordinary bumps stay silent -- the tile ahead carries the impassable bit
 * and the player can see the wall. A line goes out when a refusal has no
 * wall behind it, or when the tile has no way off it at all, and then only
 * once until the answer changes. */
static void report_blocked_step(PlayerAvatar *av, int dir, int always)
{
    static int last_x = -1, last_z = -1, last_refused = -1;
    const MapObjectManager *man;
    MapObject *obj;
    FieldSystem *fs;
    VecFx32 pos;
    int x, z, d, surfing, refused = 0, explained = 0;

    obj = av != NULL ? PlayerAvatar_GetMapObject(av) : NULL;
    fs = obj != NULL ? MapObject_FieldSystem(obj) : NULL;
    if (fs == NULL)
        return;

    x = PlayerAvatar_GetXPos(av);
    z = PlayerAvatar_GetZPos(av);

    surfing = PlayerAvatar_GetPlayerState(av) == PLAYER_AVATAR_SURFING;
    for (d = DIR_NORTH; d <= DIR_EAST; d++) {
        int tx = x + MapObject_GetDxFromDir(d);
        int tz = z + MapObject_GetDzFromDir(d);
        u32 c = PlayerAvatar_CheckCollision(av, obj, d);

        /* A ledge and a distortion gap are steps, not refusals, and the
         * water under a surfer is the surface they are on. */
        if (c & (PLAYER_COLLISION_JUMP | PLAYER_COLLISION_JUMP_TWICE))
            continue;
        if (surfing && (c & ~(u32)PLAYER_COLLISION_WATER) == 0)
            continue;
        if (c == PLAYER_COLLISION_NONE)
            continue;

        refused |= 1 << d;
        /* Refused for something the player can see: a wall, a shoreline, or
         * a door the server is about to take them through. */
        if (TerrainCollisionManager_CheckCollision(fs, tx, tz) == TRUE
            || (c & (PLAYER_COLLISION_WATER | PLAYER_COLLISION_WARP)))
            explained |= 1 << d;
    }

    /* Every refusal has something behind it the player can see, and there is
     * a way off the tile: this is the game working. */
    if (!always && refused == explained && refused != 0x0f)
        return;
    if (!always && x == last_x && z == last_z && refused == last_refused)
        return;
    last_x = x;
    last_z = z;
    last_refused = refused;

    man = MapObject_MapObjectManager(obj);
    MapObject_GetPosPtr(obj, &pos);
    printf("platrevamp: refused on header %d at (%d,%d) dir %d: refused %x, of"
           " which %x is in plain sight; standing at height %d (elevation"
           " %d)\n",
           fs->location != NULL ? (int)fs->location->mapHeaderID : -1,
           x, z, dir, refused, explained, (int)(pos.y / FX32_ONE),
           MapObject_GetY(obj));
    for (d = DIR_NORTH; d <= DIR_EAST; d++) {
        int tx = x + MapObject_GetDxFromDir(d);
        int tz = z + MapObject_GetDzFromDir(d);
        MapObject *on = man != NULL ? sub_0206326C(man, tx, tz, 1) : NULL;
        u8 src = CALCULATED_HEIGHT_SOURCE_NONE;
        fx32 ground = TerrainCollisionManager_GetHeight(
            fs, pos.y, tx * MAP_OBJECT_TILE_SIZE + MAP_OBJECT_TILE_SIZE / 2,
            tz * MAP_OBJECT_TILE_SIZE + MAP_OBJECT_TILE_SIZE / 2, &src);

        printf("platrevamp:   dir %d (%d,%d) behaviour 0x%02x ground %d from %d%s\n",
               d, tx, tz, TerrainCollisionManager_GetTileBehavior(fs, tx, tz),
               (int)(ground / FX32_ONE), src,
               (on != NULL && on != obj) ? ", an object stands there" : "");
    }
    fflush(stdout);
}

void platrevamp_player_set_movement(void *playerAvatar, void *mapObj, int movementAction,
                                 int speed)
{
    PlayerAvatar *av = playerAvatar;
    FieldSystem *fs;
    int x, z, dir, running, tiles, below;

    (void)mapObj;
    (void)speed;
    if (av == NULL || action_is_idle_face(movementAction))
        return;

    /* Only the player this window belongs to. The patch hooks the engine's
     * PlayerAvatar_SetMovement, which every avatar goes through -- and a remote
     * player IS a PlayerAvatar here (apply_live_entities builds them with
     * PlayerAvatar_New). Without this the peer's walk was read as our own: the
     * client sent a MovementPacket from the PEER's tile in the PEER's
     * direction, the server refused a step from a tile we are not on and
     * snapped us back, so watching someone walk dragged your own avatar after
     * them. It stayed hidden while a step never reached an observer at all
     * (the 0xEA U8 tile), so the peer never animated one to be mistaken for. */
    fs = pc_lab_field_system();
    if (fs == NULL || av != fs->playerAvatar)
        return;

    /* HeartGold's follower does not watch the player: the player's own step
     * code hands it the action and the tile to step onto (sub_0205D4B4 ->
     * ov01_02205990). This is that hand-off, once the engine has committed
     * the action (mods/platrevamp/src/platrevamp_follow_move.c). */
    {
        extern void platrevamp_follow_player_moved(FieldSystem *fs, MapObject *player, int action);
        platrevamp_follow_player_moved(fs, (MapObject *)mapObj, movementAction);
    }

    /* PLATREVAMP_MOVE_REPORT=1: the action the engine committed and the state it
     * came from, once per change. The question this answers is "is the player
     * actually moving at the speed the state implies" -- a walk is 8 frames a
     * tile, a run 4, a third-gear bicycle 3 -- and it cannot be read off the
     * step lines, which say only that a tile was left. */
    {
        static int on = -1;
        static int last_action = -1;

        if (on < 0)
            on = platrevamp_dev_env("PLATREVAMP_MOVE_REPORT") != NULL;
        if (on && movementAction != last_action) {
            last_action = movementAction;
            printf("platrevamp: move action %d in state %d\n", movementAction,
                   PlayerAvatar_GetPlayerState(av));
            fflush(stdout);
        }
    }

    /* A fight the window is only holding: the server already has the
     * player in battle, so a step or face now would walk a tile the
     * overworld is not on. The engine still animates; the wire does not. */
    if (session_in_battle())
        return;
    if (session_in_dialog())
        return;

    /* Below ground the tiles are the cavern's own 480x480 grid, and the server
     * still holds the surface tile the descent left -- it is not told about the
     * trip, because the Underground is one player's own place. So a step
     * reported from down there is a step from a tile the server cannot agree
     * with: it answers with a correction onto the surface tile, the avatar is
     * snapped there inside the cavern map, which has no land at those
     * coordinates, and the next step reads the behaviour underfoot as tall
     * grass and asks for a grass effect the Underground never loaded the
     * billboard for. That is a segfault on the second step, every time.
     *
     * The player comes back up on the tile they left, which is the one the
     * server has held throughout, so nothing needs re-syncing on the way out.
     * The step still has to be counted below, for the cavern's dwell timer. */
    below = platrevamp_underground_active();

    dir = MovementAction_GetDirFromAction((enum MovementAction)movementAction);
    if (dir == DIR_NONE)
        return;

    x = PlayerAvatar_GetXPos(av);
    z = PlayerAvatar_GetZPos(av);

    if (action_is_on_spot(movementAction)) {
        /* A wall bump is a face. A door or warp-entrance bump is the
         * step the server warps on — sending a face would leave the
         * player stuck on this side of a door the server owns. */
        if (!platrevamp_local_warps_enabled() && warp_bump(av, dir)) {
            printf("platrevamp: warp-bump from (%d,%d) dir %d\n", x, z, dir);
            if (g_client != NULL && g_seated && !below)
                platrevamp_client_send_move(g_client, x, z, dir, 0);
            return;
        }
        printf("platrevamp: face dir %d at (%d,%d)\n", dir, x, z);
        /* A refusal the geometry does not explain, or a tile with no way off
         * it: say so once, with the three things only the engine knows. The
         * SLOW variant on this range is the wall bump; FASTER is a turn. */
        if (movementAction >= MOVEMENT_ACTION_WALK_ON_SPOT_SLOW_NORTH
            && movementAction <= MOVEMENT_ACTION_WALK_ON_SPOT_SLOW_EAST)
            report_blocked_step(av, dir,
                                getenv("PLATREVAMP_INTERACT_REPORT") != NULL);
        /* PLATREVAMP_INTERACT_REPORT=1: what the tile underfoot and the one
         * faced are, for a warp that did not fire (a stair the engine's
         * transition table does not know is one that reads as a wall). */
        if (getenv("PLATREVAMP_INTERACT_REPORT") != NULL) {
            MapObject *o = PlayerAvatar_GetMapObject(av);
            FieldSystem *fs = o != NULL ? MapObject_FieldSystem(o) : NULL;

            if (fs != NULL)
                printf("platrevamp: tile behaviour underfoot 0x%02x, ahead 0x%02x,"
                       " warp event underfoot %d\n",
                       TerrainCollisionManager_GetTileBehavior(fs, x, z),
                       TerrainCollisionManager_GetTileBehavior(
                           fs, x + MapObject_GetDxFromDir(dir),
                           z + MapObject_GetDzFromDir(dir)),
                       MapHeaderData_GetIndexOfWarpEventAtPos(fs, x, z));
        }
        if (g_client != NULL && g_seated && !below)
            platrevamp_client_send_face(g_client, dir);
        return;
    }

    if (!action_is_step(movementAction))
        return;

    running = (movementAction >= MOVEMENT_ACTION_RUN_NORTH
               && movementAction <= MOVEMENT_ACTION_RUN_EAST);
    tiles = action_step_tiles(movementAction);
    printf("platrevamp: step from (%d,%d) dir %d run=%d tiles=%d\n",
           x, z, dir, running, tiles);
    /* The tile this step is leaving, kept as the restore point for a scene the
     * tile ahead is about to start (see g_step_from). */
    {
        FieldSystem *sfs = pc_lab_field_system();

        if (sfs != NULL && sfs->location != NULL) {
            g_step_from.header = (int)sfs->location->mapHeaderID;
            g_step_from.x = x;
            g_step_from.z = z;
            g_step_from.dir = dir;
            g_step_from.valid = 1;
        }
    }
    /* The Underground counts dwell off the comm slot's step timer, and nothing
     * else down there knows a step started (platrevamp_underground.c). */
    platrevamp_underground_note_step(running);
    if (g_client != NULL && g_seated && !below)
        platrevamp_client_send_move_tiles(g_client, x, z, dir, running, tiles);
}

/* Kick off a session if PLATREVAMP_SESSION asks for one. Unset is the default: no
 * session starts and the per-frame pump is a no-op on the idle client, so the
 * game boots exactly as the vanilla port does.
 *
 * The session goes all the way to IN_GAME — login, the game-server handoff,
 * character select, JoinResponse and the world-state acks — one non-blocking
 * step per frame. Where it goes is not a question this asks: the client dials
 * the server this build was made for. PLATREVAMP_CHARACTER names the row and
 * skips the in-engine picker; empty / unset holds at the list so a person can
 * pick or create. */
/* Copy an environment string into a static buffer, or fall back to a default.
 * The caller reads the variable, so which kind of read a name gets is decided
 * beside the name; the client keeps the pointer for the session's lifetime, so
 * it cannot borrow the volatile getenv() return. */
static const char *env_or(const char *v, const char *fallback,
                          char *buf, size_t bufsz)
{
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
static mmo_shm g_status_page = MMO_SHM_INIT;

static void status_page_open(void)
{
    const char *chan = getenv("PC_VIEW");
    char name[128];
    struct platrevamp_status_shm *s;

    if (chan == NULL || chan[0] == '\0')
        return;
    snprintf(name, sizeof name, "%s%s", chan, PLATREVAMP_STATUS_SUFFIX);

    if (mmo_shm_create(&g_status_page, name, sizeof *s) != 0) {
        fprintf(stderr, "platrevamp: no status page '%s' (%s); the game still "
                        "runs, the shell just cannot say how it is doing\n",
                name, mmo_plat_error());
        return;
    }

    /* Zeroed first, then the magic LAST: a reader that finds the page mid-setup
     * sees no magic and waits, rather than reading a previous session's words
     * out of a page this one has not filled in yet. */
    s = (struct platrevamp_status_shm *)g_status_page.addr;
    memset(s, 0, sizeof *s);
    s->version = PLATREVAMP_STATUS_VERSION;
    s->writer = (uint32_t)mmo_plat_pid();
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
    static uint32_t last_flags = 0xFFFFFFFFu;
    static char last_reason[PLATREVAMP_STATUS_REASON];
    uint32_t st;
    const char *reason;

    if (g_status == NULL || g_client == NULL || !g_started)
        return;

    /* Not sticky, unlike the two flags above it: this one is where the player
     * is standing, and the window lays the screens out the other way round for
     * as long as it holds (see the flag's own comment). */
    if (platrevamp_underground_active())
        g_status_flags |= PLATREVAMP_STATUS_F_UNDERGROUND;
    else
        g_status_flags &= ~(uint32_t)PLATREVAMP_STATUS_F_UNDERGROUND;

    st = (uint32_t)platrevamp_client_status(g_client);
    if (st == PLATREVAMP_ST_AUTHED || st == PLATREVAMP_ST_REQUESTING_GAME ||
        st == PLATREVAMP_ST_JOINING_GAME || st == PLATREVAMP_ST_IN_GAME)
        g_status_flags |= PLATREVAMP_STATUS_F_WAS_LIVE;

    /* The message only means anything where it is shown: carrying the last
     * failure's words into a fresh CONNECTING would caption a working connect
     * with the reason the previous one broke. */
    reason = (st == PLATREVAMP_ST_FAILED || st == PLATREVAMP_ST_DISCONNECTED)
                 ? g_message : "";

    if (st == last_state && g_status_flags == last_flags
        && strncmp(reason, last_reason, sizeof last_reason) == 0)
        return;
    last_state = st;
    last_flags = g_status_flags;
    snprintf(last_reason, sizeof last_reason, "%s", reason);
    platrevamp_status_publish(g_status, st, g_status_flags, reason);
}

static void maybe_start_from_env(void)
{
    static char user[64];
    static char pass[64];
    static char character[64];

    if (!session_configured())
        return;

    /*
     * The account is whoever started this process, and NOBODY when nothing
     * did. Two clients on one machine hold two sessions by being started with
     * two names.
     *
     * NO PASSWORD IS NOT A MISSING SETTING. It is how a session asks for the
     * saved sign-in (token.h): the front door clears the box to say exactly
     * that, and the client reaches for the stored token only when nothing was
     * typed. Standing a dev "test" in for the empty string made every launch
     * from that door a password login carrying a password nobody typed -- the
     * token was minted, kept, never sent, and the player was told their name
     * or password was not accepted while the window above said they were
     * signed in.
     */
    platrevamp_config cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.user = env_or(getenv("PLATREVAMP_USER"), "", user, sizeof(user));
    cfg.pass = env_or(getenv("PLATREVAMP_PASS"), "", pass, sizeof(pass));
    cfg.mode = PLATREVAMP_MODE_GAME_JOIN;
    /* This binary carries the engine's script VM, so say so: the server will
     * not start the same cutscene from its own corpus. A build told to leave
     * scripts to the server (PLATREVAMP_LOCAL_SCRIPTS=0) declares the opposite,
     * and the two halves cannot disagree because this is the one predicate. */
    cfg.local_scripts = platrevamp_local_field_scripts_enabled();
    {
        const char *ch = getenv("PLATREVAMP_CHARACTER");

        if (ch != NULL && ch[0] != '\0') {
            cfg.select_name = env_or(getenv("PLATREVAMP_CHARACTER"), "",
                                     character, sizeof(character));
            cfg.select_how = PLATREVAMP_SELECT_NAME;
        } else {
            cfg.select_how = PLATREVAMP_SELECT_HOLD;
        }
    }

    if (platrevamp_client_start(g_client, &cfg) != 0) {
        printf("platrevamp: could not start a session\n");
    } else {
        /* Not where — the address is the build's, not this run's, and a log
         * a player can post is the last place to spell it out. */
        printf("platrevamp: connecting as %s\n", cfg.user);
    }
    /* The connect is under way (or already FAILED); either is a state worth
     * showing, so the HUD is live from here on. */
    platrevamp_script_state_reset();
    platrevamp_follow_reset();
    scene_hold_reset();
    g_started = 1;
    g_status_flags |= PLATREVAMP_STATUS_F_SESSION;
    status_page_open();
    status_page_publish();
    platrevamp_hud_open();
}

/* The rejoin campaign's whole memory. `character` is captured while the world
 * is live; the rest belongs to the session-over block in platrevamp_mod_frame.
 * gave_up latches: one campaign per broken link, and a campaign that failed
 * hands the ending to the platform (the Android park, the desktop exit) rather
 * than dialing forever against a server that answered and said no. */
enum {
    REJOIN_FIRST_WAIT_S = 2,   /* the radio is usually mid-roam; let it land */
    REJOIN_RETRY_S      = 5,
    REJOIN_GIVE_UP_S    = 180, /* the measured outages were under a minute */
};

static struct {
    int  active;
    int  gave_up;
    int  tries;
    long lost_s;          /* when the link died */
    long next_s;          /* when the next attempt is due */
    char character[33];   /* platrevamp_world_state.name, same bound */
    int  in_world;        /* the live session was in the world, not the lobby */
    int  to_lobby;        /* this campaign brings the character lobby back */
} g_rejoin;

/* The campaign landed: back in the world, or back in the character lobby the
 * link broke under. */
static void rejoin_landed(const char *where)
{
    extern void platrevamp_mixer_apply(void); /* platrevamp_mixer.c */

    fprintf(stderr, "platrevamp: rejoined %s after %d attempt(s), %ld s offline\n",
            where, g_rejoin.tries, (long)(mmo_plat_seconds() - g_rejoin.lost_s));
    g_rejoin.active = 0;
    g_rejoin.tries = 0;
    g_rejoin.lost_s = 0;
    g_status_flags &= ~(uint32_t)PLATREVAMP_STATUS_F_REJOIN;
    /* The hush held every player at zero; the reseat's map reload restarts
     * the BGM, this puts the levels back. */
    platrevamp_mixer_apply();
}

/* One attempt: the same start maybe_start_from_env performs, on the same
 * client object -- adopt_config wipes every session block and keeps the PC
 * allocation, its own comments calling this a restart -- with the one
 * difference that the character is picked back by NAME, so the lobby never
 * appears over a field mid-rejoin. The saved sign-in flow is unchanged: an
 * empty PLATREVAMP_PASS is how the client reaches for the stored token. */
static void rejoin_attempt(void)
{
    static char user[64];
    static char pass[64];
    platrevamp_config cfg;

    memset(&cfg, 0, sizeof cfg);
    cfg.user = env_or(getenv("PLATREVAMP_USER"), "", user, sizeof user);
    cfg.pass = env_or(getenv("PLATREVAMP_PASS"), "", pass, sizeof pass);
    cfg.mode = PLATREVAMP_MODE_GAME_JOIN;
    cfg.local_scripts = platrevamp_local_field_scripts_enabled();
    if (g_rejoin.to_lobby) {
        /* The link broke in the character lobby, before anybody was picked:
         * the lobby comes back. Picking the first character instead walked a
         * player into a world they had not chosen, and on an account with no
         * character yet it failed every attempt for the whole campaign. */
        cfg.select_how = PLATREVAMP_SELECT_HOLD;
    } else if (g_rejoin.character[0] != '\0') {
        cfg.select_name = g_rejoin.character;
        cfg.select_how = PLATREVAMP_SELECT_NAME;
    } else {
        cfg.select_how = PLATREVAMP_SELECT_FIRST;
    }

    /* The stores rewind to their baselines the way a fresh session's do; the
     * seat that arrives on success re-seeds both, over an engine save that
     * already agrees with it. */
    platrevamp_script_state_reset();
    platrevamp_follow_reset();

    g_rejoin.tries++;
    if (platrevamp_client_start(g_client, &cfg) != 0)
        fprintf(stderr, "platrevamp: rejoin attempt %d did not connect\n",
                g_rejoin.tries);
    else
        fprintf(stderr, "platrevamp: rejoin attempt %d\n", g_rejoin.tries);
    /* After the start, not before it: adopt_config empties the ledger with the
     * rest of the session's blocks, so a scene still playing needs its hold put
     * back on the far side of that. */
    scene_hold_orphan();
}

/* How long a parting report may take to leave. A frame is 16 ms and the report
 * is one small packet, so this is the socket being wedged rather than the
 * report being large -- and a quarter of a second is under the notice the
 * window is already showing. */
#define LEAVE_FLUSH_MS 250

/* The last thing the server hears from this session: whatever the last seconds
 * wrote, then the hang-up.
 *
 * Both halves are needed and neither is obvious. The report itself is paced and
 * holds blocks back a few seconds at a time (platrevamp_script.c), so the ordinary
 * tick is guaranteed to be owed something at any given frame; and the send only
 * queues, while platrevamp_client_disconnect frees the queue -- so a report framed
 * here and not flushed is a report thrown away with the socket. */
static void report_and_hang_up(void)
{
    if (g_client == NULL)
        return;
    if (g_scene_hold) {
        /* Leaving from inside a scene. Half a scene is not a record anybody
         * can play on, so what it wrote goes no further and the scene plays
         * again next time, which is what a cartridge does. */
        printf("platrevamp: leaving mid-scene, its %d held write(s) are dropped"
               " and the scene will play again\n",
               platrevamp_client_held_records(g_client));
        scene_hold_reset();
    } else {
        platrevamp_script_state_flush(pc_lab_field_system(), g_client);
    }
    platrevamp_client_flush(g_client, LEAVE_FLUSH_MS);
    platrevamp_client_disconnect(g_client);
}

/* Whether the state this session is holding is still the state the server
 * should keep. It is, for every deliberate leave but one: a landed import has
 * already replaced the server's copy of this character out of the save file,
 * and a parting report of the session it replaced would put the old blocks
 * back over the new ones (OfflineImportService replaces them wholesale). */
enum { LEAVE_SUPERSEDED = 0, LEAVE_REPORT = 1 };

/* The session ends here, on purpose, with the process. Continue Offline and a
 * landed save both leave this way: the launcher is what runs next, and it reads
 * what the session left on disk. The card is hung up before the exit so it does
 * not outlive the session that put it there. */
static void leave_session(const char *why, int report)
{
    printf("platrevamp: %s\n", why);
    if (report)
        report_and_hang_up();
    else if (g_client != NULL)
        platrevamp_client_disconnect(g_client);
    platrevamp_presence_shutdown();
    fflush(NULL);
    exit(0);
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

/* Attach the window's typing page if it is already up. Retry each frame:
 * play.sh starts the game before the window, so the page is often late.
 * Never created here — a run with no window has no typist. */
static mmo_shm g_text_page = MMO_SHM_INIT;

static void text_page_attach(void)
{
    const char *chan = getenv("PC_VIEW");
    char name[128];
    struct platrevamp_text_shm *t;

    if (g_text != NULL)
        return;
    if (chan == NULL || chan[0] == '\0')
        return;
    snprintf(name, sizeof name, "%s%s", chan, PLATREVAMP_TEXT_SUFFIX);
    if (mmo_shm_attach(&g_text_page, name, sizeof *t, 1) != 0)
        return;
    t = (struct platrevamp_text_shm *)g_text_page.addr;
    if (t->magic != PLATREVAMP_TEXT_MAGIC || t->version != PLATREVAMP_TEXT_VERSION) {
        mmo_shm_close(&g_text_page);
        return;
    }
    g_text = t;
    g_text_tail = t->head;
    printf("platrevamp: text page '%s' attached\n", name);
}

static void text_page_want(int on)
{
    if (g_text == NULL)
        return;
    g_text->want = on ? 1u : 0u;
}

/* Close the compose field the way an MMO does: the line survives as a
 * draft unless it was just sent, so a click on the world or an Escape
 * does not eat a half-typed sentence. */
static void chat_close_compose(int keep_draft)
{
    if (keep_draft) {
        g_chat_draft_len = osk_text_len(&g_osk);
        memcpy(g_chat_draft, g_osk.text,
               g_chat_draft_len * sizeof g_chat_draft[0]);
    } else
        g_chat_draft_len = 0;
    if (mmo_chatwin_composing(&g_chat))
        mmo_chatwin_toggle_compose(&g_chat);
    osk_reset(&g_osk);
}

static void apply_hud_cmds(void)
{
    uint32_t cmd[16];
    unsigned n, i;

    n = platrevamp_hud_take_cmds(cmd, 16);
    for (i = 0; i < n; i++) {
        uint32_t kind = platrevamp_hud_cmd_kind(cmd[i]);
        int32_t arg = platrevamp_hud_cmd_arg(cmd[i]);

        if (kind == PLATREVAMP_HUD_CMD_COMPOSE) {
            if (arg) {
                mmo_chatwin_show(&g_chat);
                if (!mmo_chatwin_composing(&g_chat))
                    mmo_chatwin_toggle_compose(&g_chat);
                text_page_want(1);
            } else if (mmo_chatwin_composing(&g_chat)) {
                chat_close_compose(1);
                text_page_want(0);
            }
        } else if (kind == PLATREVAMP_HUD_CMD_CHANNEL) {
            /* The window's active tab. Anything unrecognised falls back to
             * the local channel rather than a byte the server never routes. */
            if (arg == MMO_CHAT_GLOBAL || arg == MMO_CHAT_TRADE ||
                arg == MMO_CHAT_WHISPER || arg == MMO_CHAT_BATTLE)
                g_chat_send_type = (int)arg;
            else
                g_chat_send_type = MMO_CHAT_NORMAL;
        } else if (kind == PLATREVAMP_HUD_CMD_SCROLL) {
            platrevamp_event ev[PLATREVAMP_CHAT_LOG];
            int nlog = 0;

            if (g_client != NULL)
                nlog = platrevamp_client_chat(g_client, ev, PLATREVAMP_CHAT_LOG);
            mmo_chatwin_scroll(&g_chat, arg, nlog);
        } else if (kind == PLATREVAMP_HUD_CMD_SCREEN) {
            /* Five of the window's HUD buttons name a screen this engine
             * already draws. platrevamp_apps.c opens it on the next settled
             * field; nothing is drawn here for it. The trade link is ours,
             * not an engine app, so its id turns aside here. */
            if ((arg & 0xFFu) == PLATREVAMP_HUD_SCREEN_GTL)
                platrevamp_gtl_mark_pending();
            else
                platrevamp_apps_request(arg);
        } else if (kind == PLATREVAMP_HUD_CMD_MAIL) {
            /* The window's own Mail frame: page asks, opens, deletes and
             * the compose, resolved against the client store the page was
             * published from. */
            platrevamp_mail_window_cmd(arg);
        } else if (kind == PLATREVAMP_HUD_CMD_GTL) {
            /* The window's own GTL frame: page asks, buys, take-backs and
             * the sell verb, resolved against the client store the page
             * was published from. */
            platrevamp_gtl_window_cmd(arg);
        } else if (kind == PLATREVAMP_HUD_CMD_PLAYER) {
            /* The window's frames raise retail's player menu; the pick runs
             * through the same action layer as the guest's own. The window
             * already confirmed anything retail confirms. */
            char who[PLATREVAMP_HUD_NAME];

            snprintf(who, sizeof who, "%s", platrevamp_hud_cmd_name(arg));
            platrevamp_player_do(platrevamp_hud_player_verb(arg), who);
        } else if (kind == PLATREVAMP_HUD_CMD_PARTY_MOVE) {
            /* The strip's drag: one wire move, party to party, and the
             * server's answer is the order the strip then draws. */
            int from = arg & 0xFF, to = (arg >> 8) & 0xFF;

            if (g_client != NULL &&
                platrevamp_client_move_pokemon(g_client, PLATREVAMP_CONTAINER_PARTY,
                                            from, PLATREVAMP_CONTAINER_PARTY,
                                            to) == 0)
                printf("platrevamp: party move %d -> %d\n", from, to);
            else
                printf("platrevamp: party move %d -> %d would not send\n",
                       from, to);
        } else if (kind == PLATREVAMP_HUD_CMD_LOGOUT) {
            /* Back to character select: disconnect politely, then become a
             * fresh boot of the same program (mmo_plat_exec_self — exec on
             * POSIX, spawn-and-leave on Windows; either way the shared
             * pages are reopened by name and the attached window rides
             * straight through into the lobby's frames). The preset
             * character is cleared so the fresh session pauses at the
             * picker instead of rejoining as whoever just left. The
             * platform calls live in platform.c: mod sources compile with
             * the guest's own flags, where the host's headers are hidden
             * (PC_HIDE_WIN32) and a <unistd.h> does not exist. */
            printf("platrevamp: logout -- back to character select\n");
            report_and_hang_up();
            mmo_plat_unsetenv("PLATREVAMP_CHARACTER");
            mmo_plat_unsetenv("PLATREVAMP_BOOT_WORLD");
            /* Hang up before the exec: the card must not outlive the session
             * that put it there, and the process that replaces this one opens
             * its own connection. */
            platrevamp_presence_shutdown();
            fflush(NULL);
            mmo_plat_exec_self();
            /* Only reached on failure; a dead session must not keep
             * drawing a world nobody is connected to. */
            fprintf(stderr, "platrevamp: logout exec failed; leaving\n");
            exit(0);
        } else if (kind == PLATREVAMP_HUD_CMD_EXPORT) {
            /* Carry on offline. The save itself waits for a field that is
             * standing still (platrevamp_offline_export_tick, below), so this
             * only remembers who asked. */
            const platrevamp_world_state *ws =
                (g_client != NULL) ? platrevamp_client_world_state(g_client)
                                   : NULL;

            platrevamp_offline_export_request(
                (ws != NULL && ws->valid) ? ws->name : NULL);
        } else if (kind == PLATREVAMP_HUD_CMD_TIME) {
            /* The window's F8 and F9: the world's clock forward or back by
             * the minutes it names. Nothing is sent: this moves what this
             * client is lit by and nothing else, and the clock itself
             * refuses the whole thing outside a development build. */
            platrevamp_world_clock_shift((int)arg);
        }
    }
}

static void drive_text_page(void)
{
    uint32_t ev[32];
    uint32_t dropped = 0;
    unsigned n, i;

    if (g_text == NULL)
        return;
    n = platrevamp_text_read(g_text, &g_text_tail, ev, 32, &dropped);
    if (dropped)
        fprintf(stderr, "platrevamp: text page dropped %u event(s)\n",
                (unsigned)dropped);
    for (i = 0; i < n; i++)
        osk_feed(&g_osk, platrevamp_text_kind(ev[i]), platrevamp_text_unit(ev[i]));
}

/* The typed line, as UTF-8: the keyboard accumulates UTF-16 code units (the
 * text page carries them, osk.h holds them) and everything downstream of here
 * -- the wire codec, the glyph bridge, the host panel -- is UTF-8. A character
 * that does not fit whole is left out rather than cut in half. */
static void osk_line_utf8(const osk_state *k, char *dst, size_t cap)
{
    size_t i, n = 0, len;

    if (dst == NULL || cap == 0)
        return;
    dst[0] = '\0';
    if (k == NULL)
        return;
    len = osk_text_len(k);
    for (i = 0; i < len;) {
        char seq[4];
        unsigned used = 1;
        unsigned w = platrevamp_text_utf16_to_utf8(&k->text[i],
                                                (unsigned)(len - i), seq, &used);

        if (w == 0 || n + w + 1 > cap)
            break;
        memcpy(dst + n, seq, w);
        n += w;
        i += used;
    }
    dst[n] = '\0';
}

/*
 * A KEY THIS PUMP TAKES FOR ITSELF HAS TO LEAVE THE HELD LEVEL TOO.
 *
 * The obvious spelling, clearing the bit out of pressedKeys, is undone before
 * the field ever reads it. The port ticks the overworld once a vblank when
 * PC_FIELD_HZ is 60, which is what the launcher and the handheld app both ask
 * for by default, and a press is an edge the game computes against the level
 * one tick ago. So pc/src/pc_tick.c rebuilds that edge itself at the top of
 * the field tick: pressedKeys becomes heldKeys minus the level on the last
 * counting tick. It runs from HandleInputsEventsAndProcesses, after this whole
 * pump, so a bit cleared here comes straight back out of heldKeys and the
 * field takes the press as though nothing had eaten it. Measured 2026-09-15
 * against the live server, one binary, one character: X opened the engine
 * start menu in a windowed session at 60 and did not at 30.
 *
 * Clearing the held level as well is the fix, and it is the honest statement
 * of what we mean: while this pump owns the key, the field is not holding it.
 * heldKeysRaw is deliberately left alone. That is what the next frame's edge
 * is computed against in ReadKeypadAndTouchpad, and a lie there would invent
 * a press the moment we stop eating.
 */
static void eat_keys(u32 mask)
{
    gSystem.pressedKeys &= ~mask;
    gSystem.pressedKeysRepeatable &= ~mask;
    gSystem.heldKeys &= ~mask;
}

/* Drive the on-screen keyboard from the engine's already-debounced input
 * and from the host keyboard on the .text page. gSystem holds this frame's
 * edges (pressedKeys), autorepeat (for held D-pad navigation) and the
 * calibrated pen; the widget turns them into navigation, activation and
 * taps. Host events are applied first so a typed character and a pad tap
 * in the same frame both land. Reading gSystem here — not in the renderer
 * — keeps the renderer a pure function of mod state, the same rule the
 * HUD follows. */
static void drive_osk(void)
{
    u32 rep = gSystem.pressedKeysRepeatable;
    u32 hit = gSystem.pressedKeys;
    u32 eat;

    text_page_attach();
    if (mmo_entry_wants_host(g_osk_surface))
        text_page_want(1);
    drive_text_page();

    if (rep & PAD_KEY_UP)    osk_move(&g_osk, OSK_UP);
    if (rep & PAD_KEY_DOWN)  osk_move(&g_osk, OSK_DOWN);
    if (rep & PAD_KEY_LEFT)  osk_move(&g_osk, OSK_LEFT);
    if (rep & PAD_KEY_RIGHT) osk_move(&g_osk, OSK_RIGHT);
    if (hit & PAD_BUTTON_A)  osk_activate(&g_osk);
    if (hit & PAD_BUTTON_B)  osk_backspace(&g_osk);

    if (gSystem.touchPressed)
        osk_pen(&g_osk, gSystem.touchX, gSystem.touchY);

    /* The field stays up under this keyboard. Eat the pad and the pen
     * so a letter does not also walk the avatar. START is left for
     * drive_chat, which closes compose. */
    eat = PAD_KEY_UP | PAD_KEY_DOWN | PAD_KEY_LEFT | PAD_KEY_RIGHT
        | PAD_BUTTON_A | PAD_BUTTON_B;
    eat_keys(eat);
    /* The pen goes the same way, held level and all, for the reason eat_keys
     * gives: the field's own tick rebuilds touchPressed out of touchHeld. */
    gSystem.touchPressed = 0;
    gSystem.touchHeld = 0;

    if (osk_committed(&g_osk)) {
        char line[OSK_MAX_TEXT + 1];

        osk_line_utf8(&g_osk, line, sizeof line);
        printf("platrevamp: keyboard committed \"%s\"\n", line);
        if (mmo_creator_needs_entry(&g_creator)) {
            if (!mmo_creator_set_name(&g_creator, line))
                printf("platrevamp: character create: that name was not accepted\n");
        } else if (mmo_chatwin_composing(&g_chat) && line[0] == '\0') {
            /* Enter on an empty line puts the field away — the other half
             * of Enter opening it. */
            chat_close_compose(0);
        } else if (mmo_chatwin_composing(&g_chat) && line[0] == '/'
                   && platrevamp_gtl_local_command(line)) {
            /* /gtl, /sell and /sellitem are the trade link's own verbs;
             * nothing goes up the wire for the line itself. */
        } else if (mmo_chatwin_composing(&g_chat)) {
            /* Where the line goes: a prefilled whisper target wins (the
             * player-menu Whisper), then the window's active tab. The
             * Whispers tab is a reply to the last correspondent; with none,
             * the empty target is sent so the server's own "Whisper who?"
             * answers in the log. A slash command is a command wherever it
             * was typed. */
            const char *wt = g_whisper_name[0] != '\0' ? g_whisper_name
                             : g_chat_send_type == MMO_CHAT_WHISPER
                                 ? g_last_whisper
                                 : NULL;
            int rc;

            if (g_client == NULL)
                rc = -1;
            else if (wt != NULL && line[0] != '/')
                rc = platrevamp_client_send_whisper(g_client, wt, line);
            else if (g_chat_send_type == MMO_CHAT_BATTLE && line[0] != '/')
                rc = platrevamp_client_send_battle_chat(g_client, line);
            else
                rc = platrevamp_client_send_chat_mode(
                    g_client,
                    line[0] == '/' || g_chat_send_type == MMO_CHAT_WHISPER
                        || g_chat_send_type == MMO_CHAT_BATTLE
                        ? MMO_CHAT_NORMAL
                        : g_chat_send_type,
                    line);
            if (rc != 0)
                printf("platrevamp: chat send failed\n");
            else if (wt != NULL && line[0] != '/') {
                if (wt[0] != '\0') {
                    printf("platrevamp: whisper sent to %s \"%s\"\n", wt, line);
                    snprintf(g_last_whisper, sizeof g_last_whisper, "%s", wt);
                } else
                    printf("platrevamp: whisper with no one to reply to\n");
            } else
                printf("platrevamp: chat sent [%d] \"%s\"\n",
                       line[0] == '/' || g_chat_send_type == MMO_CHAT_WHISPER
                           ? MMO_CHAT_NORMAL
                           : g_chat_send_type,
                       line);
            g_whisper_name[0] = '\0';
            /* A sent line goes back to the world, the way every MMO's
             * Enter does; a line the wire refused stays as the draft. */
            chat_close_compose(rc != 0);
        }
        osk_reset(&g_osk);
    } else if (osk_cancelled(&g_osk)) {
        printf("platrevamp: keyboard cancelled\n");
        g_whisper_name[0] = '\0';
        if (mmo_creator_needs_entry(&g_creator))
            mmo_creator_back(&g_creator);
        else if (mmo_chatwin_composing(&g_chat))
            chat_close_compose(1);
        osk_reset(&g_osk);
    }
}

static void creator_sync_osk(void)
{
    if (mmo_creator_needs_entry(&g_creator)) {
        if (!g_creator_osk) {
            g_osk_surface = MMO_ENTRY_NAME;
            mmo_entry_open(&g_osk, MMO_ENTRY_NAME);
            g_creator_osk = 1;
            printf("platrevamp: character create: name field\n");
        }
    } else if (g_creator_osk) {
        text_page_want(0);
        g_creator_osk = 0;
    }
}

static void creator_submit(void)
{
    if (g_offline_lobby && mmo_creator_wants_new(&g_creator)) {
        /* The row past the end, offline: no server to make a character on and
         * no four steps to walk, because the cartridge's own opening asks the
         * name and the gender itself. */
        printf("platrevamp: offline character select: starting a new game\n");
        s_pending_gfx = -1;
        g_offline_new_game = OFFLINE_NEW_OPENING;
        g_leave_field = 1;
        mmo_creator_begin_wait(&g_creator);
        return;
    }
    if (mmo_creator_has_pick(&g_creator)) {
        int idx = mmo_creator_pick_index(&g_creator);
        const mmo_character_list *list;

        if (g_offline_lobby) {
            /* Nobody to ask. The pick IS the answer offline, and what it
             * opens is the save that is already loaded. */
            printf("platrevamp: offline character select: continuing \"%s\"\n",
                   g_creator.list.entry[idx].name[0]
                       ? g_creator.list.entry[idx].name : "?");
            s_pending_gfx = -1;
            g_leave_field = 1;
            mmo_creator_begin_wait(&g_creator);
            return;
        }
        list = platrevamp_client_characters(g_client);
        printf("platrevamp: character select: picked \"%s\"\n",
               (list && idx >= 0 && idx < list->held)
                   ? list->entry[idx].name : "?");
        s_pending_gfx = -1;
        if (g_client != NULL && platrevamp_client_pick_character(g_client, idx) != 0)
            printf("platrevamp: character select: pick failed\n");
        else
            mmo_creator_begin_wait(&g_creator);
        return;
    }
    if (mmo_creator_has_delete(&g_creator)) {
        int idx = mmo_creator_delete_index(&g_creator);
        const mmo_character_list *list = platrevamp_client_characters(g_client);

        if (list == NULL || idx < 0 || idx >= list->held) {
            printf("platrevamp: character delete: that row is gone\n");
            return;
        }
        printf("platrevamp: character delete: \"%s\"\n",
               list->entry[idx].name[0] ? list->entry[idx].name : "?");
        if (g_client == NULL
            || platrevamp_client_delete_character(g_client,
                                               list->entry[idx].id) != 0)
            printf("platrevamp: character delete: send failed\n");
        else
            mmo_creator_begin_wait(&g_creator);
        return;
    }
    if (g_offline_lobby && mmo_creator_ready(&g_creator)) {
        /* Nobody to make the character on: what the creator answered is
         * held until the lobby hands over, and goes into the save there. */
        const mmo_appearance *body = mmo_appearance_at(g_creator.appear);

        snprintf(g_offline_name, sizeof g_offline_name, "%s", g_creator.name);
        g_offline_gender = g_creator.gender & 1;
        g_offline_look = body != NULL ? body->look : -1;
        printf("platrevamp: offline character create: \"%s\" %s %s\n",
               g_offline_name, g_offline_gender ? "girl" : "boy",
               body != NULL ? body->name : "?");
        s_pending_gfx = -1;
        g_offline_new_game = OFFLINE_NEW_CREATED;
        g_leave_field = 1;
        mmo_creator_begin_wait(&g_creator);
        return;
    }
    if (mmo_creator_ready(&g_creator)) {
        mmo_create_character req;
        const mmo_appearance *body = mmo_appearance_at(g_creator.appear);

        s_pending_gfx = (body != NULL) ? body->gfx : -1;
        if (mmo_creator_fill_create(&g_creator, &req) != 0) {
            printf("platrevamp: character create: could not fill the request\n");
            return;
        }
        printf("platrevamp: character create: \"%s\" %s %s\n",
               req.name,
               req.gender ? "girl" : "boy",
               mmo_region_name(req.starting_region));
        if (g_client != NULL
            && platrevamp_client_create_character(g_client, &req) != 0)
            printf("platrevamp: character create: send failed\n");
        else
            mmo_creator_begin_wait(&g_creator);
    }
}

static void drive_creator(void)
{
    u32 rep = gSystem.pressedKeysRepeatable;
    u32 hit = gSystem.pressedKeys;

    if (!creator_live() || g_creator.step == MMO_CREATOR_WAIT)
        return;
    if (mmo_creator_needs_entry(&g_creator))
        return;

    if (rep & PAD_KEY_UP)
        mmo_creator_move(&g_creator, MMO_CREATOR_UP);
    if (rep & PAD_KEY_DOWN)
        mmo_creator_move(&g_creator, MMO_CREATOR_DOWN);
    if (rep & PAD_KEY_LEFT)
        mmo_creator_move(&g_creator, MMO_CREATOR_LEFT);
    if (rep & PAD_KEY_RIGHT)
        mmo_creator_move(&g_creator, MMO_CREATOR_RIGHT);
    if (hit & PAD_BUTTON_B)
        mmo_creator_back(&g_creator);
    if (hit & PAD_BUTTON_A) {
        mmo_creator_confirm(&g_creator);
        if (mmo_creator_has_pick(&g_creator) || mmo_creator_ready(&g_creator)
            || mmo_creator_has_delete(&g_creator))
            creator_submit();
    }
}

/* Compose is the field: the same osk.c the creator uses, now holding
 * the engine's own key tables. The field stays up. START flips the
 * window; this just opens and closes the widget under it. */
static void chat_sync_entry(void)
{
    if (!mmo_chatwin_needs_entry(&g_chat)) {
        if (g_chat_entry) {
            text_page_want(0);
            osk_reset(&g_osk);
            g_chat_entry = 0;
            printf("platrevamp: chat log\n");
        }
        return;
    }

    if (!g_chat_entry) {
        size_t i;

        g_osk_surface = MMO_ENTRY_CHAT;
        if (!mmo_entry_open(&g_osk, MMO_ENTRY_CHAT)) {
            mmo_chatwin_toggle_compose(&g_chat);
            return;
        }
        for (i = 0; i < g_chat_draft_len; i++)
            osk_insert(&g_osk, g_chat_draft[i]);
        g_chat_entry = 1;
        printf("platrevamp: chat compose\n");
    }
}

void platrevamp_player_compose_whisper(const char *name)
{
    if (name == NULL || name[0] == '\0')
        return;
    snprintf(g_whisper_name, sizeof g_whisper_name, "%s", name);
    mmo_chatwin_show(&g_chat);
    if (!mmo_chatwin_composing(&g_chat))
        mmo_chatwin_toggle_compose(&g_chat);
    printf("platrevamp: whisper compose %s\n", g_whisper_name);
}

/* START opens and closes compose. Measured: the field's own input
 * table does not read START (menu is X, registered item is Y), so
 * this is a free button. */
static void drive_chat(void)
{
    if (!mmo_chatwin_visible(&g_chat))
        return;
    if ((gSystem.pressedKeys & PAD_BUTTON_START) == 0)
        return;
    if (mmo_chatwin_composing(&g_chat))
        chat_close_compose(1);
    else
        mmo_chatwin_toggle_compose(&g_chat);
    eat_keys(PAD_BUTTON_START);
}

/* SELECT opens the debug menu. Measured free: the field's own input table
 * reads X and Y only (src/overlay005/field_control.c:128, :132), and START is
 * taken by compose above. The press is only latched here -- the menu is a
 * field task and one cannot be started from inside the frame's input pass. */
static void drive_debug(void)
{
    if ((gSystem.pressedKeys & PAD_BUTTON_SELECT) == 0)
        return;
    eat_keys(PAD_BUTTON_SELECT);
    platrevamp_debug_request_open();
}

/*
 * One delivered line, broken to fit the window rather than cut off at its edge.
 *
 * Both chat surfaces take the same array -- the Poketch app writes 24 columns a
 * row and the strip over the world draws until it runs out of pixels -- and
 * neither of them wraps, so anything longer than a greeting simply stopped
 * being readable. A server that answers a question in sentences (the handbook
 * does) is unusable that way. So the wrap happens here, once, on the FORMATTED
 * line: what comes out is one row per line the window can show, and everything
 * downstream keeps counting rows the way it always has.
 *
 * Breaks at the last space that fits; a word longer than a row is cut, because
 * the alternative is a row that overflows anyway.
 */
#define CHAT_WRAP_COLS MMO_CHATWIN_APP_COLS
#define CHAT_WRAP_ROWS (PLATREVAMP_CHAT_LOG * 4)

static int chat_wrap(char rows[][CHAT_WRAP_COLS + 1], int *types, int cap,
                     int at, int type, const char *s)
{
    while (*s != '\0') {
        int take, cut;

        while (*s == ' ')
            s++;
        if (*s == '\0')
            break;

        take = 0;
        while (s[take] != '\0' && take < CHAT_WRAP_COLS)
            take++;
        cut = take;
        if (s[take] != '\0') {
            int i;

            for (i = take; i > 0; i--) {
                if (s[i] == ' ') {
                    cut = i;
                    break;
                }
            }
        }

        if (at == cap) {
            /* Full: the oldest row goes, because the newest is the one
             * somebody is waiting to read. */
            memmove(rows[0], rows[1], (size_t)(cap - 1) * (CHAT_WRAP_COLS + 1));
            memmove(types, types + 1, (size_t)(cap - 1) * sizeof *types);
            at--;
        }
        memcpy(rows[at], s, (size_t)cut);
        rows[at][cut] = '\0';
        types[at] = type;
        at++;
        s += cut;
    }
    return at;
}

static void draw_chat(void)
{
    platrevamp_event ev[PLATREVAMP_CHAT_LOG];
    mmo_chatwin_line line[CHAT_WRAP_ROWS];
    static char rows[CHAT_WRAP_ROWS][CHAT_WRAP_COLS + 1];
    static int types[CHAT_WRAP_ROWS];
    char text[256];
    int n, i, m = 0;

    if (g_client == NULL)
        return;
    n = platrevamp_client_chat(g_client, ev, PLATREVAMP_CHAT_LOG);
    for (i = 0; i < n; i++) {
        mmo_chatwin_line one;

        one.type = ev[i].chat.type;
        one.sender = ev[i].chat.sender;
        one.text = ev[i].chat.text;
        mmo_chatwin_format(&one, text, sizeof text);
        m = chat_wrap(rows, types, CHAT_WRAP_ROWS, m, one.type, text);
    }
    for (i = 0; i < m; i++) {
        line[i].type = types[i];
        line[i].sender = "";
        line[i].text = rows[i];
    }
    if (!mmo_chatwin_visible(&g_chat))
        return;
    platrevamp_chat_draw(&g_chat, line, m, &g_osk);
}

static void creator_take_list(void)
{
    const mmo_character_list *list;
    const char *err;

    if (g_client == NULL)
        return;
    list = platrevamp_client_characters(g_client);
    mmo_creator_set_list(&g_creator, list);
    /* A lobby rejoin has no IN_GAME to land in; the list arriving is it. */
    if (g_rejoin.active && g_rejoin.to_lobby)
        rejoin_landed("the character lobby");
    err = platrevamp_client_create_error(g_client);
    if (err != NULL && err[0] != '\0') {
        printf("platrevamp: character create: refused: %s\n", err);
        mmo_creator_refuse(&g_creator, err);
    }
    err = platrevamp_client_delete_error(g_client);
    if (err != NULL && err[0] != '\0')
        printf("platrevamp: character delete: refused\n");
    printf("platrevamp: character select: %d character(s)\n",
           list ? list->held : 0);
    if (!g_have_seat && !g_in_lobby)
        g_leave_lobby = 1;
}

static const platrevamp_party_mon *battle_active_party_mon(void)
{
    const platrevamp_party *p;
    const platrevamp_battle_field *f;
    int i, j;

    p = platrevamp_client_party(g_client);
    if (p == NULL || !p->valid || p->count <= 0)
        return NULL;
    f = platrevamp_client_battle_field(g_client);
    if (f != NULL && f->valid) {
        for (i = 0; i < f->n_mons; i++) {
            if (f->mon[i].faint == 1)
                continue;
            for (j = 0; j < p->count; j++) {
                if ((u32)p->mon[j].id == f->mon[i].entity_id)
                    return &p->mon[j];
            }
        }
    }
    return &p->mon[0];
}

static int send_battle_move_slot(int slot)
{
    const platrevamp_party_mon *mon;
    mmo_battle_select sel;

    mon = battle_active_party_mon();
    if (mon == NULL || slot < 0 || slot > 3 || mon->move_id[slot] == 0)
        return -1;
    memset(&sel, 0, sizeof sel);
    sel.action = MMO_BATTLE_ACTION_MOVE;
    sel.move_or_item = (s16)mon->move_id[slot];
    if (platrevamp_client_battle_select(g_client, &sel) != 0)
        return -1;
    printf("platrevamp: battle move slot %d id %u\n", slot, mon->move_id[slot]);
    return 0;
}

/* Hold a server-started battle until the run intent leaves it. A wild fight
 * auto-runs after a short hold so grass cannot freeze a player. A trainer or
 * player fight waits: A/X/Y/L send the active monster's four moves, B runs
 * or forfeits. */
static void drive_battle_hold(void)
{
    u32 hit;
    int slot;

    if (!session_in_battle())
        return;
    if (platrevamp_encounter_scene_up())
        return;
    /* A fight held for the field to settle is not one with no scene: the
     * server's first turn arrives before the shake ends, and running from it
     * here would answer a battle the player has not seen open. */
    if (platrevamp_encounter_deferred())
        return;
    if (platrevamp_client_battle_state(g_client) != PLATREVAMP_BATTLE_ACTIVE)
        return;
    if (g_battle_ran)
        return;

    if (g_battle_wild) {
        g_battle_hold_frames++;
        if ((gSystem.pressedKeys & PAD_BUTTON_B) == 0
            && g_battle_hold_frames < BATTLE_HOLD_RUN_FRAMES)
            return;
        if (platrevamp_client_battle_run(g_client) != 0)
            return;
        g_battle_ran = 1;
        printf("platrevamp: asked to run from the battle\n");
        return;
    }

    hit = gSystem.pressedKeys;
    if (hit & PAD_BUTTON_B) {
        if (platrevamp_client_battle_run(g_client) != 0)
            return;
        g_battle_ran = 1;
        printf("platrevamp: asked to forfeit the battle\n");
        return;
    }
    if (hit & PAD_BUTTON_A)
        slot = 0;
    else if (hit & PAD_BUTTON_X)
        slot = 1;
    else if (hit & PAD_BUTTON_Y)
        slot = 2;
    else if (hit & PAD_BUTTON_L)
        slot = 3;
    else
        return;
    if (send_battle_move_slot(slot) != 0)
        return;
    g_battle_ran = 1;
}

static int g_ask_shop;
static int g_ask_shop_delay;
static int g_ask_dialog;
static int g_ask_dialog_delay;
static int g_ask_yesno;
static int g_ask_yesno_delay;
static int g_ask_menu;
static int g_ask_menu_delay;
static int g_ask_move;
static int g_ask_move_delay;

static void drive_shop_cmd(void)
{
    if (!g_ask_shop || g_ask_shop_delay < 0)
        return;
    if (g_ask_shop_delay > 0) {
        g_ask_shop_delay--;
        return;
    }
    if (!g_seated)
        return;
    if (platrevamp_client_send_chat(g_client, "/shop") != 0)
        return;
    g_ask_shop_delay = -1;
    printf("platrevamp: sending /shop\n");
}

static void drive_dialog_cmd(void)
{
    if (!g_ask_dialog || g_ask_dialog_delay < 0)
        return;
    if (g_ask_dialog_delay > 0) {
        g_ask_dialog_delay--;
        return;
    }
    if (!g_seated)
        return;
    if (platrevamp_client_send_chat(g_client, "/dialog") != 0)
        return;
    g_ask_dialog_delay = -1;
    printf("platrevamp: sending /dialog\n");
}

static void drive_yesno_cmd(void)
{
    if (!g_ask_yesno || g_ask_yesno_delay < 0)
        return;
    if (g_ask_yesno_delay > 0) {
        g_ask_yesno_delay--;
        return;
    }
    if (!g_seated)
        return;
    if (platrevamp_client_send_chat(g_client, "/yesno") != 0)
        return;
    g_ask_yesno_delay = -1;
    printf("platrevamp: sending /yesno\n");
}

static void drive_menu_cmd(void)
{
    if (!g_ask_menu || g_ask_menu_delay < 0)
        return;
    if (g_ask_menu_delay > 0) {
        g_ask_menu_delay--;
        return;
    }
    if (!g_seated)
        return;
    if (platrevamp_client_send_chat(g_client, "/menu") != 0)
        return;
    g_ask_menu_delay = -1;
    printf("platrevamp: sending /menu\n");
}

static void drive_move_cmd(void)
{
    if (!g_ask_move || g_ask_move_delay < 0)
        return;
    if (g_ask_move_delay > 0) {
        g_ask_move_delay--;
        return;
    }
    if (!g_seated)
        return;
    if (platrevamp_client_send_chat(g_client, "/move") != 0)
        return;
    g_ask_move_delay = -1;
    printf("platrevamp: sending /move\n");
}

/* PLATREVAMP_DUEL=<name>: challenge that player once the session is seated.
 * A duel needs two people and two clients, and typing the command on the
 * engine keyboard in both windows is not a repeatable way to reach it, so the
 * offer half has an env door beside the /shop and /testbattle ones. There is
 * deliberately no door on the ANSWER half: the question is the thing being
 * built, and it is answered on the box like a player would. */
static void drive_duel_cmd(void)
{
    char line[PLATREVAMP_ENTITY_NAME_MAX + 16];

    if (g_duel_target == NULL || g_duel_delay < 0)
        return;
    if (g_duel_delay > 0) {
        g_duel_delay--;
        return;
    }
    if (!g_seated)
        return;
    snprintf(line, sizeof line, "/challenge %s", g_duel_target);
    if (platrevamp_client_send_chat(g_client, line) != 0)
        return;
    g_duel_delay = -1;
    printf("platrevamp: sending %s\n", line);
}

static void drive_trade_cmd(void)
{
    if (g_trade_target == NULL || g_trade_delay < 0)
        return;
    if (g_trade_delay > 0) {
        g_trade_delay--;
        return;
    }
    if (!g_seated)
        return;
    if (platrevamp_client_trade_request(g_client, g_trade_target) != 0)
        return;
    g_trade_delay = -1;
    printf("platrevamp: offering %s a trade\n", g_trade_target);
}

static void drive_testbattle(void)
{
    const platrevamp_party *party;

    if (!g_testbattle || g_testbattle_delay <= 0 || session_in_battle())
        return;
    if (--g_testbattle_delay > 0)
        return;

    party = platrevamp_client_party(g_client);
    if (party != NULL && party->valid && party->count == 0) {
        printf("platrevamp: PLATREVAMP_TESTBATTLE set but the party is empty\n");
        return;
    }
    if (platrevamp_client_send_chat(g_client, "/testbattle") != 0)
        return;
    g_testbattle_round++;
    printf("platrevamp: sending /testbattle (%d/%d)\n",
           g_testbattle_round, testbattle_rounds());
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

/* THE BODY A PEER IS STILL TO PUT ON, and why it waits.
 *
 * A peer is built wearing a sheet the field already holds and then swapped
 * into their own (sub_02061AD4). A sheet the field does not hold yet is read
 * out of the model archive into FIELD1 by a load task of its own, and the
 * read is freed only once the task has landed it -- so a join burst of
 * forty-eight peers in sixteen bodies queued thirty-seven reads at once
 * (each duplicate loads too, until the first copy lands) and ran FIELD1 out,
 * which this build stops on (measured 2026-10-02, Jubilife). So a swap to a
 * sheet nobody is wearing yet costs one of PLATREVAMP_BODY_LOADS_PER_FRAME, and
 * a swap to one another peer has worn for a couple of frames is free.
 *
 * And at most PLATREVAMP_BODIES_DISTINCT_MAX different catalog bodies are worn
 * at once: every one is a sheet resident in texture VRAM, beside the map's
 * own and the peers' followers. Past that a peer wears their look's trainer,
 * which the field holds anyway, rather than standing as a shadow. */
#define PLATREVAMP_BODY_LOADS_PER_FRAME 2
#define PLATREVAMP_BODIES_DISTINCT_MAX  12
static int      g_body_queued[PLATREVAMP_ENTITY_NETID_CEIL];  /* gfx + 1, 0 none */
/* A peer's follower waits the same way: its sheet is a bigger read than a
 * trainer's, and eight of them seated in the frame their peers arrived ran
 * FIELD1 out on their own. */
static int      g_follow_queued[PLATREVAMP_ENTITY_NETID_CEIL]; /* gfx + 1, 0 none */
static int      g_body_catalog[PLATREVAMP_ENTITY_NETID_CEIL]; /* wears a catalog body */
static unsigned g_body_worn_at[PLATREVAMP_ENTITY_NETID_CEIL];
static unsigned g_body_frame;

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

/* Map / cutscene npcs seated from the 0x12 store. Local ids sit above the
 * remote-player band so a spawned npc is never a PlayerAvatar. */
#define PLATREVAMP_NPC_LOCALID_BASE 0x200
#define PLATREVAMP_NPC_SEAT_MAX     PLATREVAMP_NPC_MAX
#define PLATREVAMP_MAP_OBJECT_RESERVE 4

static int map_objects_free(FieldSystem *fs);

static struct {
    s64 entity_id;
    int localid;
    int created;
    int live;
    /* The tile the 0x12 row named when a scripted walk took this npc over.
     * While the row still says that, the object's own tile is the live one
     * and must not be corrected back -- see npc_tile_held(). */
    int anchored;
    int anchor_x, anchor_y;
} g_npc_seat[PLATREVAMP_NPC_SEAT_MAX];

static int npc_seats_any(void);

static void npc_seats_clear(void)
{
    memset(g_npc_seat, 0, sizeof g_npc_seat);
}
static long g_avatar_frees;   /* of those, ones that matched a cached avatar */

/* Defined with the rest of the peer-follower half, further down; a forgotten
 * avatar and a forgotten follower are one act and this is where it happens. */
static void peer_followers_forget(void);

static void forget_avatars(void)
{
    memset(g_avatars, 0, sizeof g_avatars);
    peer_followers_forget();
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
    /* The field going away takes the Underground with it, and the two engine
     * answers platrevamp_underground.c gives must not outlive it. */
    platrevamp_underground_forget();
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

/* How many players are on this map besides us, as the server last said. The
 * Underground scales what it buries by it (platrevamp_underground.c). */
int platrevamp_live_peer_count(void)
{
    if (g_client == NULL || !g_seated)
        return 0;
    return platrevamp_client_peer_count(g_client);
}

static int platrevamp_remote_at(FieldSystem *fs, int x, int z, char *name, int cap)
{
    platrevamp_event evs[PLATREVAMP_ENTITY_NETID_CEIL];
    int n, i;
    const char *label;

    if (name == NULL || cap <= 0)
        return 0;
    name[0] = '\0';
    if (g_client != NULL) {
        n = platrevamp_client_live_entities(g_client, evs, PLATREVAMP_ENTITY_NETID_CEIL);
        for (i = 0; i < n; i++) {
            if (evs[i].entity.x == x && evs[i].entity.z == z
                && evs[i].entity.name[0] != '\0') {
                snprintf(name, (size_t)cap, "%s", evs[i].entity.name);
                return 1;
            }
        }
    }
    if (fs == NULL || fs->playerAvatar == NULL)
        return 0;
    for (i = 0; i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
        if (!avatar_live(fs, i))
            continue;
        if (PlayerAvatar_GetXPos(g_avatars[i]) != x
            || PlayerAvatar_GetZPos(g_avatars[i]) != z)
            continue;
        label = platrevamp_label_text(i);
        snprintf(name, (size_t)cap, "%s",
                 (label != NULL && label[0] != '\0') ? label : "?");
        return 1;
    }
    return 0;
}

static MapObject *npc_seated_object(FieldSystem *fs, s64 id);

/* Which map object a movement job's entity names: the local avatar, a seated
 * peer, or a cutscene npc the 0x12 store put on the map. */
static MapObject *script_move_object(FieldSystem *fs, s64 entity_id,
                                     int is_self, int slot)
{
    if (is_self && fs->playerAvatar != NULL)
        return PlayerAvatar_GetMapObject(fs->playerAvatar);
    if (slot >= 0 && slot < PLATREVAMP_ENTITY_NETID_CEIL && avatar_live(fs, slot))
        return PlayerAvatar_GetMapObject(g_avatars[slot]);
    return npc_seated_object(fs, entity_id);
}

static void play_script_move(FieldSystem *fs)
{
    if (fs == NULL || !FieldSystem_IsRunningFieldMap(fs) || g_client == NULL)
        return;
    /* Nothing animates under a message box, and the objects are not even
     * findable there, so a job left running would spend its whole allowance of
     * looks waiting for the player to press A and be given up on -- which is
     * what killed every sequence in the bedroom one line after it started. A
     * line of dialog is a field task rather than a child process, so both are
     * asked about. The server
     * only sends a sequence between lines anyway -- waitmovement finishes
     * before the next say does. */
    if (FieldSystem_HasChildProcess(fs) || fs->task != NULL)
        return;
    platrevamp_script_move_pump(fs, script_move_object);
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

/*
 * Settled is not enough to seat a peer: between a warp's arrival burst and the
 * map change it asks for, the field is idle ON THE MAP WE ARE LEAVING. Seating
 * there built the arriving map's players into the house we were still standing
 * in, at the destination's outdoor tiles, and the engine asserted five times a
 * warp in LandDataManager_GetRelativeLoadedMapsQuadrantOfTile -- a tile outside
 * every loaded quadrant. `g_seated` is the flag that says the local player is
 * standing on the map the server named, so it is the one a peer has to wait on.
 */
static int field_ready_for_peers(FieldSystem *fs)
{
    return field_settled(fs) && g_seated;
}

/* The client changed map on its own. Tell the server where it stands now.
 * `header` is the engine's map header id; the server splits it back into the
 * bank/map pair the wire carries (SETTLED §56).
 *
 * NOT SENT AT THE MOMENT THE HEADER CHANGES. The epoch watcher sees the new
 * header while the map change is still running, and the avatar it would read is
 * the old map's being torn down: every staircase in the playtest reported the
 * same (59,76) dir 196622 — deterministic garbage, refused by the server as
 * off-map, which left the server believing the player never moved and yanking
 * them back on the next step. So the header change only ARMS this, and the
 * report goes out on the first frame the destination field is settled with a
 * live avatar, whose position is the warp's real landing tile. A server warp
 * that lands meanwhile (that yank, or any seat) changes the header again and
 * disarms it, because an arrival the server asked for is not reported. */
static int g_pending_local_warp = -1;

/* A warp this client is about to take on its own, told ahead of the map
 * change: the Pokegear's Fly. The header watcher below only arms on a header
 * CHANGE, and a Fly to the town one is standing in changes nothing but the
 * tile; armed here, the landing is reported the same way once it settles. */
void platrevamp_boot_expect_local_warp(int header)
{
    g_pending_local_warp = header;
    if (g_have_seat)
        g_seat.mapHeaderID = (enum MapHeaderID)header;
}

static void report_local_warp(FieldSystem *fs, int header)
{
    int x, z, dir;

    if (g_client == NULL || !g_seated || fs == NULL || fs->playerAvatar == NULL)
        return;
    x = PlayerAvatar_GetXPos(fs->playerAvatar);
    z = PlayerAvatar_GetZPos(fs->playerAvatar);
    dir = PlayerAvatar_GetFacingDir(fs->playerAvatar);
    printf("platrevamp: local warp landed on header %d at (%d,%d) dir %d\n",
           header, x, z, dir);
    g_local_landing_header = header;
    g_local_landing_frames = LOCAL_LANDING_FRAMES;
    g_landing_mount = local_is_surfing();
    /* Landed: the guard above is the one that answers from here. */
    g_engine_warp_header = -1;
    g_engine_warp_frames = 0;
    platrevamp_client_send_script_warp(g_client, header, x, z, dir);
    /* The seat must move with us. It still named the last map the SERVER put
     * us on, and PLATREVAMP_EV_SELF_CORRECT re-arms it wholesale — so a scene
     * that nudged the avatar two maps later grafted the correction's tile
     * onto that stale header and loaded it: the playtest's teleport into the
     * void corner of Twinleaf, from Barry's bedroom. */
    Location_Set(&g_seat, (enum MapHeaderID)header, WARP_ID_NONE, x, z, dir);
    g_have_seat = 1;
    g_seated = 1;
}

/* After a local scene, say where it left us. A cutscene walks the player with
 * ApplyMovement, which the step hook deliberately does not send — so the
 * server's tile drifts from ours during every scene that moves us, its next
 * correction snaps us back mid-room ("in the floor for a moment"), and with
 * the stale seat above it teleported us. Sent once per scene, on the first
 * settled frame after it: the same 0xCC the warps use, which on an unchanged
 * position is a server-side no-op. */
static int g_scene_ran;

static void report_scene_position(FieldSystem *fs)
{
    extern void platrevamp_party_mark_touched(void); /* platrevamp_encounter.c */

    if (g_client == NULL)
        return;
    if (g_scene_ran && g_seated
        && fs != NULL && fs->location != NULL && fs->playerAvatar != NULL) {
        g_scene_ran = 0;
        report_local_warp(fs, (int)fs->location->mapHeaderID);
    }
    /* A scene can also fight: the VM's own StartTrainerBattle never crosses
     * the wild-path scene tracker, so its exp went unreported until the next
     * wild fight happened to carry it. Every scene's end reports the party
     * now — idempotent when nothing moved.
     *
     * Asked of its own flag, and asked even when the position half above
     * stood down. A scene that ended on a local warp has its position carried
     * by the arrival report, which used to clear g_scene_ran and take this
     * with it: the fight inside such a scene went unreported, and the next
     * seat from the server's mirror put the party back the way it went in. */
    if (g_scene_fought) {
        g_scene_fought = 0;
        platrevamp_party_mark_touched();
    }
}

/* Fold a server (region, bank, map, tile) into g_seat. 0 if the map
 * has no engine header — the avatar stays where it is and the log
 * names why, rather than guessing a map. */
static int seat_from_server(int region, int bank, int map, int x, int z, int dir)
{
    const char *why = NULL;
    int header = mmo_id_map_header_from_server(region, bank, map, &why);

    if (header < 0) {
        printf("platrevamp: cannot seat on region %d bank %d map %d: %s\n",
               region, bank, map, why != NULL ? why : "untranslatable");
        return 0;
    }
    Location_Set(&g_seat, (enum MapHeaderID)header, WARP_ID_NONE, x, z,
                 dir >= 0 ? dir : FACE_DOWN);
    g_have_seat = 1;
    g_seated = 0;
    g_seat_engine = 0;
    return 1;
}

/* The header we last told the server we were standing on after it corrected us
 * onto another map's tile, or -1 for nobody. One report per falling-out: the
 * refusal that lost the first one is a rule and will lose the next, and each
 * attempt is an IMPOSSIBLE_POSITION on the character's own violation tally
 * (twelve in ten minutes is the line an operator is woken for). Cleared by
 * finish_seat, so a later disagreement gets its own one report. */
static int g_told_where = -1;

/* Whether a tile is one the field we are standing in could have ground for at
 * all. The matrix behind a header is the whole extent of its plane: one 32x32
 * cell for a house, thirty by thirty for Sinnoh, and a tile outside it belongs
 * to some other map. Answers yes when there is no matrix to ask, so a caller
 * that cannot measure is left with the judgement it had. */
static int tile_on_this_field(FieldSystem *fs, int x, int z)
{
    int w, h;

    if (fs == NULL || fs->mapMatrix == NULL)
        return 1;
    w = MapMatrix_GetWidth(fs->mapMatrix) * MAP_TILES_COUNT_X;
    h = MapMatrix_GetHeight(fs->mapMatrix) * MAP_TILES_COUNT_Z;
    return x >= 0 && x < w && z >= 0 && z < h;
}

static void snap_avatar(FieldSystem *fs, int x, int z, int dir)
{
    if (fs->playerAvatar != NULL) {
        /* The engine teleport underneath writes the height as if the ground
         * were at zero (MapObject_SetPosDirFromCoords passes y=0), so a
         * correction on a hill draws the player inside the terrain and then
         * fails the height compare every later step asks -- a clamped player
         * stayed clamped. Keep the height we stood at as the seed, put it
         * back, and let the terrain answer; retail's own teleports follow
         * the same call with the same recalc (scrcmd.c). */
        MapObject *obj = PlayerAvatar_GetMapObject(fs->playerAvatar);
        VecFx32 kept;
        int have = 0;
        int standing = PlayerAvatar_GetXPos(fs->playerAvatar) == x
                       && PlayerAvatar_GetZPos(fs->playerAvatar) == z;

        if (obj != NULL) {
            MapObject_GetPosPtr(obj, &kept);
            have = 1;
        }
        /* Already on the tile. Most corrections name it: one answers the step
         * the server refused, and the steps already in flight when it left
         * earn a duplicate each. The teleport is not free -- it re-seats the
         * height, forces the avatar's move state back to WALKING
         * (PlayerAvatar_SetPosDirFromCoords) and cancels the action the map
         * object is in the middle of -- so several a second is what a clamp
         * feels like to the player. The tile is the whole of what the server
         * compares, so agree with it and turn rather than teleport, and only
         * while no action is running: a facing written into a step in flight
         * is the one thing a turn here could break. */
        if (standing) {
            if (obj != NULL && PlayerAvatar_GetFacingDir(fs->playerAvatar) != dir
                && LocalMapObj_IsAnimationSet(obj))
                PlayerAvatar_TryFace(fs->playerAvatar, dir);
            have = 0;
        } else {
            PlayerAvatar_SetPosDirFromCoords(fs->playerAvatar, x, z, dir);
        }
        if (have) {
            VecFx32 pos;
            int settled;

            MapObject_GetPosPtr(obj, &pos);
            pos.y = kept.y;
            MapObject_SetPos(obj, &pos);
            MapObject_SetY(obj, ((kept.y) >> 3) / FX32_ONE);
            settled = MapObject_RecalculateObjectHeight(obj);
            /* What the terrain made of the height we carried over. The
             * recalculation picks the BDHC plate nearest the height it is
             * given, so a correction across a floor can seat the avatar on
             * the wrong one, and a tile whose land data is not resident
             * answers nothing at all and leaves the carried height standing.
             * Either way the avatar is at a height the ground is not, every
             * neighbour reads as a cliff, and the player is walled in on open
             * ground -- so say what happened here, once per correction. */
            MapObject_GetPosPtr(obj, &pos);
            printf("platrevamp: the correction carried height %d, the terrain %s"
                   " %d\n", (int)(kept.y / FX32_ONE),
                   settled ? "put it at" : "could not answer so it stands at",
                   (int)(pos.y / FX32_ONE));
        }
    }
    if (fs->location != NULL) {
        fs->location->x = x;
        fs->location->z = z;
        fs->location->faceDirection = dir;
    }
}

/* A live avatar on a running map. Weaker than field_settled: a
 * new-game TV script (or any other field task) still has a player
 * we can snap, and a BOOT_WORLD join has to snap then or it stays
 * on the local tile for the whole cutscene. A map change still
 * waits for field_settled — it needs an idle task slot. */
static int field_has_avatar(FieldSystem *fs)
{
    return fs != NULL
        && fs->location != NULL
        && fs->playerAvatar != NULL
        && FieldSystem_IsRunningFieldMap(fs);
}

/* Whether the server has the local player on the water. The badge and the party
 * that decide it are the server's and so is the tile, so this is read and not
 * asked (client.h, platrevamp_client_transportation). */
static int local_is_surfing(void)
{
    return g_client != NULL
        && (platrevamp_client_transportation(g_client) & MMO_TRANSPORT_SURFING) != 0;
}

/* Whether the server has Strength on for this visit. The party and the badge
 * that decide it are the server's, so this is read and not asked. */
static int local_strength_active(void)
{
    return g_client != NULL
        && platrevamp_story_flag_is_set(platrevamp_client_story_store(g_client),
                                     MMO_FLAG_STRENGTH_ACTIVE);
}

/* Put FLAG_STRENGTH_ACTIVE where the engine reads it before it will slide a
 * boulder. Safe to call every frame: the engine also clears the flag on a map
 * change, and without this the server's set would not survive that clear.
 *
 * IT ONLY EVER RAISES THE FLAG. Turning it off again is the engine's, on the
 * map change the decomp clears it on -- because the boulder's own script is
 * what turns Strength on now, and this ran the frame after it and took it
 * straight back off. Victory Road's 2F was 16 boulders none of which would
 * ever move: the script asked, the player said yes, and the next frame the
 * move was off again. The server never sees the answer either, so it decides a
 * push from the badge and the party instead of from a flag nobody sends it. */
static void apply_local_strength(FieldSystem *fs)
{
    VarsFlags *vf;

    if (fs == NULL || fs->saveData == NULL || g_client == NULL)
        return;
    if (!local_strength_active())
        return;
    vf = SaveData_GetVarsFlags(fs->saveData);
    if (VarsFlags_CheckFlag(vf, MMO_FLAG_STRENGTH_ACTIVE))
        return;
    VarsFlags_SetFlag(vf, MMO_FLAG_STRENGTH_ACTIVE);
    printf("platrevamp: strength on\n");
}

/* WHO IS WALKING BEHIND THE PLAYER, kept so that a session can put them back.
 *
 * The local id plus one, so zero is nobody. Written when a script switches an
 * object to FOLLOW_PLAYER (the patch on MapObject_SwitchMovementType calls in
 * here), carried across sessions as synthetic var MMO_SCRIPT_VAR_PARTNER, and
 * read by restore_partner below. Our own Pokemon follower wears the same
 * movement type and is filtered out by its local id: it is the party's, not the
 * story's, and it is rebuilt from the party every join already. */
static int g_partner_id;
/* And where they were standing, tracked while they walk so that the tile they
 * come back on is the one they left rather than the one their header row was
 * written for. */
static int g_partner_x, g_partner_z, g_partner_dir;

int platrevamp_partner_id_get(void);
void platrevamp_partner_id_set(int value);
void platrevamp_partner_pos_get(int *x, int *z, int *dir);
void platrevamp_partner_pos_set(int x, int z, int dir);

int platrevamp_partner_id_get(void)
{
    return g_partner_id;
}

void platrevamp_partner_id_set(int value)
{
    g_partner_id = value;
}

void platrevamp_partner_pos_get(int *x, int *z, int *dir)
{
    *x = g_partner_x;
    *z = g_partner_z;
    *dir = g_partner_dir;
}

void platrevamp_partner_pos_set(int x, int z, int dir)
{
    g_partner_x = x;
    g_partner_z = z;
    g_partner_dir = dir;
}

/* Where the npc is standing now, read once a settled frame while one is
 * following. Cached rather than asked for at report time because the report
 * runs off a save and a clock, and the object it would have to ask is the
 * field's. */
static void track_partner(FieldSystem *fs)
{
    extern MapObject *platrevamp_npc_following_object(FieldSystem *fs);
    MapObject *obj;

    if (fs == NULL || g_partner_id <= 0)
        return;
    obj = platrevamp_npc_following_object(fs);
    if (obj == NULL)
        return;
    g_partner_x = MapObject_GetX(obj);
    g_partner_z = MapObject_GetZ(obj);
    g_partner_dir = MapObject_GetFacingDir(obj);
}

/* The patch on MapObject_SwitchMovementType. A script has just told an object
 * to walk behind the player, which is the only moment anybody knows which
 * object it is: the scene then HIDES that object's header row, so afterwards
 * the map cannot say. */
void platrevamp_partner_switched(void *mapObjVoid, int movementType);

void platrevamp_partner_switched(void *mapObjVoid, int movementType)
{
    MapObject *obj = mapObjVoid;
    int id;

    if (obj == NULL || movementType != MOVEMENT_TYPE_FOLLOW_PLAYER)
        return;
    id = (int)MapObject_GetLocalID(obj);
    /* 253 is PLATREVAMP_FOLLOW_ID (mods/platrevamp/src/platrevamp_follow_internal.h),
     * the id our own Pokemon follower wears. It binds its movement callbacks
     * directly rather than through this function, so it should never arrive
     * here, and the test is the belt on that. */
    if (id == 253)
        return; /* the party's Pokemon, not the story's npc */
    if (g_partner_id == id + 1)
        return;
    g_partner_id = id + 1;
    printf("platrevamp: npc %d is walking with the player; remembered so a"
           " session can put them back\n", id);
}

/* Put the npc back, on the first settled frame of a session that came back
 * mid-escort.
 *
 * A scripted partner is a map object the scene marks persistent and whose
 * header row it then hides, so a map load cannot spawn a second copy. On a
 * cartridge the persistent object rides the saved object table. A session has
 * no save, so the object is gone and only the hidden row is left, and the next
 * scene reaches for an npc who is not there. Rebuilt from that same row by
 * local id, which is what the engine's own AddObject command does, and put back
 * on the follow the flag says is still running. */
static void restore_partner(FieldSystem *fs)
{
    extern MapObject *platrevamp_npc_following_object(FieldSystem *fs);
    MapObject *obj;
    int id = g_partner_id - 1;

    if (fs == NULL || fs->saveData == NULL || fs->mapObjMan == NULL
        || fs->location == NULL || g_partner_id <= 0)
        return;
    if (SystemFlag_CheckHasPartner(SaveData_GetVarsFlags(fs->saveData)) != TRUE)
        return;
    if (platrevamp_npc_following_object(fs) != NULL)
        return; /* somebody already is */
    obj = MapObjMan_LocalMapObjByIndex(fs->mapObjMan, id);
    if (obj == NULL) {
        /* Built from the map's own row by hand rather than through
         * MapObjectMan_AddMapObjectFromLocalID, WHICH REFUSES A ROW WHOSE HIDE
         * FLAG IS SET. The scene set that flag on purpose, so that a map load
         * could not spawn a second copy of the npc beside the persistent one it
         * was walking with. We are the copy it was protecting, so its own
         * protection is the only thing in the way. Measured 2026-09-15: the
         * refusal is the `if (!FieldSystem_CheckFlag(fieldSystem, hiddenFlag))`
         * in map_object.c. */
        const ObjectEvent *events = MapHeaderData_GetObjectEvents(fs);
        u32 n = MapHeaderData_GetNumObjectEvents(fs);
        u32 i;

        for (i = 0; i < n && obj == NULL; i++) {
            if (ObjectEvent_GetLocalID(&events[i]) == id)
                obj = MapObjectMan_AddMapObjectFromHeader(
                    fs->mapObjMan, &events[i], fs->location->mapHeaderID);
        }
    }
    if (obj == NULL) {
        /* No such row on this map. The escort has walked somewhere its npc does
         * not exist, and the scene there spawns its own. The id is LEFT ALONE:
         * clearing it here reported a zero, and the server drops a var that
         * goes back to zero, so one map without the row threw away the only
         * record of who was following. */
        return;
    }
    /* On the tile they were left on, not the one their row names. The height
     * comes off the object the row just built, because passing zero puts a
     * body inside the ground on any slope (the same trap snap_avatar carries
     * for the player's own teleport). Written ONCE, here: it is what places a
     * spawn, and it is only writing it every frame that clears END_MOVEMENT
     * and pins an npc to its tile. */
    if (g_partner_x != 0 || g_partner_z != 0) {
        MapObject_SetPosDirFromCoords(obj, g_partner_x, MapObject_GetY(obj),
                                      g_partner_z, g_partner_dir);
        printf("platrevamp: npc %d is walking with the player again, put back at"
               " (%d,%d)\n", id, g_partner_x, g_partner_z);
    } else {
        printf("platrevamp: npc %d is walking with the player again, from the"
               " tile their map names\n", id);
    }
    MapObject_SetFlagIsPersistent(obj, TRUE);
    MapObject_SwitchMovementType(obj, MOVEMENT_TYPE_FOLLOW_PLAYER);
}

/* Put FLAG_HAS_PARTNER where LockAll and item-use read it. The walk is
 * the FOLLOW_PLAYER movement type on the seated MapObject, applied in
 * apply_npcs; this flag is only the engine's "a partner is present".
 *
 * SET ONLY, NEVER CLEARED, and that is the whole of what this function had to
 * learn. The flag has two writers: a server that decides an npc is following
 * and says so on 0x2A, and THE CLIENT'S OWN VM, which is what runs Platinum's
 * partner scenes and sets the flag with the engine's own script command. Only
 * the first of those is in the story store this reads. So a clear branch here
 * does not mean "the server says no partner", it means "the server has not
 * been told about this one", and the answer to that is to leave it alone.
 *
 * It read `want == have` and cleared otherwise until 2026-09-15, and that was
 * invisible for as long as the constant beside it named the wrong flag: it was
 * clearing FLAG_CONTEST_MASTER_COOL, which nothing in a partner scene asks
 * about. Correcting the constant to the engine's real 2401 pointed the same
 * clear at the partner itself, one settled frame after each scene set it, and
 * the scene then ran on with no partner: the npc gone, the follower never
 * stood down because the flag it watches was already back down, and a script
 * command that looks the partner object up dereferenced the NULL it got.
 * Measured from the owner's Windows log the same day: `partner off` at the
 * first settled frame of a session, then `local script 3` asserting and
 * reading 0xC0 off a null pointer, three runs out of three.
 *
 * The VM clears it itself when the scene ends, with the command HG and
 * Platinum both use, which is the writer that actually knows. */
static void apply_local_partner(FieldSystem *fs)
{
    VarsFlags *vf;

    if (fs == NULL || fs->saveData == NULL || g_client == NULL)
        return;
    vf = SaveData_GetVarsFlags(fs->saveData);
    if (!platrevamp_story_flag_is_set(platrevamp_client_story_store(g_client),
                                   MMO_FLAG_HAS_PARTNER))
        return;
    if (VarsFlags_CheckFlag(vf, MMO_FLAG_HAS_PARTNER))
        return;
    VarsFlags_SetFlag(vf, MMO_FLAG_HAS_PARTNER);
    printf("platrevamp: partner on\n");
}

static int npc_seat_index(s64 id)
{
    int i;

    if (id == 0)
        return -1;
    for (i = 0; i < PLATREVAMP_NPC_SEAT_MAX; i++)
        if (g_npc_seat[i].live && g_npc_seat[i].entity_id == id)
            return i;
    return -1;
}

static int npc_store_has(const platrevamp_npc_store *s, s64 id)
{
    int i;

    if (s == NULL || id == 0)
        return 0;
    for (i = 0; i < PLATREVAMP_NPC_MAX; i++)
        if (s->npc[i].live && s->npc[i].entity_id == id)
            return 1;
    return 0;
}

static MapObject *npc_object_by_localid(FieldSystem *fs, int localid)
{
    if (fs == NULL || fs->mapObjMan == NULL || localid < 0)
        return NULL;
    return MapObjMan_LocalMapObjByIndex(fs->mapObjMan, localid);
}

static MapObject *npc_find_existing(FieldSystem *fs, int gfx, int x, int z)
{
    MapObject *obj = NULL;
    MapObject *self = NULL;
    int idx = 0;
    u32 localid;

    if (fs == NULL || fs->mapObjMan == NULL)
        return NULL;
    if (fs->playerAvatar != NULL)
        self = PlayerAvatar_GetMapObject(fs->playerAvatar);
    while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx,
                                             MAP_OBJ_STATUS_0) == TRUE) {
        if (obj == self)
            continue;
        localid = MapObject_GetLocalID(obj);
        if (localid >= PLATREVAMP_ENTITY_LOCALID_BASE
            && localid < PLATREVAMP_NPC_LOCALID_BASE)
            continue;
        if ((int)MapObject_GetGraphicsID(obj) == gfx
            && MapObject_GetX(obj) == x
            && MapObject_GetZ(obj) == z)
            return obj;
    }
    return NULL;
}

static MapObject *npc_seated_object(FieldSystem *fs, s64 id)
{
    int i = npc_seat_index(id);

    if (i < 0)
        return NULL;
    return npc_object_by_localid(fs, g_npc_seat[i].localid);
}

static int npc_seats_any(void)
{
    int i;

    for (i = 0; i < PLATREVAMP_NPC_SEAT_MAX; i++)
        if (g_npc_seat[i].live)
            return 1;
    return 0;
}

static void npc_seat_drop(FieldSystem *fs, int i)
{
    MapObject *obj;

    if (i < 0 || i >= PLATREVAMP_NPC_SEAT_MAX || !g_npc_seat[i].live)
        return;
    obj = npc_object_by_localid(fs, g_npc_seat[i].localid);
    if (obj != NULL) {
        if (g_npc_seat[i].created)
            MapObject_Delete(obj);
        else
            MapObject_SetFlagAndDeleteObject(obj);
    }
    memset(&g_npc_seat[i], 0, sizeof g_npc_seat[i]);
}

/* The decomp's LockAll / ReleaseAll, driven by the server's script lock.
 *
 * A map object's MOVEMENT TYPE is a standing instruction the engine reasserts
 * every frame -- the rival's is MOVEMENT_TYPE_LOOK_WEST -- so the moment a
 * scripted FaceNorth finishes, the type turns him straight back west and he
 * never looks at the PC he is talking about. Retail does not fight that; it
 * suspends it, with a LockAll at the top of the scene and a ReleaseAll at the
 * end, which is these two calls. An applymovement still plays on a paused
 * object, which is the whole point of the pair.
 *
 * The lock the server already sends for the scene is the same bracket, so it
 * is what this follows. */
static int g_objs_paused;

static void apply_script_lock(FieldSystem *fs)
{
    int want;

    if (fs == NULL || fs->mapObjMan == NULL || g_client == NULL)
        return;
    if (!FieldSystem_IsRunningFieldMap(fs)) {
        /* A new map's objects come up unpaused, so the belief has to go with
         * the old ones or the next scene would never pause at all. */
        g_objs_paused = 0;
        return;
    }
    want = platrevamp_client_in_dialog(g_client) ? 1 : 0;
    if (want == g_objs_paused)
        return;
    g_objs_paused = want;
    if (want)
        MapObjectMan_PauseAllMovement(fs->mapObjMan);
    else
        MapObjectMan_UnpauseAllMovement(fs->mapObjMan);
    printf("platrevamp: map objects %s for the scene\n",
           want ? "locked" : "released");
    fflush(stdout);
}

/* Whether a scripted walk owns this npc's tile this frame, so the 0x12 row
 * must not be written onto its map object.
 *
 * A row is where the server last SAID an npc stands, so an object that has
 * drifted off it is normally a reposition (0x13) still to apply. A cutscene
 * walk is the exception: the walk is what moved the object and the row still
 * names the spawn tile, so correcting there teleports the npc back AND clears
 * END_MOVEMENT -- every frame, which restarts the tile step it was in the
 * middle of, so the step never completes, LocalMapObj_CheckAnimationFinished
 * never comes back TRUE and the sequence sits on its first action for the
 * whole scene. That is the rival shaking on the stairs instead of walking in.
 *
 * The tile the row held when the walk began is anchored instead. Corrections
 * stay off while the row still says that, and come back the moment the server
 * names a different tile, which is what a real 0x13 does. */
static int npc_tile_held(int si, const platrevamp_npc *n)
{
    if (platrevamp_script_move_holds(n->entity_id))
        return 1;
    if (si < 0 || !g_npc_seat[si].anchored)
        return 0;
    if (n->x == g_npc_seat[si].anchor_x && n->y == g_npc_seat[si].anchor_y)
        return 1;
    g_npc_seat[si].anchored = 0;
    return 0;
}

/* Seat every npc the 0x12 store holds. A row that matches a map object
 * already on that tile is a bind; one that does not is AddMapObject.
 * FOLLOW_PLAYER switches the movement type so the engine walks them. */
static void apply_npcs(FieldSystem *fs)
{
    const platrevamp_npc_store *store;
    int i, s, used;
    MapObject *obj;
    enum MapHeaderID header;

    if (fs == NULL || fs->mapObjMan == NULL || g_client == NULL)
        return;
    if (!field_ready_for_peers(fs)) {
        /* A SEAT BELONGS TO THE MAP, NOT TO THE FRAME. A dialog box and a menu
         * are child processes, so the field is "not settled" for as long as
         * one is open -- and forgetting the seats there lost which map object
         * each npc was. The next settle then looked for the npc on the tile
         * its 0x12 row still names, found a walker who had left it, and added
         * a SECOND copy: the rival talking to you in the middle of the room
         * while another one of him stands on the stairs he came in by.
         *
         * `fs->task` is NOT that: a field task is what a line of dialog runs
         * as, so clearing on it forgot the seats on every box in the scene.
         * Only a field that is no longer running the map the server seated us
         * on has really lost those objects. */
        if (!FieldSystem_IsRunningFieldMap(fs) || !g_seated) {
            if (npc_seats_any())
                printf("platrevamp: npc seats cleared (map %d, seated %d)\n",
                       FieldSystem_IsRunningFieldMap(fs) ? 1 : 0, g_seated);
            npc_seats_clear();
        }
        return;
    }
    store = platrevamp_client_npcs(g_client);
    if (store == NULL)
        return;
    header = fs->location != NULL
                 ? fs->location->mapHeaderID
                 : (enum MapHeaderID)0;

    for (i = 0; i < PLATREVAMP_NPC_SEAT_MAX; i++) {
        if (!g_npc_seat[i].live)
            continue;
        if (!npc_store_has(store, g_npc_seat[i].entity_id))
            npc_seat_drop(fs, i);
    }

    used = 0;
    for (i = 0; i < PLATREVAMP_NPC_MAX; i++) {
        const platrevamp_npc *n = &store->npc[i];
        int created = 0;
        int localid;
        int si;

        if (!n->live)
            continue;
        si = npc_seat_index(n->entity_id);
        if (si >= 0 && !g_npc_seat[si].anchored
            && platrevamp_script_move_holds(n->entity_id)) {
            g_npc_seat[si].anchored = 1;
            g_npc_seat[si].anchor_x = n->x;
            g_npc_seat[si].anchor_y = n->y;
            printf("platrevamp: npc %lld walking, its tile is its own"
                   " (row says (%d,%d))\n",
                   (long long)n->entity_id, n->x, n->y);
            fflush(stdout);
        }
        obj = (si >= 0) ? npc_object_by_localid(fs, g_npc_seat[si].localid)
                        : NULL;
        if (obj == NULL)
            obj = npc_find_existing(fs, n->graphics_id, n->x, n->y);
        if (obj == NULL) {
            /* A LIVE SEAT ALREADY SAYS THIS NPC HAS AN OBJECT. The field hides
             * its map objects while a message box is up and takes a frame to
             * put them back, so a lookup that comes back empty is routine and
             * is not a reason to mint a second copy -- that is the rival who
             * talks to you in the middle of the room while another one of him
             * stands on the stairs. Wait for the object to come back instead;
             * npc_seat_drop is the only thing that ends a seat. */
            if (si >= 0 && g_npc_seat[si].live)
                continue;
            if (map_objects_free(fs) <= PLATREVAMP_MAP_OBJECT_RESERVE)
                continue;
            obj = MapObjectMan_AddMapObject(fs->mapObjMan, n->x, n->y,
                                            n->facing, n->graphics_id,
                                            n->movement, header);
            if (obj == NULL)
                continue;
            localid = PLATREVAMP_NPC_LOCALID_BASE + used;
            MapObject_SetLocalID(obj, (u32)localid);
            created = 1;
            printf("platrevamp: npc spawn id %lld gfx %d at (%d,%d) dir %d"
                   " movetype %d follow=%d\n",
                   (long long)n->entity_id, n->graphics_id, n->x, n->y,
                   n->facing, n->movement,
                   n->movement == MMO_MOVEMENT_FOLLOW_PLAYER);
            fflush(stdout);
        } else {
            localid = (int)MapObject_GetLocalID(obj);
            if ((MapObject_GetX(obj) != n->x || MapObject_GetZ(obj) != n->y)
                && !npc_tile_held(si, n)) {
                printf("platrevamp: npc %lld corrected (%d,%d) -> (%d,%d)\n",
                       (long long)n->entity_id, MapObject_GetX(obj),
                       MapObject_GetZ(obj), n->x, n->y);
                fflush(stdout);
                MapObject_SetPosDirFromCoords(obj, n->x, 0, n->y, n->facing);
            }
        }
        if ((int)MapObject_GetMovementType(obj) != n->movement
            && !npc_tile_held(si, n)) {
            MapObject_SwitchMovementType(obj, (u32)n->movement);
            if (n->movement == MMO_MOVEMENT_FOLLOW_PLAYER)
                MapObject_SetFlagIsPersistent(obj, TRUE);
        }
        if (si < 0) {
            for (s = 0; s < PLATREVAMP_NPC_SEAT_MAX; s++) {
                if (!g_npc_seat[s].live) {
                    si = s;
                    break;
                }
            }
        }
        if (si >= 0) {
            if (g_npc_seat[si].live)
                created = created || g_npc_seat[si].created;
            g_npc_seat[si].entity_id = n->entity_id;
            g_npc_seat[si].localid = localid;
            g_npc_seat[si].created = created;
            g_npc_seat[si].live = 1;
        }
        used++;
    }
}

/* Put the avatar in the state the server says it is riding, through the
 * engine's own state change.
 *
 * This used to set the state and swap the sprite by hand, and BOTH halves of
 * a mount are more than that. `PlayerAvatar_RequestStateSurf` also builds the
 * surf mount's renderer, and the state seated without one is a player sitting
 * on nothing: the mount never draws, and the engine's own dismount task reads
 * that renderer with no null check (ov5_021E03C8 -> SurfMountRenderer_SetSyncPos),
 * so the first ride ashore killed the process. Measured on Victory Road, and
 * reachable from a plain login: a character stored in the middle of a lake is
 * mounted from the tile under it before anything is drawn.
 *
 * The transition is the engine's own public pair, the one scrcmd, fishing and
 * the bicycle go through, so surfing builds the renderer and walking finishes
 * it.
 * The walking arm redraws Lucas or Dawn; apply_local_body runs straight after
 * and puts the catalog body the player picked back over it.
 *
 * NOT while a field task owns the avatar, and not the moment a scene has just
 * reported where it left us. The engine's own Surf script mounts the player as
 * part of the ride, and the server does not hear about that ride until the
 * scene ends and reports its tile — so a per-frame correction during the script
 * tore the mount off mid-animation and the player rode out onto the water on
 * foot, and one on the first settled frame after it did the same for as long as
 * the round trip took. So a correction waits for the report to be answered --
 * which is the first frame the server's word about the mount is not the word it
 * had when we reported. Both directions need it: a ride ashore dismounts on the
 * client the same way, and without the wait the server put the mount straight
 * back on and left the avatar surfing on dry land, where it will not walk. */
static void apply_local_mount(FieldSystem *fs)
{
    int want, have;

    if (!field_has_avatar(fs) || g_client == NULL)
        return;
    if (!field_settled(fs))
        return;
    /* THIS IS A SURF CORRECTION, NOT A STATE CORRECTION, and the difference is
     * the bicycle. Asking for WALKING whenever the server says "not surfing"
     * meant every OTHER state was corrected away too: a bicycle mounted at
     * frame N was dismounted at N+1 by this, so cycling had never once worked
     * -- the engine's own mount fired, the sprite changed, and this put it
     * straight back. Only the surfing-ness is this function's business; a
     * state that is not surfing and is not meant to be is left where it is. */
    have = PlayerAvatar_GetPlayerState(fs->playerAvatar);
    if ((have == PLAYER_AVATAR_SURFING) == (local_is_surfing() != 0))
        return;
    want = local_is_surfing() ? PLAYER_AVATAR_SURFING : PLAYER_AVATAR_WALKING;
    if (g_local_landing_frames > 0 && local_is_surfing() == g_landing_mount)
        return;
    PlayerAvatar_SetTransitionState(fs->playerAvatar,
                                    want == PLAYER_AVATAR_SURFING
                                        ? PLAYER_TRANSITION_SURFING
                                        : PLAYER_TRANSITION_WALKING);
    PlayerAvatar_RequestChangeState(fs->playerAvatar);
    printf("platrevamp: avatar state %d -> %d\n", have, want);
}

/* Seat the chosen catalog body on the local avatar. GameStartNewSave
 * builds Lucas/Dawn from gender; a SkinSet type >= 512 names the look
 * picked in the lobby. Safe to call every frame.
 *
 * Offline there is no chosen body to seat and no world state to read one
 * from: the client object exists but never connected, so its gender is a
 * zero and platrevamp_client_body_gfx answers Lucas. Measured 2026-09-08 on a
 * girl's offline save -- "local body gfx 97 -> 0", the player watching Lucas
 * walk her game. The engine already built the right avatar out of the save's
 * own TrainerInfo, so with no session this has nothing to add and everything
 * to break. */
static void apply_local_body(FieldSystem *fs)
{
    MapObject *obj;
    int want, have;

    if (!field_has_avatar(fs) || g_client == NULL || !session_configured())
        return;
    /* SURFING IS THE ONLY STATE THAT TAKES THE SPRITE OFF A CHOSEN BODY.
     *
     * A mount owns the sprite while it lasts: a body seated over the surf
     * sprite is a player walking on the water, and the mount's own renderer is
     * read with no null check on the ride ashore (see apply_local_mount above),
     * so it is not a thing to be clever about. The catalog body comes back on
     * its own the moment the mount is cleared, because that is a change too.
     *
     * Every OTHER state used to bail here as well, which meant the body a
     * player picked was silently replaced by Lucas or Dawn for the bicycle,
     * for fishing, for the Poketch and for saving -- the player watched
     * somebody else do it. The engine implements those states as graphics-id
     * swaps (Player_GetSpriteFromStateAndGender), so keeping the body means
     * keeping it against that swap, and the animations the body does not have
     * are dropped one layer down in Billboard_SetAnimNum rather than read off
     * the end of a four-entry table. A run becomes the same facing's walk at
     * the speed the movement action already set; a cast or a hop is simply not
     * played. So the body stays and the animation is what gives way.
     *
     * The avatar's OWN state, not what the server says the player is riding.
     * The engine's Surf script mounts before the server has heard a thing, so
     * asking the server here put Lucas back over the surf sprite for the whole
     * ride. */
    if (PlayerAvatar_GetPlayerState(fs->playerAvatar) == PLAYER_AVATAR_SURFING)
        return;
    obj = PlayerAvatar_GetMapObject(fs->playerAvatar);
    if (obj == NULL)
        return;
    want = platrevamp_client_body_gfx(g_client);
    if (want == mmo_appearance_gender_gfx(s_player_gender >= 0 ? s_player_gender : 0)
        && s_pending_gfx >= 0)
        want = s_pending_gfx;
    /* A composed look has a sheet a state (platrevamp_look.c), and the engine
     * picks it itself through the patched Player_GetSpriteFromStateAndGender
     * on every transition; what is seated here is the walk, and only while
     * the avatar is walking, so a ride or a cast keeps the sheet the engine
     * just chose. A look no package serves is the gender's trainer. */
    if (mmo_appearance_look_of_gfx(want) >= 0) {
        int look = mmo_appearance_look_of_gfx(want);
        int state = PlayerAvatar_GetPlayerState(fs->playerAvatar);

        want = platrevamp_look_state_gfx(look, state);
        if (want < 0)
            want = mmo_appearance_gender_gfx(s_player_gender >= 0 ? s_player_gender : 0);
    }
    have = (int)MapObject_GetGraphicsID(obj);
    if (want == have)
        return;
    /* sub_02061AD4 tears down the old draw first. AB4 alone left Lucas
     * standing on the spawn tile. */
    sub_02061AD4(obj, want);
    printf("platrevamp: local body gfx %d -> %d\n", have,
           (int)MapObject_GetGraphicsID(obj));
}

/* How far the avatar may be moved without reloading the ground under it: half
 * a land-data chunk, which is 32 tiles square. */
#define SEAT_SNAP_TILES 16

/* The server's warp, taken as the engine's own transition.
 *
 * When the warp event on the tile under the player (or the door faced) leads
 * to the map the seat names, the engine's own task for that tile is started
 * -- the one field_control.c would start on the press or the step: a mat's
 * exit (sub_02056C18), a stair's, an escalator's or a door's sliding change
 * (sub_02056BDC with the type the chain there gives it), a warp panel's --
 * so the door swings and the sound plays, and the landing settles the seat.
 * Returns 0 where no such event stands, and the seat reloads the map as it
 * always did; -1 where the event stands but the step onto it is still in
 * flight, and the caller asks again next frame. */
extern void sub_02056BDC(FieldSystem *fs, int header, int warpId, int x, int z, int dir, int type);
extern void sub_02056C18(FieldSystem *fs, int header, int warpId, int x, int z, int dir);
extern void FieldSystem_StartMapChangeWarpTask(FieldSystem *fs, int header, int warpId);

static int engine_transition_to_seat(FieldSystem *fs)
{
    PlayerAvatar *av = fs->playerAvatar;
    const WarpEvent *w;
    MapObject *self;
    u8 b;
    int x, z, idx, dir, hdr, wid, moving;

    if (av == NULL)
        return 0;
    x = PlayerAvatar_GetXPos(av);
    z = PlayerAvatar_GetZPos(av);
    dir = PlayerAvatar_GetFacingDir(av);
    /* The ride's own gate, not MapObject_IsMoving: a step is a movement
     * action (MAP_OBJ_STATUS_4 set until it lands), which IsMoving does not
     * read, and the r1021 log still had the two assertions on every
     * escalator. LocalMapObj_IsAnimationSet is what ov5_021D4A24 asks. */
    self = PlayerAvatar_GetMapObject(av);
    moving = self != NULL && !LocalMapObj_IsAnimationSet(self);
    idx = MapHeaderData_GetIndexOfWarpEventAtPos(fs, x, z);
    if (idx != -1) {
        w = MapHeaderData_GetWarpEventByIndex(fs, idx);
        if (w == NULL || (int)w->destHeaderID != (int)g_seat.mapHeaderID)
            return 0;
        hdr = w->destHeaderID;
        wid = w->destWarpID;
        b = TerrainCollisionManager_GetTileBehavior(fs, x, z);
        /* A stair's and an escalator's departure is a walk the player is
         * given (WALK_SLOW, the ride's 0xa/0xb), and the server's answer to
         * the step onto the tile arrives while that step is still being
         * walked: a map object already has its tile then, so the event is
         * found, but LocalMapObj_IsAnimationSet says no to a moving object
         * and the ride asserts twice and skips itself -- the owner's "it
         * won't always move you along the escalator" (r1018, every
         * escalator in the log). The engine's own check runs at the step's
         * END; so does this one, for the tiles that walk. A mat's exit is a
         * fade and starts whenever. */
        if (TileBehavior_IsWarpStairsEast(b)) {
            if (moving)
                return -1;
            sub_02056BDC(fs, hdr, wid, 0, 0, DIR_EAST, 3);
        } else if (TileBehavior_IsWarpStairsWest(b)) {
            if (moving)
                return -1;
            sub_02056BDC(fs, hdr, wid, 0, 0, DIR_WEST, 3);
        } else if (TileBehavior_IsEscalatorFlipFace(b)) {
            if (moving)
                return -1;
            sub_02056BDC(fs, hdr, wid, 0, 0, dir == DIR_WEST ? DIR_EAST : DIR_WEST, 2);
        } else if (TileBehavior_IsEscalator(b)) {
            if (moving)
                return -1;
            sub_02056BDC(fs, hdr, wid, 0, 0, dir == DIR_WEST ? DIR_WEST : DIR_EAST, 2);
        } else if (TileBehavior_IsWarpEntranceSouth(b) || TileBehavior_IsWarpSouth(b)) {
            sub_02056C18(fs, hdr, wid, 0, 0, DIR_SOUTH);
        } else if (TileBehavior_IsWarpEntranceEast(b) || TileBehavior_IsWarpEast(b)) {
            sub_02056C18(fs, hdr, wid, 0, 0, DIR_EAST);
        } else if (TileBehavior_IsWarpEntranceWest(b) || TileBehavior_IsWarpWest(b)) {
            sub_02056C18(fs, hdr, wid, 0, 0, DIR_WEST);
        } else if (TileBehavior_IsWarpEntranceNorth(b) || TileBehavior_IsWarpNorth(b)) {
            sub_02056C18(fs, hdr, wid, 0, 0, DIR_NORTH);
        } else if (TileBehavior_IsWarpPanel(b)) {
            FieldSystem_StartMapChangeWarpTask(fs, hdr, wid);
        } else {
            return 0;
        }
        printf("platrevamp: the server's warp is the tile's own; the engine"
               " takes it (header %d, tile behaviour 0x%02x)\n", hdr, b);
        return 1;
    }
    /* A door faced, which the engine enters on a press. */
    x += MapObject_GetDxFromDir(dir);
    z += MapObject_GetDzFromDir(dir);
    if (!TileBehavior_IsDoor(TerrainCollisionManager_GetTileBehavior(fs, x, z)))
        return 0;
    idx = MapHeaderData_GetIndexOfWarpEventAtPos(fs, x, z);
    if (idx == -1)
        return 0;
    w = MapHeaderData_GetWarpEventByIndex(fs, idx);
    if (w == NULL || (int)w->destHeaderID != (int)g_seat.mapHeaderID)
        return 0;
    sub_02056BDC(fs, w->destHeaderID, w->destWarpID, 0, 0, dir, 1);
    printf("platrevamp: the server's warp is the door faced; the engine takes it"
           " (header %d)\n", (int)w->destHeaderID);
    return 1;
}

static void finish_seat(FieldSystem *fs);

/*
 * A position correction, waiting for a frame in which obeying it is safe.
 *
 * This is the game client's own shape, ported from its movement controller
 * (`NV0` / `FL1` in the 31914 tree; see mmo/docs/ORIGINS.md). There, a server
 * position for an entity is never applied where it arrives: `AX1` appends it
 * to that entity's queue, `I6` takes at most one item a frame, and only while
 * `bj1()` says the entity is free -- not mid-step, not interpolating, and a
 * beat since the last action it committed. Then `FL1.lf` decides what the
 * item MEANS: a state equal to the one we hold does nothing at all, a move
 * the legality routine refuses turns the entity and leaves it where it is,
 * and only a move that routine accepts moves anything.
 *
 * Applying one where it arrived is what every clamp complaint has been. A
 * correction landing on a step in flight teleports the avatar and cancels the
 * action underneath it, which is what `PlayerAvatar_SetPosDirFromCoords`
 * does; the height goes with it, and from a height the ground is not at every
 * neighbour reads as a cliff.
 *
 * One slot, not a list. The queue there carries scripted movement as well as
 * positions, so it has to keep order; ours carries positions only, and the
 * newest server position supersedes every older one by definition. A second
 * correction arriving before the first is taken replaces it.
 */
static struct {
    int have;
    int x, z, dir;
} g_correct;

/*
 * Whether the tile a correction names is one the player may stand on, which
 * is the port of that controller's `lQ1`: it asks the same questions the
 * local step asks, and a server position that fails them is disbelieved.
 *
 * The engine answers three of the four itself.
 * `TerrainCollisionManager_WillPlayerCollide` is the whole of the height
 * rule (a ground 20 units or more off the height we stand at is a cliff and
 * refuses), the dynamic map features, and the terrain bit, in one call -- the
 * same predicate a walked step goes through. The fourth, another map object
 * standing on the tile, is asked separately because the player's own step
 * asks it separately.
 *
 * Land data that is not resident answers behaviour 0xff and is refused here
 * rather than obeyed: seating the avatar on it is the black overworld with a
 * shadow in it, and the streamer asserting every frame afterwards.
 */
static int correction_is_standable(FieldSystem *fs, int x, int z)
{
    MapObject *self = PlayerAvatar_GetMapObject(fs->playerAvatar);
    const MapObjectManager *man;
    MapObject *on;
    VecFx32 pos;
    s8 vertical = 0;

    if (self == NULL)
        return 0;
    if (!tile_on_this_field(fs, x, z))
        return 0;
    if (TerrainCollisionManager_GetTileBehavior(fs, x, z) == 0xff)
        return 0;
    MapObject_GetPosPtr(self, &pos);
    if (TerrainCollisionManager_WillPlayerCollide(fs, &pos, x, z, &vertical) == TRUE)
        return 0;
    man = MapObject_MapObjectManager(self);
    on = man != NULL ? sub_0206326C(man, x, z, 1) : NULL;
    return on == NULL || on == self;
}

/*
 * Take at most one pending correction, on a frame where taking it is safe.
 * The gate is `bj1()`: the avatar has to have finished the action it is in.
 * `LocalMapObj_IsAnimationSet` is the engine's own test for that -- the same
 * one the seat and the escalator wait on -- and while it says no the
 * correction simply waits, which is the whole of what that controller does
 * with one.
 */
static void drain_correction(FieldSystem *fs)
{
    MapObject *self;
    int x, z, dir, cx, cz, dx, dz;

    if (!g_correct.have || !field_has_avatar(fs))
        return;
    self = PlayerAvatar_GetMapObject(fs->playerAvatar);
    if (self == NULL || !LocalMapObj_IsAnimationSet(self))
        return;

    g_correct.have = 0;
    x = g_correct.x;
    z = g_correct.z;
    dir = g_correct.dir;
    cx = PlayerAvatar_GetXPos(fs->playerAvatar);
    cz = PlayerAvatar_GetZPos(fs->playerAvatar);

    /* A state equal to the one we hold. `FL1.lf` skips its entire move block
     * for this and so does this: turn, and touch nothing else. Most
     * corrections are this one -- one answers the step the server refused,
     * and every step that was in flight when it left earns a duplicate. */
    if (x == cx && z == cz) {
        if (PlayerAvatar_GetFacingDir(fs->playerAvatar) != dir)
            PlayerAvatar_TryFace(fs->playerAvatar, dir);
        if (fs->location != NULL)
            fs->location->faceDirection = dir;
        if (g_have_seat) {
            g_seat.x = x;
            g_seat.z = z;
            g_seat.faceDirection = dir;
        }
        return;
    }

    dx = cx - x;
    dz = cz - z;
    if (dx < 0) dx = -dx;
    if (dz < 0) dz = -dz;

    /* Past the ground this map has loaded. Land data streams around the
     * player and only a map change fetches a new stretch of it, so this is
     * the one case that is a map change rather than a move -- the controller's
     * own `yN0`, which drops the queue and re-seats wholesale instead of
     * walking. Off the matrix entirely there is nothing to load and nowhere
     * to stand: the server has us on another map, so stay somewhere the
     * player can still move and say where we actually are, once. */
    if (dx > SEAT_SNAP_TILES || dz > SEAT_SNAP_TILES) {
        if (!tile_on_this_field(fs, x, z)) {
            int here = fs->location != NULL ? (int)fs->location->mapHeaderID : -1;

            printf("platrevamp: the correction to (%d,%d) is not a tile on this"
                   " map; the server has us somewhere else, so nothing is"
                   " moved\n", x, z);
            if (here >= 0 && g_told_where != here) {
                g_told_where = here;
                report_local_warp(fs, here);
            }
            return;
        }
        printf("platrevamp: the correction to (%d,%d) is %d,%d tiles off, past"
               " the land this map has loaded; the ground is re-loaded rather"
               " than the avatar dropped into it\n", x, z, dx, dz);
        if (g_have_seat) {
            g_seat.x = x;
            g_seat.z = z;
            g_seat.faceDirection = dir;
            g_seat_reload = 1;
            g_seated = 0;
        }
        return;
    }

    /* `lQ1` said no. The controller keeps the position it has and takes only
     * the facing; the server is simply not believed about the tile. This is
     * the refusal that stops a correction walling the player in on open
     * ground, so it also reports where we really are -- the report the two
     * halves need to stop disagreeing, which the game client has no packet
     * for and we do. */
    if (!correction_is_standable(fs, x, z)) {
        int here = fs->location != NULL ? (int)fs->location->mapHeaderID : -1;

        printf("platrevamp: the correction to (%d,%d) is not somewhere this"
               " client can stand; the facing is taken and the position is"
               " not\n", x, z);
        if (PlayerAvatar_GetFacingDir(fs->playerAvatar) != dir)
            PlayerAvatar_TryFace(fs->playerAvatar, dir);
        if (here >= 0 && g_told_where != here) {
            g_told_where = here;
            report_local_warp(fs, here);
        }
        return;
    }

    printf("platrevamp: seated by a correction on (%d,%d) dir %d, %d,%d tiles"
           " from where we stood\n", x, z, dir, dx, dz);
    snap_avatar(fs, x, z, dir);
    if (g_have_seat) {
        g_seat.x = x;
        g_seat.z = z;
        g_seat.faceDirection = dir;
    }
}

/* Load the server's map, or snap the avatar onto its tile if that map
 * is already up. Safe to call every frame: a map change in flight or
 * an already-applied seat is a no-op. */
static void try_apply_seat(FieldSystem *fs)
{
    Location *saved;

    if (g_local_landing_frames > 0)
        g_local_landing_frames--;
    if (g_engine_warp_frames > 0 && --g_engine_warp_frames == 0)
        g_engine_warp_header = -1;
    if (!g_have_seat || g_seated || !field_has_avatar(fs))
        return;
    /* Not into a scene the last session left running. The script seat waits for
     * the same moment (platrevamp_script.c), and moving the player out from under
     * a script whose own flags still say the scene is in progress is the worst
     * of the two halves rather than half of the fix. Both land on the settle. */
    if (platrevamp_scene_orphaned())
        return;

    if ((int)fs->location->mapHeaderID != (int)g_seat.mapHeaderID) {
        if (!field_settled(fs))
            return;
        /* The engine announced this very warp and has not landed yet, so its
         * transition is the one bringing us there and a load started here
         * would be the second one -- the flash the rule above exists to stop.
         * The field is not always unsettled yet when the answer lands: the
         * gate is asked a moment before the task starts, and a seat applied
         * in that gap loaded the map the engine was about to load anyway.
         * The intent ages out, so a warp that never happens still falls
         * through to the load below. */
        if (g_seat_engine && g_engine_warp_frames > 0
            && g_engine_warp_header == (int)g_seat.mapHeaderID)
            return;
        if (g_seat_reload) {
            int taken = engine_transition_to_seat(fs);

            if (taken < 0)
                return; /* the step onto the tile is still being walked */
            if (taken > 0) {
                /* The engine's own task is the map change now; its landing
                 * on the seat's header brings us back here on the
                 * same-header path, which waits for the walk out and
                 * reports where the engine put us (g_seat_engine). */
                g_seat_reload = 0;
                g_seat_engine = 1;
                return;
            }
        }
        saved = FieldOverworldState_GetPlayerLocation(
            SaveData_GetFieldOverworldState(fs->saveData));
        *saved = g_seat;
        g_seat_reload = 0;
        pc_lab_start_map_change(fs, &g_seat);
        printf("platrevamp: loading header %d at (%d,%d)\n",
               (int)g_seat.mapHeaderID, g_seat.x, g_seat.z);
        return;
    }

    if (g_seat_engine) {
        MapObject *self = fs->playerAvatar != NULL
                              ? PlayerAvatar_GetMapObject(fs->playerAvatar) : NULL;

        if (!field_settled(fs) || self == NULL || !LocalMapObj_IsAnimationSet(self))
            return;
        /* Seated first: the report refuses while the seat is pending, and
         * the first cut of this let it refuse in silence, cleared the flag,
         * and fell to the snap below on the next frame -- the player seen
         * riding off an escalator and put back on it, facing the way the
         * server's row said (owner, r1018). The seat IS this landing. */
        g_seat_engine = 0;
        g_seated = 1;
        report_local_warp(fs, (int)fs->location->mapHeaderID);
        finish_seat(fs);
        return;
    }

    /*
     * Same header is not the same ground. A DS overworld map is a stretch of a
     * shared 960x960 plane, and the land data under it is streamed a chunk at a
     * time around wherever the player is standing -- on a map change, which is
     * the only thing that asks for it. Snapping the avatar hundreds of tiles
     * across the same header therefore lands it on ground nobody has loaded:
     * a black void with a shadow in it, and LandDataManager_Tick asserting on
     * a tracked target that teleported, every frame for the rest of the trip.
     * That is what /warp jubilife_city did from inside Jubilife and not from
     * outside it.
     *
     * So a correction is snapped and a journey is a map change. The line
     * between them is half a chunk: a desync is a tile or two, and anything
     * the streamer would have to fetch for is not a desync.
     */
    {
        int dx = PlayerAvatar_GetXPos(fs->playerAvatar) - g_seat.x;
        int dz = PlayerAvatar_GetZPos(fs->playerAvatar) - g_seat.z;

        if (dx < 0) dx = -dx;
        if (dz < 0) dz = -dz;
        /* A warp reloads even at distance zero: the server faded the screen
         * and opened a transition, and only a map change closes both. */
        if (g_seat_reload || dx > SEAT_SNAP_TILES || dz > SEAT_SNAP_TILES) {
            if (!field_settled(fs))
                return;
            saved = FieldOverworldState_GetPlayerLocation(
                SaveData_GetFieldOverworldState(fs->saveData));
            *saved = g_seat;
            g_seat_reload = 0;
            pc_lab_start_map_change(fs, &g_seat);
            printf("platrevamp: re-loading header %d at (%d,%d); %d,%d tiles"
                   " from a warp or past the loaded land\n",
                   (int)g_seat.mapHeaderID, g_seat.x, g_seat.z, dx, dz);
            return;
        }
    }

    if (fs->location->x != g_seat.x || fs->location->z != g_seat.z
        || PlayerAvatar_GetXPos(fs->playerAvatar) != g_seat.x
        || PlayerAvatar_GetZPos(fs->playerAvatar) != g_seat.z)
        snap_avatar(fs, g_seat.x, g_seat.z, g_seat.faceDirection);

    finish_seat(fs);
}

/* The seat is taken: the player stands on the map the server named, by a
 * snap or by the engine's own transition. Everything the map is dressed with
 * once that is true -- the same list either way. */
static void finish_seat(FieldSystem *fs)
{
    g_seated = 1;
    /* A seat is the wholesale re-place, so anything still waiting to be
     * applied belongs to where we were and not to where we are -- the
     * controller drops its queue on one for the same reason (`yN0`). */
    g_correct.have = 0;
    /* Standing where the server says again, so the one report a falling-out
     * gets is armed for the next one. */
    g_told_where = -1;
    /* GameStartNewSave has rolled a trainer id and re-inited the block the
     * name and money live in; write those again. The id it rolled stands
     * until the save-block seat replaces it with this character's own. */
    seat_trainer(fs->saveData);
    seat_badges(fs->saveData);
    platrevamp_bag_mark_dirty();
    platrevamp_bag_sync(fs->saveData, FieldSystem_HasChildProcess(fs));
    apply_local_mount(fs);
    apply_local_body(fs);
    apply_local_strength(fs);
    apply_local_partner(fs);
    apply_npcs(fs);
    apply_script_lock(fs);
    printf("platrevamp: standing on header %d at (%d,%d) dir %d\n",
           (int)fs->location->mapHeaderID,
           PlayerAvatar_GetXPos(fs->playerAvatar),
           PlayerAvatar_GetZPos(fs->playerAvatar),
           PlayerAvatar_GetFacingDir(fs->playerAvatar));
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
static void report_peers(uint64_t frame);

static void draw_labels(uint64_t frame)
{
    FieldSystem *fs = pc_lab_field_system();
    int slot;

    /* The map going away clears the plates; a field task only holds them.
     * avatar_live() is the reason the labels cannot simply be re-projected
     * under a task: its lookup fails while the objects are unsettled and it
     * forgets the avatar it was asked about, so every peer would be dropped by
     * one line of dialog. Nothing moves under a task anyway. */
    if (fs == NULL || !FieldSystem_IsRunningFieldMap(fs)) {
        platrevamp_label_frame(frame);
        return;
    }
    if (!field_settled(fs)) {
        platrevamp_label_hold(frame);
        return;
    }
    platrevamp_label_frame(frame);

    for (slot = 0; slot < PLATREVAMP_ENTITY_NETID_CEIL; slot++) {
        if (!avatar_live(fs, slot))
            continue;
        platrevamp_label_draw_for(slot, PlayerAvatar_GetMapObject(g_avatars[slot]));
    }

    report_peers(frame);
}

/* Where each peer is, said three ways, once a second under
 * PLATREVAMP_PEER_REPORT=1: the tile the model holds for them, the tile their
 * avatar is actually standing on, and the local player's own. A peer drawn one
 * tile from where the wire puts them is the difference between the first two,
 * and no screenshot can tell them apart. */
static void report_peers(uint64_t frame)
{
    static int on = -1;
    FieldSystem *fs;
    platrevamp_event evs[PLATREVAMP_ENTITY_NETID_CEIL];
    int n, i, slot;

    if (on < 0) {
        const char *e = getenv("PLATREVAMP_PEER_REPORT");
        on = (e != NULL && e[0] != '\0' && e[0] != '0');
    }
    if (!on || (frame % 60) != 0 || g_client == NULL)
        return;
    fs = pc_lab_field_system();
    if (fs == NULL || !field_settled(fs))
        return;

    n = platrevamp_client_live_entities(g_client, evs, PLATREVAMP_ENTITY_NETID_CEIL);
    for (i = 0; i < n; i++) {
        slot = evs[i].entity.slot;
        if (slot < 0 || slot >= PLATREVAMP_ENTITY_NETID_CEIL)
            continue;
        printf("platrevamp: peer slot %d \"%s\" model (%d,%d) dir %d, avatar ",
               slot, evs[i].entity.name, evs[i].entity.x, evs[i].entity.z,
               evs[i].entity.dir);
        if (avatar_live(fs, slot))
            printf("(%d,%d) dir %d", PlayerAvatar_GetXPos(g_avatars[slot]),
                   PlayerAvatar_GetZPos(g_avatars[slot]),
                   PlayerAvatar_GetFacingDir(g_avatars[slot]));
        else
            printf("none");
        if (fs->playerAvatar != NULL)
            printf(", self (%d,%d) dir %d",
                   PlayerAvatar_GetXPos(fs->playerAvatar),
                   PlayerAvatar_GetZPos(fs->playerAvatar),
                   PlayerAvatar_GetFacingDir(fs->playerAvatar));
        printf("\n");
    }
    fflush(stdout);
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
    extern u32 platrevamp_main_task_capacity(void);

    fprintf(stderr,
            "platrevamp: pools -- map objects %d built, anims %d asked,"
            " textures %d asked, tasks %u asked\n",
            MapObjectMan_GetMaxObjects(fs->mapObjMan),
            platrevamp_overworld_anim_capacity(),
            platrevamp_texture_slot_capacity(),
            (unsigned)platrevamp_main_task_capacity());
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
/* The movement action a peer crosses a tile with, given the pace the model
 * timed the step at. The engine's own remote-player renderer does exactly this
 * (comm_player_manager.c:1034): a running peer is drawn with the run key held,
 * which is what turns a fast walk into MOVEMENT_ACTION_RUN, and the action's
 * own frame count then matches the model's timer -- four frames for a run,
 * eight for a walk. Draw every peer walking, as this did, and a peer who runs
 * is animated slower than they are moving and their walk cycle is cut off
 * mid-stride every tile.
 *
 * `pad` is in/out: the run key is part of the answer. */
static int peer_action_speed(int speed, u16 *pad)
{
    switch (speed) {
    case PLATREVAMP_ENTITY_SPEED_RUN:
        *pad |= PAD_BUTTON_B;
        return PLAYER_ACTION_SPEED_NORMAL;
    case PLATREVAMP_ENTITY_SPEED_WALK:
        return PLAYER_ACTION_SPEED_SLOWER;
    case PLATREVAMP_ENTITY_SPEED_SLOW:
        return PLAYER_ACTION_SPEED_NOT_MOVING;
    default:
        return PLAYER_ACTION_SPEED_FAST;
    }
}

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
 * what says so if four turns out to be too few. PLATREVAMP_MAP_OBJECT_RESERVE
 * is defined with the npc seat table, so apply_npcs can see it. */

/* ------------------------------------------------------------------ *
 *  A peer's follower
 * ------------------------------------------------------------------ */

/* The fourth local-id band. 0x100 is the remote avatars, 0x200 the npcs, 0x300
 * our own follower; a peer's is one per slot above those. */
#define PLATREVAMP_PEER_FOLLOW_LOCALID_BASE 0x400

/* HOW MANY OF THEM MAY DRAW AT ONCE, and it is the texture pool that decides.
 *
 * Twelve remote players cost the overworld's texture pool TWO slots, because a
 * crowd wears one of two trainer models and the pool is keyed by graphics id
 * (platrevamp_crowd.c). Twelve of their followers cost up to TWELVE, because no
 * two players are carrying the same Pokemon. The pool is 32 and the map keeps
 * `preload + 3` of it, so a map with twenty preloaded people leaves nine for
 * everybody else -- which is where this eight comes from. It is a ceiling on
 * the number DRAWN, not on the number known: the thirteenth peer still walks,
 * with nobody behind them.
 *
 * PLATREVAMP_FOLLOWER_NO_CULL takes it off, which is how the suite reaches the
 * pool's own limit on purpose. Through platrevamp_dev_env, because a trap a test
 * wants is not one a player may ask for. */
#define PLATREVAMP_PEER_FOLLOWERS_DRAWN 8

/* And the object table. A follower is refused BEFORE a player is: a crowd of
 * twelve where the last four walk alone is a working game, and one where the
 * thirteenth object writes through a NULL is not. The reserve it is held to is
 * the crowd's own plus room for every player who could still arrive, so the
 * followers give way while there are still seats for people. */
#define PLATREVAMP_FOLLOWER_OBJECT_RESERVE \
    (PLATREVAMP_MAP_OBJECT_RESERVE + PLATREVAMP_ENTITY_NETID_CEIL)

static int g_peer_follow_gfx[PLATREVAMP_ENTITY_NETID_CEIL];   /* 0 = none seated */

/* The tiles a peer has left that its follower has not walked onto yet, oldest
 * first. A peer who walks steadily sends a step every walk's length, so one
 * arriving a frame before the follower's walk ends is the ordinary case, not a
 * burst -- and a running peer does it every step. */
#define PEER_FOLLOW_TRAIL 4
static struct {
    int x[PEER_FOLLOW_TRAIL], z[PEER_FOLLOW_TRAIL], speed[PEER_FOLLOW_TRAIL];
    int n;
} g_peer_follow_trail[PLATREVAMP_ENTITY_NETID_CEIL];

static MapObject *peer_follower(FieldSystem *fs, int slot)
{
    return MapObjMan_LocalMapObjByIndex(fs->mapObjMan,
                                        PLATREVAMP_PEER_FOLLOW_LOCALID_BASE + slot);
}

static int peer_followers_drawn(FieldSystem *fs)
{
    int i, n = 0;

    for (i = 0; i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
        if (peer_follower(fs, i) != NULL)
            n++;
    }
    return n;
}

static void peer_follower_drop(FieldSystem *fs, int slot)
{
    MapObject *obj = peer_follower(fs, slot);

    if (obj != NULL)
        MapObject_Delete(obj);
    g_peer_follow_gfx[slot] = 0;
    g_peer_follow_trail[slot].n = 0;
}

/* Seat, or re-seat, the Pokemon behind one peer, on the tile the peer is
 * standing on. It starts underfoot for the same reason ours does: the first
 * step it takes is onto the tile the peer has just left, so a follower that
 * starts under them is one that starts correctly rather than one placed behind
 * a facing we would have to guess. */
static void peer_follower_seat(FieldSystem *fs, int slot, int x, int z,
                               int dir, int gfx, enum MapHeaderID header)
{
    MapObject *obj;

    peer_follower_drop(fs, slot);

    if (platrevamp_dev_env("PLATREVAMP_FOLLOWER_NO_CULL") == NULL) {
        if (peer_followers_drawn(fs) >= PLATREVAMP_PEER_FOLLOWERS_DRAWN) {
            static int said;

            if (!said) {
                said = 1;
                printf("platrevamp: %d peer followers are drawn already -- the"
                       " next players walk alone\n",
                       PLATREVAMP_PEER_FOLLOWERS_DRAWN);
                fflush(stdout);
            }
            return;
        }
        if (map_objects_free(fs) <= PLATREVAMP_FOLLOWER_OBJECT_RESERVE) {
            static int said;

            if (!said) {
                said = 1;
                printf("platrevamp: the map's object table is down to %d free --"
                       " peer followers give way to players\n",
                       map_objects_free(fs));
                fflush(stdout);
            }
            return;
        }
    }

    /* MOVEMENT_TYPE_NONE, and that is the load-bearing line of this whole
     * half: MOVEMENT_TYPE_FOLLOW_PLAYER follows the LOCAL avatar
     * (MapObjectMan_GetPlayerMapObject), so a peer's follower given that type
     * walks behind the wrong trainer. Its rule is the same rule with the
     * target swapped, and the swap lives in peer_follower_step below. */
    obj = MapObjectMan_AddMapObject(fs->mapObjMan, x, z, dir, (u32)gfx,
                                    MOVEMENT_TYPE_NONE, header);
    if (obj == NULL)
        return;
    MapObject_SetLocalID(obj, (u32)(PLATREVAMP_PEER_FOLLOW_LOCALID_BASE + slot));
    g_peer_follow_gfx[slot] = gfx;
    printf("platrevamp: peer slot %d walks with gfx %d\n", slot, gfx);
    fflush(stdout);
}

/* One step of a peer's follower: onto the tile the peer was standing on before
 * this step, at the pace the peer took it.
 *
 * `was_x`/`was_z` are read off the peer's own map object BEFORE the step is
 * applied, which is the whole of the rule -- HeartGold's own move task
 * (sub_02069D8C) watches the player's PREVIOUS tile and this watches the
 * peer's. A follower that is somehow not next to that tile is set down on it
 * rather than walked, because a walk action only ever crosses one tile and a
 * peer who ran, warped or was corrected leaves a gap no single step closes. */
static void peer_follower_walk(MapObject *obj, int was_x, int was_z, int speed)
{
    int fx, fz, dx, dz, dir, action;

    fx = MapObject_GetX(obj);
    fz = MapObject_GetZ(obj);
    dx = was_x - fx;
    dz = was_z - fz;
    if (dx == 0 && dz == 0)
        return;

    if ((dx != 0 && dz != 0) || dx < -1 || dx > 1 || dz < -1 || dz > 1) {
        MapObject_SetPosDirFromCoords(obj, was_x, 0, was_z,
                                      MapObject_GetFacingDir(obj));
        return;
    }

    if (dz < 0)
        dir = DIR_NORTH;
    else if (dz > 0)
        dir = DIR_SOUTH;
    else if (dx < 0)
        dir = DIR_WEST;
    else
        dir = DIR_EAST;

    /* The same three paces the crowd draws a player with, so a follower keeps
     * station with the trainer instead of arriving a beat late or early. */
    switch (speed) {
    case PLATREVAMP_ENTITY_SPEED_FASTEST:
    case PLATREVAMP_ENTITY_SPEED_RUN:
        action = MOVEMENT_ACTION_RUN_NORTH + dir;
        break;
    case PLATREVAMP_ENTITY_SPEED_SLOW:
        action = MOVEMENT_ACTION_WALK_SLOW_NORTH + dir;
        break;
    default:
        action = MOVEMENT_ACTION_WALK_NORMAL_NORTH + dir;
        break;
    }
    LocalMapObj_SetAnimationCode(obj, (enum MovementAction)action);
}

/* WAIT FOR THE LAST STEP TO LAND. LocalMapObj_SetAnimationCode starts a new
 * action wherever the object is: the tile it was walking to is already its
 * tile, but the drawn position is part of the way there and the new walk sets
 * off from THAT point. Every early step left the follower a little further
 * behind its own tile, until it was drawn between rows and a beat off its
 * trainer -- which is what a crowd of them looked like. So a step only lays
 * the tile the peer left on the follower's trail, and peer_followers_pump
 * walks the trail one tile at a time, each the frame the last walk ended.
 * Two or more tiles behind, it runs to catch up; a trail longer than this
 * holds (a burst after a stall) is closed by setting it down on the newest. */
static void peer_follower_step(FieldSystem *fs, int slot, int was_x, int was_z,
                               int speed)
{
    int n;

    (void)fs;
    n = g_peer_follow_trail[slot].n;
    if (n == PEER_FOLLOW_TRAIL) {
        memmove(&g_peer_follow_trail[slot].x[0], &g_peer_follow_trail[slot].x[1],
                sizeof(int) * (PEER_FOLLOW_TRAIL - 1));
        memmove(&g_peer_follow_trail[slot].z[0], &g_peer_follow_trail[slot].z[1],
                sizeof(int) * (PEER_FOLLOW_TRAIL - 1));
        memmove(&g_peer_follow_trail[slot].speed[0], &g_peer_follow_trail[slot].speed[1],
                sizeof(int) * (PEER_FOLLOW_TRAIL - 1));
        n--;
    }
    g_peer_follow_trail[slot].x[n] = was_x;
    g_peer_follow_trail[slot].z[n] = was_z;
    g_peer_follow_trail[slot].speed[n] = speed;
    g_peer_follow_trail[slot].n = n + 1;
}

/* Each follower's next tile off its trail, the frame its walk has ended. */
static void peer_followers_pump(FieldSystem *fs)
{
    int i;

    if (fs == NULL || fs->mapObjMan == NULL)
        return;
    for (i = 0; i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
        MapObject *obj;
        int x, z, speed, n;

        n = g_peer_follow_trail[i].n;
        if (n == 0)
            continue;
        obj = peer_follower(fs, i);
        if (obj == NULL) {
            g_peer_follow_trail[i].n = 0;
            continue;
        }
        if (!LocalMapObj_CheckAnimationFinished(obj))
            continue;
        if (n == PEER_FOLLOW_TRAIL) {
            /* Too far behind to walk it: on to the newest, and the trail starts over. */
            x = g_peer_follow_trail[i].x[n - 1];
            z = g_peer_follow_trail[i].z[n - 1];
            g_peer_follow_trail[i].n = 0;
            MapObject_SetPosDirFromCoords(obj, x, 0, z, MapObject_GetFacingDir(obj));
            continue;
        }
        x = g_peer_follow_trail[i].x[0];
        z = g_peer_follow_trail[i].z[0];
        speed = n > 1 ? PLATREVAMP_ENTITY_SPEED_RUN : g_peer_follow_trail[i].speed[0];
        memmove(&g_peer_follow_trail[i].x[0], &g_peer_follow_trail[i].x[1],
                sizeof(int) * (PEER_FOLLOW_TRAIL - 1));
        memmove(&g_peer_follow_trail[i].z[0], &g_peer_follow_trail[i].z[1],
                sizeof(int) * (PEER_FOLLOW_TRAIL - 1));
        memmove(&g_peer_follow_trail[i].speed[0], &g_peer_follow_trail[i].speed[1],
                sizeof(int) * (PEER_FOLLOW_TRAIL - 1));
        g_peer_follow_trail[i].n = n - 1;
        peer_follower_walk(obj, x, z, speed);
    }
}

/* Every peer's follower forgotten, for a map change or a session that ended.
 * The objects go with the table; only the bookkeeping is ours to clear. */
static void peer_followers_forget(void)
{
    memset(g_peer_follow_gfx, 0, sizeof g_peer_follow_gfx);
    memset(g_peer_follow_trail, 0, sizeof g_peer_follow_trail);
}

static int body_admit(FieldSystem *fs, int slot, int gfx);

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
         * seen work. Through platrevamp_dev_env, because the trap a test wants to
         * reach on purpose is the crash a player must not be able to ask for. */
        if (platrevamp_dev_env("PLATREVAMP_CROWD_NO_CULL") == NULL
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

        g_body_queued[slot] = 0;
        g_body_catalog[slot] = 0;
        g_follow_queued[slot] = 0;
        av = PlayerAvatar_New(fs->mapObjMan, ev->entity.x, ev->entity.z,
                              ev->entity.dir, 0x0, ev->entity.gender,
                              ev->entity.version, NULL);
        if (av == NULL)
            break;
        MapObject_SetLocalID(PlayerAvatar_GetMapObject(av), (u32)ev->entity.localid);
        g_avatars[slot] = av;
        platrevamp_label_set(slot, ev->entity.name);
        printf("platrevamp: named slot %d \"%s\"\n", slot,
               ev->entity.name[0] != '\0' ? ev->entity.name : "?");
        fflush(stdout);
        peer_follower_drop(fs, slot);
        g_follow_queued[slot] = ev->entity.has_follower
                                    ? ev->entity.follower_gfx + 1 : 0;
        {
            MapObject *obj = PlayerAvatar_GetMapObject(av);
            u32 before = MapObject_GetGraphicsID(obj);
            /* Always seated, body or not: PlayerAvatar_New asked the patched
             * Player_GetSpriteFromStateAndGender, which answers the LOCAL
             * look for the local gender, so a peer of our gender with no
             * body of their own was built wearing our look. Their own walk
             * -- a look the package serves, or the gender's trainer -- is
             * what goes on. */
            int want = ev->entity.has_body
                           ? platrevamp_look_body_gfx(ev->entity.gfx, ev->entity.gender)
                           : mmo_appearance_gender_gfx(ev->entity.gender);
            const char *fg = platrevamp_dev_env("PLATREVAMP_FAKE_GFX");

            /* PLATREVAMP_FAKE_GFX=N applies one id to the whole crowd; a
             * comma-list cycles. A body on the event wins. */
            if (!ev->entity.has_body && fg != NULL && fg[0] != '\0') {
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
            g_body_catalog[slot] = 0;
            if (want >= 0 && want != mmo_appearance_gender_gfx(ev->entity.gender)) {
                if (!body_admit(fs, slot, want)) {
                    printf("platrevamp: slot %d wears its trainer, not body gfx %d"
                           " -- %d different bodies are worn already\n",
                           slot, want, PLATREVAMP_BODIES_DISTINCT_MAX);
                    want = mmo_appearance_gender_gfx(ev->entity.gender);
                } else {
                    g_body_catalog[slot] = 1;
                }
            }
            if (want >= 0 && (u32)want != before) {
                g_body_queued[slot] = want + 1;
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
        int action;

        int was_x, was_z;

        if (!avatar_live(fs, slot))
            break;
        av = g_avatars[slot];
        /* Read BEFORE the step: the tile the peer is about to leave is the one
         * its follower steps onto. */
        was_x = PlayerAvatar_GetXPos(av);
        was_z = PlayerAvatar_GetZPos(av);
        pad = pad_from_dir(ev->entity.dir);
        action = peer_action_speed(ev->entity.speed, &pad);
        /* collision 0 — the normal-step call from CommPlayer_MoveClient. The
         * action both animates and advances the MapObject one tile, keeping the
         * drawn avatar on the model's tile. Running is asked for so that the run
         * key the pace put in the pad is read. */
        anim = PlayerAvatar_GetMovementActionAnimCode(av, pad, pad, action, 1, 0);
        if (anim != 0xff)
            PlayerAvatar_SetMapObjMovement(av, (enum MovementAction)anim, 1);
        peer_follower_step(fs, slot, was_x, was_z, ev->entity.speed);
        break;
    }
    case PLATREVAMP_EV_ENTITY_PLACE: {
        platrevamp_event seat = *ev;

        if (!avatar_live(fs, slot))
            break;
        /* Seated afresh rather than written onto the live object: a position
         * write passes y = 0 and leaves the avatar standing at height zero
         * wherever the ground is, and it clears the step the object is in the
         * middle of. The spawn path asks the map for the height and is already
         * the one that replaces an avatar in a slot. */
        printf("platrevamp: peer slot %d set down at (%d,%d)\n",
               slot, ev->entity.x, ev->entity.z);
        fflush(stdout);
        seat.kind = PLATREVAMP_EV_ENTITY_SPAWN;
        apply_entity_event(fs, &seat);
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
        peer_follower_drop(fs, slot);
        platrevamp_label_clear(slot);
        g_body_queued[slot] = 0;
        g_body_catalog[slot] = 0;
        g_follow_queued[slot] = 0;
        break;
    }
    default:
        break;
    }
}

/* Whether another live peer wears `gfx`, and has for long enough that its
 * sheet has landed (settled) or at all. */
static int body_worn_elsewhere(FieldSystem *fs, int slot, int gfx, int settled)
{
    int i;

    for (i = 0; i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
        if (i == slot || g_body_queued[i] != 0 || !avatar_live(fs, i))
            continue;
        if ((int)MapObject_GetGraphicsID(PlayerAvatar_GetMapObject(g_avatars[i]))
            != gfx)
            continue;
        if (!settled || g_body_frame - g_body_worn_at[i] >= 2u)
            return 1;
    }
    return 0;
}

/* Whether `slot` may put on catalog body `gfx`: one already worn or waiting
 * elsewhere costs nothing, a new one only while fewer than the cap are. */
static int body_admit(FieldSystem *fs, int slot, int gfx)
{
    int seen[PLATREVAMP_BODIES_DISTINCT_MAX];
    int n = 0, i, j;

    for (i = 0; i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
        int g;

        if (i == slot || !g_body_catalog[i] || !avatar_live(fs, i))
            continue;
        g = g_body_queued[i] != 0
                ? g_body_queued[i] - 1
                : (int)MapObject_GetGraphicsID(PlayerAvatar_GetMapObject(g_avatars[i]));
        if (g == gfx)
            return 1;
        for (j = 0; j < n && seen[j] != g; j++)
            ;
        if (j == n && n < PLATREVAMP_BODIES_DISTINCT_MAX)
            seen[n++] = g;
    }
    return n < PLATREVAMP_BODIES_DISTINCT_MAX;
}

/* Put on the bodies that are waiting, PLATREVAMP_BODY_LOADS_PER_FRAME new
 * sheets a frame and any number already landed. */
static void body_swap_pump(FieldSystem *fs)
{
    int i, loads = 0;

    g_body_frame++;
    if (fs == NULL || !field_settled(fs) || fs->task != NULL
        || FieldSystem_HasChildProcess(fs))
        return;
    for (i = 0; i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
        MapObject *obj;
        int gfx;
        u32 before;

        if (g_body_queued[i] == 0)
            continue;
        if (!avatar_live(fs, i)) {
            g_body_queued[i] = 0;
            continue;
        }
        gfx = g_body_queued[i] - 1;
        if (!body_worn_elsewhere(fs, i, gfx, 1)) {
            if (loads >= PLATREVAMP_BODY_LOADS_PER_FRAME)
                continue;
            loads++;
        }
        obj = PlayerAvatar_GetMapObject(g_avatars[i]);
        before = MapObject_GetGraphicsID(obj);
        g_body_queued[i] = 0;
        sub_02061AD4(obj, gfx);
        g_body_worn_at[i] = g_body_frame;
        printf("platrevamp: appearance slot %d gfx %u -> %u (live=%d)\n",
               i, before, MapObject_GetGraphicsID(obj), avatar_live(fs, i));
        fflush(stdout);
    }
    for (i = 0; i < PLATREVAMP_ENTITY_NETID_CEIL; i++) {
        PlayerAvatar *av;
        int gfx, j, landed = 0;

        if (g_follow_queued[i] == 0)
            continue;
        if (!avatar_live(fs, i)) {
            g_follow_queued[i] = 0;
            continue;
        }
        gfx = g_follow_queued[i] - 1;
        for (j = 0; j < PLATREVAMP_ENTITY_NETID_CEIL && !landed; j++)
            landed = j != i && g_peer_follow_gfx[j] == gfx
                     && peer_follower(fs, j) != NULL;
        if (!landed) {
            if (loads >= PLATREVAMP_BODY_LOADS_PER_FRAME)
                continue;
            loads++;
        }
        g_follow_queued[i] = 0;
        av = g_avatars[i];
        peer_follower_seat(fs, i, PlayerAvatar_GetXPos(av),
                           PlayerAvatar_GetZPos(av), PlayerAvatar_GetFacingDir(av),
                           gfx, fs->location != NULL
                                    ? fs->location->mapHeaderID
                                    : (enum MapHeaderID)0);
    }
}

/* Seat every peer the model already holds. Spawn events that arrived while
 * the field was down were drained and dropped; the model kept them. Called
 * on the first settled frame so a join-burst LoadEntity still becomes an
 * avatar and a nameplate. Slots that already have a live avatar are left
 * alone — this frame's own SPAWN events still go through apply_entity_event. */
/* A step the engine refused is a peer who never arrives.
 *
 * PlayerAvatar_SetMapObjMovement does nothing while the avatar is still walking
 * the tile before, so two steps closer together than one walk cycle -- which is
 * what a peer at a full run, or one whose packets arrived in a burst, sends --
 * lose the second one. Nothing gave it back: the model holds the new tile, the
 * avatar keeps the old one, and the player is drawn a tile from where they are
 * for as long as they stand still. Measured on a live pair standing three tiles
 * apart: both clients reported model (109,879) against avatar (108,879), each
 * agreeing with the other's own position, so it was the avatar that was behind
 * and not the model that was wrong.
 *
 * So the two are compared every settled frame. An avatar that is behind and not
 * mid-step is walked one tile towards where the model has it, which reads as the
 * player finishing their step; one that is further out than a walk can close --
 * a burst, a stall, a warp -- is set down there, because a peer sliding through
 * four tiles of scenery is worse than a peer appearing at their tile. Nothing is
 * written while the object is moving, which is the whole reason a position write
 * per frame is a wedge (SETTLED: a 0x12 row is a spawn, not a live position). */
/* Tiles of gap a peer is walked across rather than set down at. Four is two
 * corners' worth: enough that a burst of steps or a corner is walked, short
 * enough that a warp does not become a sprint through the scenery. */
#define PEER_CATCHUP_SNAP 4

static void catch_up_peers(FieldSystem *fs)
{
    platrevamp_event evs[PLATREVAMP_ENTITY_NETID_CEIL];
    int n, i;

    if (fs == NULL || g_client == NULL || !field_ready_for_peers(fs))
        return;
    /* Under a task or a child process the field does not tick its objects at
     * all, so a correction now would land on a frozen avatar. */
    if (fs->task != NULL || FieldSystem_HasChildProcess(fs))
        return;

    n = platrevamp_client_live_entities(g_client, evs, PLATREVAMP_ENTITY_NETID_CEIL);
    for (i = 0; i < n; i++) {
        int slot = evs[i].entity.slot;
        PlayerAvatar *av;
        MapObject *obj;
        int ax, az, dx, dz, dir, behind, action;
        u16 pad;
        u32 anim;

        if (slot < 0 || slot >= PLATREVAMP_ENTITY_NETID_CEIL)
            continue;
        if (!avatar_live(fs, slot))
            continue;
        av = g_avatars[slot];
        obj = PlayerAvatar_GetMapObject(av);
        if (obj == NULL || MapObject_IsMoving(obj))
            continue;

        ax = PlayerAvatar_GetXPos(av);
        az = PlayerAvatar_GetZPos(av);
        dx = evs[i].entity.x - ax;
        dz = evs[i].entity.z - az;

        if (dx == 0 && dz == 0) {
            if (PlayerAvatar_GetFacingDir(av) != evs[i].entity.dir)
                PlayerAvatar_TryFace(av, evs[i].entity.dir);
            continue;
        }

        /* Walking is the answer for anything a walk can close, and rounding a
         * corner is the ordinary case of being two behind -- one on each axis.
         * Setting a peer down for that pops them across a tile in view of
         * someone standing next to them, which is a worse picture than the one
         * it fixes. Only a gap no plausible run of steps explains -- a burst
         * after a stall, a warp -- is set down. */
        if (dx * dx + dz * dz > PEER_CATCHUP_SNAP * PEER_CATCHUP_SNAP) {
            platrevamp_event seat = evs[i];

            /* Seated afresh rather than moved. PlayerAvatar_SetPosDirFromCoords
             * passes y = 0 to MapObject_SetPosDirFromCoords, so an avatar
             * written that way stands at height zero wherever the ground
             * actually is -- which drew a peer sunk into the road, a sliver of
             * hair where a person should be. PlayerAvatar_New asks the map for
             * the height, and the spawn path is already the one that replaces
             * an avatar in a slot. */
            printf("platrevamp: peer slot %d re-seated at (%d,%d) from (%d,%d)\n",
                   slot, evs[i].entity.x, evs[i].entity.z, ax, az);
            fflush(stdout);
            seat.kind = PLATREVAMP_EV_ENTITY_SPAWN;
            apply_entity_event(fs, &seat);
            continue;
        }

        /* More than one tile behind the model is the same catching-up the model
         * itself runs to close, so the avatar closes it at the same pace rather
         * than strolling further behind every frame. */
        behind = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);

        /* One axis at a time, the long one first, so a diagonal catch-up walks
         * the way a person would rather than zig-zagging. */
        if (dx != 0 && (dz == 0 || (dx < 0 ? -dx : dx) >= (dz < 0 ? -dz : dz)))
            dz = 0;
        else
            dx = 0;

        dir = dx > 0 ? PLATREVAMP_DIR_EAST
            : dx < 0 ? PLATREVAMP_DIR_WEST
            : dz > 0 ? PLATREVAMP_DIR_SOUTH
                     : PLATREVAMP_DIR_NORTH;
        pad = pad_from_dir(dir);
        action = peer_action_speed(behind > 1 ? PLATREVAMP_ENTITY_SPEED_RUN
                                              : evs[i].entity.speed,
                                   &pad);
        anim = PlayerAvatar_GetMovementActionAnimCode(av, pad, pad, action, 1, 0);
        if (anim != 0xff)
            PlayerAvatar_SetMapObjMovement(av, (enum MovementAction)anim, 1);
    }
}

static void apply_live_entities(FieldSystem *fs)
{
    platrevamp_event evs[PLATREVAMP_ENTITY_NETID_CEIL];
    int n, i, seated = 0;

    if (g_client == NULL || fs == NULL)
        return;
    n = platrevamp_client_live_entities(g_client, evs, PLATREVAMP_ENTITY_NETID_CEIL);
    for (i = 0; i < n; i++) {
        if (avatar_live(fs, evs[i].entity.slot))
            continue;
        apply_entity_event(fs, &evs[i]);
        seated++;
    }
    if (n > 0 || seated > 0) {
        printf("platrevamp: field up with %d remote player(s), seated %d\n",
               n, seated);
        fflush(stdout);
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
    /* A synthetic peer walks: zeroed memory is the engine's fastest
     * pace, not its ordinary one. */
    ev.entity.speed = PLATREVAMP_ENTITY_SPEED_WALK;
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
            if (g_fake_followers) {
                ev.entity.has_follower = 1;
                ev.entity.follower_gfx = mmo_follower_gfx_base() + i;
            }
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
        /* A synthetic peer walks: zeroed memory is the engine's fastest
         * pace, not its ordinary one. */
        ev.entity.speed = PLATREVAMP_ENTITY_SPEED_WALK;
        ev.entity.slot = i;
        ev.entity.localid = PLATREVAMP_ENTITY_LOCALID_BASE + i;
        ev.entity.dir = (phase & 1) ? DIR_SOUTH : DIR_NORTH;
        apply_entity_event(fs, &ev);
    }
    phase++;
}

/*
 * THE GAME, STOPPED WHERE IT STANDS, at the platform's word.
 *
 * A handheld takes the app away without asking: the player answers a message,
 * the screen locks, something else comes to the front. The window goes with
 * it, but the engine's loop does not -- it keeps walking the character, keeps
 * mixing sound into a ring nobody is draining and keeps four cores warm behind
 * a surface that is gone. Offline that is nothing but harm, so the host asks
 * for the loop to stand still and the next frame stops here, before it has
 * done anything, and carries on from the same place when the app comes back.
 *
 * ONLY OFFLINE, and the host is the one that knows: a session owes the server
 * its side of the conversation, and a client parked mid-session is a
 * disconnection with extra steps. The caller (the handheld app's
 * mmo_android_main.c) asks the same question the boot did before deciding.
 */
static volatile int g_host_paused;

void platrevamp_mod_pause(int on)
{
    g_host_paused = on ? 1 : 0;
}

/* Whether something that merely counts ticks may advance this frame. The
 * engine's PC_FIELD_HZ=60 ticks the overworld once a vblank and answers here
 * on every second tick (pc/src/pc_tick.c); at 30, and on a build whose engine
 * has no such answer, every frame counts. Bound weakly so the mod links
 * against either. */
extern int pc_tick_counts(void) __attribute__((weak));

int platrevamp_tick_counts(void)
{
    return pc_tick_counts == NULL || pc_tick_counts();
}

/* How many ticks stand for one of the console's this frame: 2 while the
 * overworld ticks once a vblank, 1 otherwise. For whatever counts frames
 * of a step -- the follower's hop arc is sixteen rows a tile. */
extern int pc_tick_scale(void) __attribute__((weak));

int platrevamp_tick_scale(void)
{
    return pc_tick_scale == NULL ? 1 : pc_tick_scale();
}

/*
 * WHAT THE MOD ITSELF COSTS A FRAME, beside the port's own per-subsystem
 * split (PC_BENCH, stated by the launcher). A player's performance report
 * arrives as one number -- the pacer's "work 12 ms" -- and that number
 * covers the picture, the game's own code and everything on this side of
 * the door together, so it can name none of them. The port's split names
 * the picture; this names our half, and the game's own code is what is
 * left over. Two clock reads a frame.
 */
/*
 * AND WHERE INSIDE IT THEY GO. The number above is a fifth of a 60 fps frame
 * and had never been broken down, so a player's report of a slow frame could
 * say "the mod" and stop there. These are the places the body spends its time;
 * what is left is arithmetic between them and the calls too small to name, and
 * the report says what share the named spans account for so nobody reads an
 * unnamed remainder as zero. (At the title screen, where the field half does
 * not run at all, they are about half of a hundredth of a millisecond.)
 *
 * Two clock reads a span, about thirty a frame -- a microsecond and a half,
 * which is a ten-thousandth of the budget being measured and does not move
 * it.
 */
enum {
    MOD_SPAN_PUMP = 0,      /* the session: poll, decode, drain            */
    MOD_SPAN_SCRIPT,        /* the script state the server seats           */
    MOD_SPAN_FIELD,         /* underground, fishing, apricorns, field moves */
    MOD_SPAN_ENTITIES,      /* the other players, onto map objects         */
    MOD_SPAN_AVATAR,        /* our own seat, body, mount, partner          */
    MOD_SPAN_NPCS,          /* the scene's own people                      */
    MOD_SPAN_FOLLOW,        /* the follower, ours and the peers'           */
    MOD_SPAN_PAGES,         /* what the window reads: status, hud          */
    MOD_SPAN_PRESENCE,      /* Discord                                     */
    MOD_SPAN_HEAP,          /* the heap watch                              */
    MOD_SPAN_LOOKS,         /* sprite binds, appearance, play time         */
    MOD_SPAN_INPUT,         /* the keyboard, the chat box, the creator     */
    MOD_SPAN_BATTLE,        /* encounters and the link battle's wire       */
    MOD_SPAN_PARTY,         /* the party and the boxes, both directions    */
    MOD_SPAN_CMDS,          /* the window's own commands, drive_*          */
    MOD_SPAN_TRADE,         /* the GTL and a trade in progress             */
    MOD_SPAN_BAG,           /* the bag's mirror                            */
    MOD_SPAN_N
};

static const char *const kModSpanName[MOD_SPAN_N] = {
    "pump", "script", "field", "entities", "avatar", "npcs", "follow",
    "pages", "presence", "heap", "looks", "input", "battle", "party",
    "commands", "trade", "bag"
};
static long long g_mod_span[MOD_SPAN_N];
/* The same ten for THIS frame alone, so a single slow frame can name what it
 * was rather than being averaged into five seconds of ordinary ones. */
static long long g_mod_span_frame[MOD_SPAN_N];

static void mod_span_add(int slot, long long t0)
{
    long long ns = mmo_plat_mono_ns() - t0;

    g_mod_span[slot] += ns;
    g_mod_span_frame[slot] += ns;
}

/* One step inside a span that took long, by name: the span says "party" or
 * "avatar" for a frame of the owner's that spent 878 or 274 ms there on
 * entering Jubilife (2026-10-02), and a scripted join never reproduced it,
 * so the next real session has to say which step. Over 50 ms only. */
static void slow_step(const char *what, long long t0)
{
    long long ms = (mmo_plat_mono_ns() - t0) / 1000000;

    if (ms >= 50)
        printf("platrevamp: %s took %lld ms\n", what, ms);
}

#define SLOW_STEP(what, stmt)                                                 \
    do {                                                                      \
        long long step_t0_ = mmo_plat_mono_ns();                              \
        stmt;                                                                 \
        slow_step((what), step_t0_);                                          \
    } while (0)

#define MOD_SPAN(slot, stmt)                                                  \
    do {                                                                      \
        long long span_t0_ = mmo_plat_mono_ns();                              \
        stmt;                                                                 \
        mod_span_add((slot), span_t0_);                                       \
    } while (0)

/*
 * A SINGLE FRAME THAT WENT LONG, SAID WHERE IT HAPPENED. The worst frames in
 * the owner's Windows logs were 96 and 105 ms with the 3D layer at 7 and 8 of
 * them, and the only number for our side was a five-second average -- so
 * nothing could say whether the mod was in those frames or not. Eight
 * milliseconds is half a frame at sixty and several times the mod's own mean
 * (2.7 to 3.2 ms), so a line here is rare and always worth reading; a slow
 * frame with no line beside it is one this side of the door was not in.
 */
#define MOD_FRAME_LONG_NS (8ll * 1000000ll)

static void mod_frame_long(long long ns)
{
    int dear = 0, i;

    for (i = 1; i < MOD_SPAN_N; i++) {
        if (g_mod_span_frame[i] > g_mod_span_frame[dear])
            dear = i;
    }
    fprintf(stderr, "platrevamp: one frame spent %.2f ms in the mod, mostly"
                    " %s (%.2f)\n",
            (double)ns / 1e6, kModSpanName[dear],
            (double)g_mod_span_frame[dear] / 1e6);
}

static void mod_frame_charge(long long ns)
{
    static long long total, worst;
    static unsigned n;
    long long named = 0;
    int order[MOD_SPAN_N], i, j;

    total += ns;
    if (ns > worst) worst = ns;
    if (ns >= MOD_FRAME_LONG_NS)
        mod_frame_long(ns);
    memset(g_mod_span_frame, 0, sizeof g_mod_span_frame);
    if (++n < 300u) return;

    fprintf(stderr, "platrevamp: the mod's own work is %.2f ms a frame"
                    " (max %.2f)\n",
            (double)total / (double)n / 1e6, (double)worst / 1e6);
    /* Dearest first, by insertion -- ten items, once every five seconds. */
    for (i = 0; i < MOD_SPAN_N; i++) {
        named += g_mod_span[i];
        order[i] = i;
        for (j = i; j > 0 && g_mod_span[order[j - 1]] < g_mod_span[order[j]];
             j--) {
            int t = order[j - 1];

            order[j - 1] = order[j];
            order[j] = t;
        }
    }
    fprintf(stderr, "platrevamp: ...mostly %s %.2f, %s %.2f, %s %.2f ms a frame;"
                    " the named spans are %.0f%% of it\n",
            kModSpanName[order[0]], (double)g_mod_span[order[0]] / (double)n / 1e6,
            kModSpanName[order[1]], (double)g_mod_span[order[1]] / (double)n / 1e6,
            kModSpanName[order[2]], (double)g_mod_span[order[2]] / (double)n / 1e6,
            total > 0 ? (double)named * 100.0 / (double)total : 0.0);
    memset(g_mod_span, 0, sizeof g_mod_span);
    total = 0;
    worst = 0;
    n = 0;
}

static void mod_frame_body(void);

void platrevamp_mod_frame(void)
{
    long long t0 = mmo_plat_mono_ns();

    mod_frame_body();
    mod_frame_charge(mmo_plat_mono_ns() - t0);
}

/* Called once per frame from the engine's main loop, beside CommSys_Update.
 * platrevamp_client_pump does exactly one poll(timeout=0) and a bounded frame
 * decode: a dead or silent server costs this frame a single non-blocking system
 * call, never a stall. Events are drained so the queue cannot grow unbounded and
 * the latest teardown message is kept for the on-screen HUD. */
static void mod_frame_body(void)
{
    static int primed;
    static int rearmed;
    static int was_settled;

    /* Before anything this frame would do, including the crash handler and
     * the session pump: a parked frame is one that has not started. */
    while (g_host_paused)
        mmo_plat_sleep_us(20 * 1000);
    /* And the front door's own stop, when this game is a thread of it: the
     * session is over, and this frame never starts (inproc.h). */
    mmo_inproc_checkpoint();

    /*
     * The engine takes SIGSEGV, SIGBUS, SIGILL and SIGFPE for itself in
     * main() -- after the constructor above armed us -- so by the first frame
     * the crash report is no longer installed. Take them back here, once. The
     * handler keeps whatever it displaces and calls it after writing the file,
     * so the port's own guest diagnosis (pc_main.c: which region the address
     * was in, its backtrace, its exit status) still happens; the only
     * difference is that a player now has a file to send as well as a window
     * that closed.
     */
    if (!rearmed) {
        rearmed = 1;
        mmo_plat_crash_install("client");
    }

    {
        long long t0 = mmo_plat_mono_ns();

        platrevamp_sprite_bind_overlay();
        platrevamp_sprite_dump_once();
        appearance_dump_once();

        /* Before the session gate below: offline there is no client at all and
         * the report of what the player has is exactly what an offline run
         * owes. Online it answers once, on a save the server took: the window
         * is drawing the character that save replaced, and the join is what
         * reads the new one. */
        platrevamp_playtime_tick();
        mod_span_add(MOD_SPAN_LOOKS, t0);
    }
    /* The season and the place over the world's colour: online, offline and
     * before a session alike, so it sits above the gate below. */
    platrevamp_grade_frame(pc_lab_field_system());
    offline_look_settle(pc_lab_field_system());
    if (platrevamp_import_tick(g_client))
        leave_session("your save is this character now; back to the launcher,"
                      " and Play carries on as it", LEAVE_SUPERSEDED);

    if (g_client == NULL)
        return;

    if (!primed) {
        primed = 1;
        platrevamp_check_state_arena();
        maybe_start_from_env();
        platrevamp_hud_open();

        {
            const char *h = getenv("PLATREVAMP_HUD");

            g_hud_on = !(h != NULL && h[0] == '0' && h[1] == '\0');
        }

        {
            const char *o = platrevamp_dev_env("PLATREVAMP_OSK");
            g_osk_on = (o != NULL && o[0] != '\0' && o[0] != '0');
            if (g_osk_on) {
                if (o[0] == 'n' || o[0] == 'N')
                    g_osk_surface = MMO_ENTRY_NAME;
                else
                    g_osk_surface = MMO_ENTRY_SEARCH;
                /* Chat is not on this list any more: it is the engine's own
                 * keyboard, and mmo_entry_open refuses a surface that is. The
                 * demo is the widget, so it demonstrates the two surfaces the
                 * widget still owns. */
                mmo_entry_open(&g_osk, g_osk_surface);
                printf("platrevamp: on-screen keyboard demo enabled (PLATREVAMP_OSK)\n");
            }
        }

        {
            const char *f = platrevamp_dev_env("PLATREVAMP_FAKE_ENTITY");
            g_fake_entity = (f != NULL && f[0] != '\0' && f[0] != '0');
            if (g_fake_entity)
                printf("platrevamp: synthetic remote entity enabled (PLATREVAMP_FAKE_ENTITY)\n");
        }

        {
            const char *n = platrevamp_dev_env("PLATREVAMP_FAKE_NAME");

            g_fake_name = n; /* NULL = unset (default "Player"); "" = empty */
        }

        {
            const char *c = platrevamp_dev_env("PLATREVAMP_FAKE_CROWD");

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

        {
            const char *f = platrevamp_dev_env("PLATREVAMP_FAKE_FOLLOWERS");

            g_fake_followers = (f != NULL && f[0] != '\0' && f[0] != '0');
            if (g_fake_followers) {
                printf("platrevamp: the synthetic crowd walks with a Pokemon each"
                       " (PLATREVAMP_FAKE_FOLLOWERS)\n");
            }
        }

        {
            const char *t = platrevamp_dev_env("PLATREVAMP_TESTBATTLE");

            g_testbattle = (t != NULL && t[0] != '\0' && t[0] != '0');
            if (g_testbattle)
                printf("platrevamp: will ask the server for a wild battle after join\n");
        }

        {
            const char *d = platrevamp_dev_env("PLATREVAMP_DUEL");

            if (d != NULL && d[0] != '\0') {
                g_duel_target = d;
                printf("platrevamp: will challenge %s after join\n", d);
            }
        }

        {
            const char *t = platrevamp_dev_env("PLATREVAMP_TRADE_WITH");

            if (t != NULL && t[0] != '\0') {
                g_trade_target = t;
                printf("platrevamp: will offer %s a trade after join\n", t);
            }
        }

        {
            const char *s = platrevamp_dev_env("PLATREVAMP_SHOP");

            g_ask_shop = (s != NULL && s[0] != '\0' && s[0] != '0');
            if (g_ask_shop) {
                g_ask_shop_delay = 30;
                printf("platrevamp: will ask the server for a mart after join\n");
            }
        }

        {
            const char *d = platrevamp_dev_env("PLATREVAMP_DIALOG");

            g_ask_dialog = (d != NULL && d[0] != '\0' && d[0] != '0');
            if (g_ask_dialog) {
                g_ask_dialog_delay = 30;
                printf("platrevamp: will ask the server for a dialog box after join\n");
            }
        }

        {
            const char *yn = platrevamp_dev_env("PLATREVAMP_YESNO");

            g_ask_yesno = (yn != NULL && yn[0] != '\0' && yn[0] != '0');
            if (g_ask_yesno) {
                g_ask_yesno_delay = 30;
                printf("platrevamp: will ask the server for a yes/no after join\n");
            }
        }

        {
            const char *mn = platrevamp_dev_env("PLATREVAMP_MENU");

            g_ask_menu = (mn != NULL && mn[0] != '\0' && mn[0] != '0');
            if (g_ask_menu) {
                g_ask_menu_delay = 30;
                printf("platrevamp: will ask the server for a species menu after join\n");
            }
        }

        {
            const char *m = platrevamp_dev_env("PLATREVAMP_MOVE");

            g_ask_move = (m != NULL && m[0] != '\0' && m[0] != '0');
            if (g_ask_move) {
                g_ask_move_delay = 30;
                printf("platrevamp: will ask the server for a scripted move after join\n");
            }
        }

        {
            const char *f = platrevamp_dev_env("PLATREVAMP_FAKE_CHARS");

            if (f != NULL && f[0] != '\0' && f[0] != '0') {
                mmo_creator_reset(&g_creator);
                mmo_creator_set_list(&g_creator, NULL);
                g_leave_lobby = 1;
                printf("platrevamp: character select: 0 character(s)\n");
            }
        }
    }

    {
        long long t0 = mmo_plat_mono_ns();

        if (!g_in_lobby)
            creator_sync_osk();
        chat_sync_entry();
        if (g_osk_on || g_creator_osk || g_chat_entry)
            drive_osk();
        if (!g_in_lobby)
            drive_creator();
        drive_chat();
        drive_debug();
        mod_span_add(MOD_SPAN_INPUT, t0);
    }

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
        /* Reset only on a real map-header change. A new FieldSystem pointer
         * for the same header is title-exit and GameStart rebuilding the
         * field — the join-burst peers are still the ones on this map, and
         * the server will not send them again. A pointer-change reset was
         * wiping them so the nameplate never appeared. Server warps already
         * drop the model in the client (MapTransition). */
        if (g_field_epoch.valid && g_field_epoch.mapId >= 0 && mid >= 0
            && g_field_epoch.mapId != mid
            /* ...unless this change IS the warp arrival we are seating for. The
             * client already dropped the old map's model on MapTransition, and
             * the arrival burst has since refilled it with the destination's
             * players. Resetting again here threw exactly those away, and the
             * server does not send them twice -- so whoever walked through a
             * door arrived to an empty map and stayed alone on it. */
            && !(g_have_seat && mid == (int)g_seat.mapHeaderID)) {
            platrevamp_client_reset_entities(g_client);
            /* ...and this is also where a warp the *client* took shows up. A
             * local script's `warp`, and a door with local warps on, both
             * change the header without the server having asked for it, so
             * say where we landed: the server moves its own record and
             * re-seats presence rather than sending a map back. A change it
             * did ask for is the seated arrival above and is not reported.
             * Armed here, sent once the arrival settles — see the report. */
            g_pending_local_warp = mid;
            /* Point the seat at the map we are walking onto now, not once the
             * report goes out: a self-correction racing this transition
             * re-arms the seat, and with the old header still in it that
             * loaded the old map under the new tile. */
            if (g_have_seat)
                g_seat.mapHeaderID = (enum MapHeaderID)mid;
        }
        g_field_epoch.fs = fs;
        g_field_epoch.mapId = mid;
        g_field_epoch.valid = 1;
    }

    MOD_SPAN(MOD_SPAN_PUMP, platrevamp_client_pump(g_client));
    MOD_SPAN(MOD_SPAN_SCRIPT, platrevamp_script_state_tick(fs, g_client));
    {
        long long t0 = mmo_plat_mono_ns();

        /* The Underground's connection icon, off this client's own round-trip
         * clock. Driven every frame and not only while down there, because the
         * frame the climb starts is the frame it has to go. */
        platrevamp_underground_tick(platrevamp_client_latency_ms(g_client));
        platrevamp_fishing_tick(fs, g_client);
        platrevamp_apricorn_tick(fs);
        platrevamp_fieldmove_tick(fs);
        mod_span_add(MOD_SPAN_FIELD, t0);
    }

    /* The image the player asked to carry offline, once the field will stand
     * for it. The session ends on a written one: the launcher adopts what
     * landed there as the offline save and PLAY OFFLINE plays it. */
    if (platrevamp_offline_export_tick(g_client))
        leave_session("leaving the server; this game plays offline from here",
                      LEAVE_REPORT);

    int settled = field_settled(fs);
    int peers_ok = field_ready_for_peers(fs);

    /* The ledger first: everything a scene wrote goes out ahead of the two
     * reports below that say where it left the player, so the server reads the
     * scene and then the tile, and a session that ends inside one has sent
     * neither. */
    if (scene_hold_tick(fs, settled)) {
        /* A scene the session did not survive. Where it left the player is not
         * the record either: the server still has them standing where it began,
         * and the seat waiting behind this puts them back there, so neither
         * report below may speak for a scene that did not happen. */
        g_scene_ran = 0;
        g_scene_fought = 0;
        g_pending_local_warp = -1;
    }

    if (g_pending_local_warp >= 0 && settled && field_has_avatar(fs)) {
        if (fs->location != NULL
            && (int)fs->location->mapHeaderID == g_pending_local_warp) {
            report_local_warp(fs, g_pending_local_warp);
            /* The position only. g_scene_fought is the scene's OTHER errand
             * and this arrival carries none of it — see report_scene_position. */
            g_scene_ran = 0;
        }
        /* A settle on any other header means a server warp overtook this
         * one, and that arrival is the server's own doing — drop it. */
        g_pending_local_warp = -1;
    }
    if (settled)
        report_scene_position(fs);

    /* Peers who arrived while the title (or a map change) was up are still
     * in the model. Seat them the first frame the object table is safe AND
     * the local player is on the map the server put it on. */
    if (peers_ok && !was_settled)
        MOD_SPAN(MOD_SPAN_ENTITIES, apply_live_entities(fs));
    was_settled = peers_ok;

    MOD_SPAN(MOD_SPAN_HEAP,
             heap_report_tick(fs, settled,
                              g_field_epoch.valid ? g_field_epoch.mapId : -1));

    platrevamp_event ev;
    while (platrevamp_client_poll_event(g_client, &ev)) {
        switch (ev.kind) {
        case PLATREVAMP_EV_STATUS:
            printf("platrevamp: status %s\n", platrevamp_status_name(ev.status));
            break;
        case PLATREVAMP_EV_JOINED: {
            const platrevamp_world_state *ws = platrevamp_client_world_state(g_client);
            int sx = -1, sz = -1;

            if (ws != NULL && ws->valid)
                printf("platrevamp: joined the game — region %d bank %d map %d at (%d,%d), money %d\n",
                       ws->region, ws->bank_id, ws->map_id, ws->x, ws->y, ws->money);
            else
                printf("platrevamp: joined the game\n");

            /* The server named a map and a tile. Sit there: leave the
             * lobby (or the title, on a named-character skip) for that
             * map, or (already in the field) load it. */
            if (ws != NULL && ws->valid) {
                if (platrevamp_client_self_tile(g_client, &sx, &sz) != 0) {
                    sx = ws->x;
                    sz = ws->y;
                }
                if (seat_from_server(ws->region, ws->bank_id, ws->map_id,
                                     sx, sz, FACE_DOWN)
                    && pc_lab_field_system() == NULL) {
                    if (g_in_lobby)
                        g_leave_field = 1;
                    else
                        g_leave_title = 1;
                }
            }
            if (g_testbattle)
                g_testbattle_delay = TESTBATTLE_ASK_DELAY;
            if (g_duel_target != NULL)
                g_duel_delay = DUEL_ASK_DELAY;
            if (g_trade_target != NULL)
                g_trade_delay = DUEL_ASK_DELAY;
            mmo_creator_reset(&g_creator);
            mmo_chatwin_show(&g_chat);
            printf("platrevamp: chat window on the poketch\n");
            break;
        }
        case PLATREVAMP_EV_SCRIPT_STATE:
            /* A re-seat while already in the world. The tick applies it
             * off the store's own generation counter, so nothing has to
             * be done here; say so, because a seat landing mid-session
             * overwrites whatever the VM had written since the last one. */
            printf("platrevamp: the server re-seated the local script state\n");
            break;
        case PLATREVAMP_EV_CHARACTERS:
            creator_take_list();
            break;
        case PLATREVAMP_EV_CHAT:
            printf("platrevamp: chat [%d] %s: %s\n", ev.chat.type,
                   ev.chat.sender[0] ? ev.chat.sender : "-", ev.chat.text);
            /* A whisper from someone else becomes who the Whispers channel
             * replies to. The server echoes our own back with our id on it,
             * so match on the id, not the name. */
            if (ev.chat.type == MMO_CHAT_WHISPER && ev.chat.sender[0] != '\0') {
                const platrevamp_world_state *ws =
                    platrevamp_client_world_state(g_client);

                if (ws == NULL || ev.chat.sender_id != ws->character_id)
                    snprintf(g_last_whisper, sizeof g_last_whisper, "%s",
                             ev.chat.sender);
            }
            break;
        case PLATREVAMP_EV_FAILED:
            printf("platrevamp: session failed: %s\n", ev.message);
            snprintf(g_message, sizeof g_message, "%s", ev.message);
            mmo_chatwin_hide(&g_chat);
            break;
        case PLATREVAMP_EV_DISCONNECTED:
            printf("platrevamp: disconnected: %s\n", ev.message);
            snprintf(g_message, sizeof g_message, "%s", ev.message);
            mmo_chatwin_hide(&g_chat);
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
            /* Asked again per event, not taken from the frame's own snapshot:
             * a warp arrives in this same drain loop and clears the seat, and
             * the spawns that follow it belong to the map we have not loaded
             * yet. Reading a value sampled before the loop seated them anyway. */
            if (field_ready_for_peers(fs))
                apply_entity_event(fs, &ev);
            break;
        case PLATREVAMP_EV_SELF_CORRECT:
            /* The server put the local player back on its authoritative tile.
             * Posted, not applied: what it means and whether it is obeyed at
             * all is decided in drain_correction, on a frame where the avatar
             * has finished the action it is in. */
            /* Never below ground: the tile named is a surface one and the
             * cavern has no land at it, so obeying it drops the avatar onto
             * terrain that is not there. Nothing walked down here is reported
             * (platrevamp_player_set_movement), so a correction that arrives now
             * is one already in flight for a step taken on the surface, and
             * the surface tile it names is where the climb comes out anyway. */
            if (platrevamp_underground_active()) {
                printf("platrevamp: ignoring a correction to (%d,%d) while"
                       " below ground\n", ev.entity.x, ev.entity.z);
                break;
            }
            g_correct.x = ev.entity.x;
            g_correct.z = ev.entity.z;
            g_correct.dir = ev.entity.dir;
            g_correct.have = 1;
            break;
        case PLATREVAMP_EV_WARP:
            /* The server warped the local player to a new map and placed it.
             * The client has already reset its remote-entity model for the
             * new map's interest set. Load that map and stand on the tile
             * the arrival named. */
            printf("platrevamp: warped to region %d bank %d map %d at (%d,%d) dir %d\n",
                   ev.warp.region, ev.warp.bank, ev.warp.map,
                   ev.warp.x, ev.warp.z, ev.warp.dir);
            if (seat_from_server(ev.warp.region, ev.warp.bank, ev.warp.map,
                                 ev.warp.x, ev.warp.z, ev.warp.dir)) {
                g_seat_reload = 1;
                if (g_local_landing_frames > 0
                    && (int)g_seat.mapHeaderID == g_local_landing_header) {
                    /* The engine already took it and said so; this is the
                     * server's answer to the step, not a new place. */
                    g_seat_reload = 0;
                    printf("platrevamp: the server's warp confirms the engine's"
                           " landing on header %d\n", g_local_landing_header);
                } else if (g_engine_warp_frames > 0
                           && (int)g_seat.mapHeaderID == g_engine_warp_header) {
                    /* The engine is taking us there as this arrives. Hand the
                     * seat to that transition (g_seat_engine): its landing
                     * settles the seat once the walk out of the door is over,
                     * and nothing is snapped or loaded twice. */
                    g_seat_reload = 0;
                    g_seat_engine = 1;
                    printf("platrevamp: the server's warp is the transition the"
                           " engine is already running (header %d)\n",
                           g_engine_warp_header);
                }
            }
            break;
        case PLATREVAMP_EV_ENCOUNTER: {
            int foe = ev.encounter.foe_species;
            int lv = ev.encounter.foe_level;

            printf("platrevamp: the server started a %s battle (background %d"
                   " foe %d lv %d)\n",
                   ev.encounter.wild ? "wild" : "trainer",
                   ev.encounter.background, foe, lv);
            g_battle_ran = 0;
            g_battle_hold_frames = 0;
            g_battle_wild = ev.encounter.wild;
            if (foe <= 0) {
                foe = 19;
                lv = 3;
            }
            /* A reel-in that landed asked for this one: the fishing task is
             * the field task and starts the fight itself. */
            if (platrevamp_fishing_take_battle(fs, g_client, foe, lv)) {
                g_battle_ran = 1;
                break;
            }
            /* And so did one of this game's own scripted sites: the paused
             * script starts it on the task the scene is already running under
             * (mods/platrevamp/src/platrevamp_static.c). */
            {
                extern int platrevamp_static_take_battle(int foe_species, int foe_level);
                int taken = platrevamp_static_take_battle(foe, lv);

                if (taken) {
                    /* Landed after the scene gave up and fought its own: a
                     * scene still up answers for it at its end, and one
                     * already over is run from here, so the server's instance
                     * closes either way and no second fight starts. */
                    if (taken == 2)
                        platrevamp_client_battle_run(g_client);
                    g_battle_ran = 1;
                    break;
                }
            }
            if (platrevamp_encounter_start(fs, g_client, foe, lv) == 0) {
                g_battle_ran = 1;
                break;
            }
            /* A field still busy -- the smash or the headbutt whose roll this
             * is has not finished playing -- is not a refusal: the fight
             * starts the frame the field is free. */
            if (platrevamp_encounter_field_busy(fs)) {
                platrevamp_encounter_defer(foe, lv);
                g_battle_ran = 1;
            }
            break;
        }
        case PLATREVAMP_EV_BATTLE_EVENT:
            if (ev.battle.opcode == MMO_GAME_OP_BATTLE_QUEUED_EVENT)
                g_battle_ran = 0;
            if (ev.battle.opcode == MMO_GAME_OP_BATTLE_MOVE_EVENT) {
                const platrevamp_battle_anims *an =
                    platrevamp_client_battle_anims(g_client);
                int i;
                for (i = 0; an && i < an->n; i++) {
                    const mmo_battle_anim *a = &an->cmd[i];
                    printf("platrevamp: battle anim %s",
                           mmo_battle_anim_name(a->command));
                    if (a->kind == MMO_ANIM_PRINT
                        || a->kind == MMO_ANIM_MOVE
                        || a->kind == MMO_ANIM_STATUS)
                        printf(" id %u", a->id);
                    if (a->kind == MMO_ANIM_HP)
                        printf(" hp %d", a->hp);
                    if (a->fallback && a->why)
                        printf(" (fallback: %s)", a->why);
                    printf("\n");
                }
            }
            break;
        case PLATREVAMP_EV_DUEL_INVITE:
            /* The retail invite carries both kinds of request; type 1 is a
             * trade offer and takes the trade's own question. */
            if (ev.duel.request_type == 1) {
                printf("platrevamp: %s wants to trade\n", ev.duel.name);
                platrevamp_trade_offer(ev.duel.name);
                break;
            }
            printf("platrevamp: %s wants to battle\n", ev.duel.name);
            snprintf(g_duel_name, sizeof g_duel_name, "%s", ev.duel.name);
            g_duel_offered = 1;
            g_duel_asked = 0;
            break;
        case PLATREVAMP_EV_TRADE:
            if (ev.trade.entry)
                printf("platrevamp: trade offer shown: dex %u\n",
                       platrevamp_client_trade(g_client)->peer_mon.dex_id);
            else
                printf("platrevamp: trade state %d (%s)\n", ev.trade.state,
                       ev.trade.peer[0] ? ev.trade.peer : "-");
            break;
        case PLATREVAMP_EV_GTL:
            printf("platrevamp: gtl answered op 0x%02x, %d row(s) of %d\n",
                   ev.gtl.opcode, ev.gtl.rows, (int)ev.gtl.total);
            break;
        case PLATREVAMP_EV_DUEL_OUTCOME:
            printf("platrevamp: the challenge was %s\n",
                   ev.duel.outcome == MMO_DUEL_ACCEPTED ? "accepted"
                   : ev.duel.outcome == MMO_DUEL_DECLINED ? "declined"
                                                          : "left unanswered");
            break;
        case PLATREVAMP_EV_LINK_BATTLE:
            printf("platrevamp: link battle %d vs %s, net id %d, %d mon(s)\n",
                   ev.link_battle.battle_id, ev.link_battle.peer_name,
                   ev.link_battle.net_id, ev.link_battle.count);
            /* An offer we were still holding is spent: this IS the answer. */
            g_duel_offered = 0;
            g_duel_asked = 0;
            g_battle_ran = 0;
            g_battle_hold_frames = 0;
            /* A field that is not settled yet is not a refusal: the seat stays
             * live and platrevamp_link_battle_poll opens the scene when it is. */
            platrevamp_link_battle_open(fs, g_client);
            break;
        case PLATREVAMP_EV_LINK_BATTLE_END:
            platrevamp_link_battle_closed(g_client);
            break;
        case PLATREVAMP_EV_BATTLE_END:
            printf("platrevamp: back in the overworld, battle acknowledged\n");
            g_battle_ran = 0;
            g_battle_hold_frames = 0;
            g_battle_wild = 0;
            if (g_testbattle && g_testbattle_round < testbattle_rounds())
                g_testbattle_delay = TESTBATTLE_ASK_DELAY;
            break;
        case PLATREVAMP_EV_MONEY:
            if (fs != NULL && fs->saveData != NULL)
                platrevamp_seat_trainer_money(SaveData_GetTrainerInfo(fs->saveData),
                                   ev.money.money);
            else
                printf("platrevamp: money %d\n", ev.money.money);
            break;
        case PLATREVAMP_EV_BAG:
            platrevamp_bag_mark_dirty();
            if (fs != NULL && fs->saveData != NULL
                && FieldSystem_IsRunningFieldMap(fs))
                platrevamp_bag_sync(fs->saveData,
                                 FieldSystem_HasChildProcess(fs));
            break;
        case PLATREVAMP_EV_SHOP:
            printf("platrevamp: the server %s a shelf of %d line(s)%s\n",
                   ev.shop.open ? "opened" : "closed", ev.shop.count,
                   settled ? "" : " (the field is busy; it waits)");
            platrevamp_shop_mark_pending();
            if (settled)
                platrevamp_shop_try_open(fs);
            break;
        case PLATREVAMP_EV_DIALOG:
            platrevamp_dialog_mark_pending();
            if (settled)
                platrevamp_dialog_try_open(fs);
            break;
        case PLATREVAMP_EV_SCRIPT_MOVE:
            platrevamp_script_move_mark_pending();
            play_script_move(fs);
            break;
        case PLATREVAMP_EV_OBJECTIVE:
            printf("platrevamp: objectives %d%s\n",
                   ev.objective.count,
                   ev.objective.replace ? " (replace)" : "");
            break;
        case PLATREVAMP_EV_FRIENDS:
            printf("platrevamp: friends %d (%d online)%s\n",
                   ev.friends.count, ev.friends.online,
                   ev.friends.replace ? " (replace)" : "");
            break;
        case PLATREVAMP_EV_GUILD:
            printf("platrevamp: guild %s members %d (%d online)\n",
                   ev.guild.in_guild
                       ? (ev.guild.name[0] ? ev.guild.name : "?")
                       : "none",
                   ev.guild.member_count, ev.guild.online);
            if (platrevamp_client_guild(g_client)->in_guild
                && !platrevamp_client_guild(g_client)->log_valid)
                (void)platrevamp_client_guild_log(g_client, 0);
            break;
        case PLATREVAMP_EV_MAIL:
            /* News only. The mailbox is a screen the player opens; an
             * arriving letter raises the window's own badge (snap.mail
             * carries the unread count) and nothing else. */
            printf("platrevamp: mail inbox %d sent %d\n",
                   ev.mail.inbox, ev.mail.outbox);
            break;
        case PLATREVAMP_EV_LINK:
            printf("platrevamp: link %s members %d\n",
                   ev.link.present ? "in" : "none", ev.link.count);
            platrevamp_union_mark_pending();
            if (settled)
                platrevamp_union_try_open(fs);
            break;
        case PLATREVAMP_EV_UI:
            printf("platrevamp: ui 0x%02x pages %d options %d rows %d%s%s\n",
                   ev.ui.opcode, ev.ui.pages, ev.ui.options, ev.ui.rows,
                   ev.ui.confirm ? " confirm" : "",
                   ev.ui.prompt ? " prompt" : "");
            platrevamp_widget_mark_pending();
            if (settled)
                platrevamp_widget_try_open(fs);
            break;
        case PLATREVAMP_EV_SYNC:
            printf("platrevamp: sync 0x%02x digest %d transfer %d stream %d image %d\n",
                   ev.sync.opcode, ev.sync.digest, ev.sync.transfer_done,
                   ev.sync.stream_done, ev.sync.image_done);
            break;
        }
    }

    {
        long long t0 = mmo_plat_mono_ns();

        platrevamp_encounter_poll(fs, g_client);
        /* The link battle's own wire and scene. Polled every frame rather than
         * only when the field is settled: a fight runs with the field torn
         * down, and the two engines are talking through this the whole time. */
        platrevamp_link_battle_poll(fs, g_client);
        mod_span_add(MOD_SPAN_BATTLE, t0);
    }
    {
        long long t0 = mmo_plat_mono_ns();

        /* The reconcile runs before the syncs, so what a box screen just did
         * is reported before any seat could pull it back under the old
         * mirror. */
        SLOW_STEP("party: pc reconcile", platrevamp_pc_reconcile_tick(fs, g_client));
        SLOW_STEP("party: report", platrevamp_party_report_if_touched(fs, g_client));
        SLOW_STEP("party: field sync", platrevamp_party_field_sync(fs, g_client));
        SLOW_STEP("party: pc sync", platrevamp_pc_field_sync(fs, g_client));
        mod_span_add(MOD_SPAN_PARTY, t0);
    }
    {
        long long t0 = mmo_plat_mono_ns();

        drive_battle_hold();
        drive_testbattle();
        drive_shop_cmd();
        drive_duel_cmd();
        drive_trade_cmd();
        drive_dialog_cmd();
        drive_yesno_cmd();
        drive_menu_cmd();
        drive_move_cmd();
        mod_span_add(MOD_SPAN_CMDS, t0);
    }

    /* After the events, so a failure's words are already in g_message when the
     * state that explains them is published. */
    MOD_SPAN(MOD_SPAN_PAGES, status_page_publish());
    /* Beside the status page because this is the point in the frame where what
     * the session is doing has just been settled. It is off unless the front
     * door turned it on, and it never blocks. */
    MOD_SPAN(MOD_SPAN_PRESENCE, platrevamp_presence_tick(fs, g_client));
    platrevamp_hud_open();
    apply_hud_cmds();
    {
        long long t0 = mmo_plat_mono_ns();

        /* A page the window asked for goes out once the session can carry
         * it. */
        platrevamp_gtl_tick();
        /* The trade scene's wire: relayed commands and barrier markers drain
         * whether or not the field is settled. */
        platrevamp_trade_tick();
        mod_span_add(MOD_SPAN_TRADE, t0);
    }
    /* In a windowed session the engine's own start menu is a second copy of
     * the window's UI — every screen it offered is on the HUD bar — so X on
     * the settled field opens nothing. Only there: inside an engine screen
     * X keeps whatever that screen makes of it, the Underground keeps its
     * own X menu (traps, spheres, the radar — this client has no second
     * copy of that one), and a headless run keeps the console's own menu,
     * which is its only UI.
     *
     * And only with a session. Playing with no server the save file is the
     * game, and SAVE is on that menu and nowhere else: the window's own has
     * no such row, because a session has nothing to write. Gating this on
     * the page rather than on the session left an offline player unable to
     * save at all — measured, the menu simply does not open — so it is the
     * session that decides, not whether somebody is watching. */
    if (platrevamp_session_configured() && platrevamp_hud_windowed()
        && !platrevamp_underground_active()) {
        FieldSystem *fs = pc_lab_field_system();

        if (fs != NULL && FieldSystem_IsRunningFieldMap(fs)
            && !FieldSystem_HasChildProcess(fs)) {
            eat_keys(PAD_BUTTON_X);
        }
    }
    {
        char typed[PLATREVAMP_HUD_TEXT];
        int composing = mmo_chatwin_composing(&g_chat);
        long long t0 = mmo_plat_mono_ns();

        if (composing)
            osk_line_utf8(&g_osk, typed, sizeof typed);
        else
            typed[0] = '\0';
        platrevamp_hud_publish_now(g_client, g_status_flags, g_message,
                                typed, composing,
                                composing ? g_whisper_name : "",
                                (uint32_t)g_chat_send_type);
        mod_span_add(MOD_SPAN_PAGES, t0);
    }

    /* --- a broken link is redialed, not obeyed --------------------------
     *
     * The wire between here and the server belongs to the operating system,
     * and on a handheld the operating system takes it away on a whim -- a
     * wifi roam onto a dead access point killed two sessions in one evening,
     * measured, ten seconds of radio trouble each time. The session it
     * killed was not wrong, only unlucky, so a link that breaks under a live
     * session is retried: same account, same saved sign-in, the character
     * picked back by name so no lobby appears, and the server re-seats us at
     * the position it saved, through the same JOINED-seat path a title join
     * uses ("already in the field: load it"). adopt_config already resets
     * every session block for exactly this ("a restart drops a half-open
     * transfer"), so the attempt is platrevamp_client_start on the client we
     * hold -- pointer identity kept, which is what the eleven attached
     * modules require.
     *
     * While the campaign runs the world on screen is the dead session's, so
     * the window covers it (RECONNECTING) and the keys are cleared below --
     * a player tapping the notice must not blind-walk a field the server can
     * no longer see. On success the server's seat snaps any such drift back
     * anyway; the freeze keeps the drift small and the snap invisible. */
    if (g_started && g_client != NULL
        && (g_status_flags & PLATREVAMP_STATUS_F_WAS_LIVE)) {
        uint32_t st = (uint32_t)platrevamp_client_status(g_client);
        long now = mmo_plat_seconds();

        /* Remembered while the world is live, because the reason to need the
         * character's name only arrives once the state that carried it is
         * gone. */
        if (st == PLATREVAMP_ST_IN_GAME && !g_rejoin.active) {
            const platrevamp_world_state *ws =
                platrevamp_client_world_state(g_client);

            if (ws != NULL && ws->valid && ws->name[0] != '\0')
                snprintf(g_rejoin.character, sizeof g_rejoin.character,
                         "%s", ws->name);
        }
        /* Where a live session is standing, for the campaign below to bring
         * back: the world (IN_GAME) or the lobby before it (JOINING_GAME,
         * parked on the character list). */
        if (!g_rejoin.active
            && (st == PLATREVAMP_ST_AUTHED || st == PLATREVAMP_ST_REQUESTING_GAME
                || st == PLATREVAMP_ST_JOINING_GAME || st == PLATREVAMP_ST_IN_GAME))
            g_rejoin.in_world = (st == PLATREVAMP_ST_IN_GAME);

        if (g_rejoin.active && !g_rejoin.to_lobby && st == PLATREVAMP_ST_IN_GAME) {
            char where[48];

            snprintf(where, sizeof where, "as %s",
                     g_rejoin.character[0] != '\0' ? g_rejoin.character : "?");
            rejoin_landed(where);
        }

        /* Raw states, not platrevamp_status_over: once F_REJOIN is up, over()
         * answers no on purpose (the launcher must not act), so the campaign
         * asks the question it actually has -- did this attempt land in a
         * terminal state. */
        if ((g_rejoin.active
             || (st == PLATREVAMP_ST_FAILED || st == PLATREVAMP_ST_DISCONNECTED))
            && !g_rejoin.gave_up) {
            extern void platrevamp_mixer_hush(void);

            if (!g_rejoin.active) {
                /* The link is gone, so whatever a scene was holding went
                 * with it. Said here rather than at the first attempt, so a
                 * campaign that never gets one still marks the scene. */
                scene_hold_orphan();
                g_rejoin.active = 1;
                g_rejoin.to_lobby = !g_rejoin.in_world;
                g_rejoin.lost_s = now;
                g_rejoin.next_s = now + REJOIN_FIRST_WAIT_S;
                g_rejoin.tries = 0;
                g_status_flags |= PLATREVAMP_STATUS_F_REJOIN;
                fprintf(stderr,
                        "platrevamp: link lost (%s) -- rejoining %s%s for up "
                        "to %d s\n",
                        g_message[0] != '\0' ? g_message : "no reason given",
                        g_rejoin.to_lobby ? "the character lobby"
                        : g_rejoin.character[0] != '\0' ? "as "
                                                        : "as the first character",
                        g_rejoin.to_lobby ? "" : g_rejoin.character,
                        (int)REJOIN_GIVE_UP_S);
            }

            /* Between attempts the status is over again (the last one failed
             * or the link is still down); an attempt in flight is CONNECTING
             * through JOINING and is left to run against its own phase
             * deadlines, which fire in the fused build now (client.c). */
            if (st == PLATREVAMP_ST_FAILED || st == PLATREVAMP_ST_DISCONNECTED) {
                /* A refusal is not an outage. The campaign exists for a link
                 * that is DOWN, and a login server that answered at all proves
                 * the radio came back; "that account is already signed in" then
                 * says somebody holds the session -- our own corpse or another
                 * client -- and every further attempt either fails the same way
                 * or evicts whoever holds it. End it here and let the notice
                 * carry the server's own words. */
                if (platrevamp_client_login_refusal(g_client)
                    == MMO_LOGIN_ALREADY_LOGGED_IN) {
                    g_rejoin.gave_up = 1;
                    g_rejoin.active = 0;
                    g_status_flags &= ~(uint32_t)PLATREVAMP_STATUS_F_REJOIN;
                    fprintf(stderr,
                            "platrevamp: stopped rejoining after %d attempt(s): "
                            "the account is signed in elsewhere\n",
                            g_rejoin.tries);
                } else if (now - g_rejoin.lost_s > REJOIN_GIVE_UP_S) {
                    g_rejoin.gave_up = 1;
                    g_rejoin.active = 0;
                    g_status_flags &= ~(uint32_t)PLATREVAMP_STATUS_F_REJOIN;
                    fprintf(stderr,
                            "platrevamp: gave up rejoining after %d attempt(s) "
                            "over %ld s (%s)\n",
                            g_rejoin.tries, (long)(now - g_rejoin.lost_s),
                            g_message[0] != '\0' ? g_message : "no reason");
                } else if (now >= g_rejoin.next_s) {
                    rejoin_attempt();
                    g_rejoin.next_s = now + REJOIN_RETRY_S;
                }
            }

            if (g_rejoin.active) {
                /* The field under the notice hears nothing and says nothing:
                 * a tap on the glass lands on the drawn pad, and the pad
                 * drives a world the server left. Same spot the HUD already
                 * eats X from, widened to everything. */
                gSystem.pressedKeys = 0;
                gSystem.pressedKeysRepeatable = 0;
                gSystem.heldKeys = 0;
                platrevamp_mixer_hush();
                return;
            }
        }
    }

    /* A session that was live and is now over must not keep drawing a world
     * nobody is connected to. Publish first (the launcher reads the page),
     * then leave. A refusal before we ever authenticated stays on the title
     * so the shell can say so; that path is not a dead window. Reached only
     * once the rejoin campaign above has given up.
     *
     * Nothing is reported on the way out of here, unlike the deliberate leaves
     * above, and that is the link's decision rather than ours: this predicate
     * is FAILED or a DISCONNECTED that was live, and the client sets ph to
     * P_FAILED / P_DEAD as it sets either, which is exactly what every send
     * refuses on. Whatever the last seconds wrote went down with the
     * connection some seconds ago, which is what the rejoin campaign was for. */
    if (g_started && g_client != NULL
        && (g_status_flags & PLATREVAMP_STATUS_F_WAS_LIVE)
        && platrevamp_status_over((uint32_t)platrevamp_client_status(g_client),
                               g_status_flags)) {
        /* Not in the same frame, and on Android not at all: the window draws
         * an ended session from the page just published (view_status_banner),
         * and exiting here leaves it no frame to draw it in. The two
         * platforms then part ways below, for reasons each branch carries. */
        static int leaving;
        const char *why = g_message[0] != '\0'
                              ? g_message
                              : platrevamp_status_name(
                                    platrevamp_client_status(g_client));

        /* Parked or holding, the dead field still must not hear the glass. */
        gSystem.pressedKeys = 0;
        gSystem.pressedKeysRepeatable = 0;
        gSystem.heldKeys = 0;

#ifdef __ANDROID__
        /* No exit on Android, ever. One process is the whole app -- viewer,
         * front door, input -- and exit() tears the window and input channel
         * down under the player's finger: measured 2026-08-27, SIGSEGV in a
         * system library 13 ms into the exit hook's viewer parking, a touch
         * event two milliseconds before it. A four-second hold made that race
         * near-certain, because a notice on the glass is exactly what a player
         * taps. So the notice simply stays, the way the no-cartridge surface
         * does ("the surface stays up so this is readable rather than a
         * crash"), and leaving is the player's own swipe. The field keeps
         * ticking underneath, invisible behind the message screen; hushed,
         * because its town music under CONNECTION LOST says the app has not
         * noticed. */
        extern void platrevamp_mixer_hush(void);

        if (!leaving) {
            leaving = 1;
            fprintf(stderr,
                    "platrevamp: session over (%s) -- the notice stays up; the "
                    "player closes the app\n", why);
        }
        platrevamp_mixer_hush();
        return;
#else
        /* The desktop viewer and launcher are other processes, so exit() here
         * cannot crash them and the launcher outlives the game to say what
         * happened. Held a few seconds first so the window's own notice is
         * readable before the page's writer goes away. mmo_plat_seconds
         * because time() is the DS stack's here and answers 0 for the whole
         * run (platform.h). */
        enum { HOLD_S = 4 };
        static long leave_at;
        long now = mmo_plat_seconds();

        if (!leaving) {
            leaving = 1;
            leave_at = now + HOLD_S;
            fprintf(stderr,
                    "platrevamp: session over (%s) -- holding %d s so the window "
                    "can say so\n", why, (int)HOLD_S);
        }
        if (now < leave_at)
            return;
        fprintf(stderr,
                "platrevamp: leaving so the window cannot keep drawing a game "
                "nobody is connected to (%s)\n", why);
        exit(1);
#endif
    }

    /* A JOINED or WARP that named a map applies once the field is idle.
     * The title path writes the seat into the save before the field
     * starts, so the first settle is already on that map; BOOT_WORLD
     * and a live warp load it from here. */
    {
        long long t0 = mmo_plat_mono_ns();

        /* Before the seat, and every frame: a correction the last frame could
         * not safely take is taken the moment the avatar settles. */
        SLOW_STEP("avatar: correction", drain_correction(fs));
        SLOW_STEP("avatar: seat", try_apply_seat(fs));
        SLOW_STEP("avatar: mount", apply_local_mount(fs));
        SLOW_STEP("avatar: body", apply_local_body(fs));
        SLOW_STEP("avatar: strength", apply_local_strength(fs));
        SLOW_STEP("avatar: partner", apply_local_partner(fs));
        SLOW_STEP("avatar: partner restore", restore_partner(fs));
        SLOW_STEP("avatar: partner track", track_partner(fs));
        mod_span_add(MOD_SPAN_AVATAR, t0);
    }
    MOD_SPAN(MOD_SPAN_NPCS, apply_npcs(fs));
    /* Beside the npcs, and on the WEAKER of the two settled tests on purpose.
     * `g_seated` is what a peer waits for, because a peer is placed at a tile
     * the server named and a warp's arrival burst is settled on the map we are
     * still leaving. A follower is neither: it belongs to our own party and is
     * placed on our own tile, which is inside the loaded quadrants whatever map
     * we are standing on, and a follower seated a moment before a map change is
     * simply re-seated after it. Gating it on the seat would also tie a local
     * thing to a server that has nothing to say about it, which is what made it
     * untestable without one. */
    {
        long long t0 = mmo_plat_mono_ns();
        extern void platrevamp_follow_move_tick(FieldSystem *fs);

        platrevamp_follow_tick(fs, field_settled(fs));
        platrevamp_follow_move_tick(fs);
        mod_span_add(MOD_SPAN_FOLLOW, t0);
    }

    if (fs != NULL && fs->saveData != NULL
        && FieldSystem_IsRunningFieldMap(fs)) {
        long long t0 = mmo_plat_mono_ns();

        platrevamp_bag_sync(fs->saveData, FieldSystem_HasChildProcess(fs));
        platrevamp_bag_aim_cursor(fs);
        mod_span_add(MOD_SPAN_BAG, t0);
        platrevamp_poketch_report(fs);
    }
    /* Not under `settled`: this is also what notices a screen the window
     * asked for closing again, and while one is up the field is not. */
    platrevamp_apps_pump(fs);
    platrevamp_contest_link_pump();
    /* Beside the relay and outside the settled gate for the same reason: the
     * station holds the pen while the contest's own application is up, which is
     * exactly when the field is not settled. It reads `settled` itself, for the
     * one frame it needs one -- the frame it asks for a group. */
    platrevamp_contest_lab_frame(fs, settled);
    /* WHY THE FIELD IS BUSY, which is the question behind every screen that
     * never opened. `settled` is four conditions and the log only ever showed
     * the verdict; this shows which one is holding, and only when it changes.
     * A task that never clears is the usual answer -- a script paused on a
     * sub-context nothing returned from looks exactly like a hang. */
    if (getenv("PLATREVAMP_SETTLE_TRACE") != NULL) {
        static int was = -1;
        int now = fs == NULL ? 0
            : 1 | (fs->task != NULL ? 2 : 0)
                | (FieldSystem_IsRunningFieldMap(fs) ? 4 : 0)
                | (FieldSystem_HasChildProcess(fs) ? 8 : 0);

        if (now != was) {
            was = now;
            printf("platrevamp: settle fs=%d task=%d field=%d child=%d\n",
                   now & 1, (now >> 1) & 1, (now >> 2) & 1, (now >> 3) & 1);
        }
    }
    if (settled) {
        platrevamp_shop_try_open(fs);
        platrevamp_bag_try_open(fs);
        platrevamp_dialog_try_open(fs);
        drive_duel_offer(fs);
        platrevamp_trade_pump(fs);
        platrevamp_mail_try_open(fs);
        platrevamp_mail_pump(fs);
        platrevamp_union_try_open(fs);
        platrevamp_gtl_try_open(fs);
        platrevamp_widget_try_open(fs);
        platrevamp_debug_try_open(fs);
    }
    platrevamp_cries_debug_tick(settled);
    platrevamp_poly_overflow_tick();
    play_script_move(fs);
    catch_up_peers(fs);
    peer_followers_pump(fs);
    body_swap_pump(fs);

    if (g_fake_entity)
        drive_fake_entity(fs);
    if (g_fake_crowd > 0)
        drive_fake_crowd(fs);
}
