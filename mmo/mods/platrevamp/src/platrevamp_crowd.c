/*
 * platrevamp_crowd.c -- how many people the overworld may hold, and what happens
 * when it is asked for one more than that.
 *
 * The overworld was written for one player and the handful of scripted NPCs a
 * map file lists. Four pools bound it, all of them sized at map load:
 *
 *   the map-object table    MapObjectMan_New(fieldSystem, 64, 5)  field_map_change.c
 *   the animation managers  FieldEffectManager_InitAnimManagerList(.., 80)
 *   the texture pool        ov5_021ECC20(.., 32, preload + 3, ..) overlay005/fieldmap.c
 *   the billboard queues    sized from the object table, so they follow it
 *
 * The animation list was not in this project's inventory of them. It was found
 * by the assertion trap below, with a synthetic crowd of 32 walking on a map
 * whose own NPCs were also moving -- which is the argument for the traps in one
 * sentence, because nothing else in the build would have said so.
 *
 * None of the four refuses politely. The texture pool's allocator returns NULL
 * and TextureResourceManager_AddTexture writes through it on the next line. The
 * other three report through GF_ASSERT, and GF_ASSERT on this port was worth
 * nothing: ErrorHandling_AssertFail speaks only when the DS comm stack is up,
 * which on a host it never is, so the assertion returned quietly and the caller
 * carried on into the state it had just ruled out.
 *
 * So this file is the words first and the number second. It holds:
 *
 *   - the capacities, so raising one is an edit here and an environment variable
 *     for a run that wants to probe a different one;
 *   - a trap on the texture pool's NULL, which the engine has no answer to;
 *   - a trap on the engine's own assertions, which is where the other three
 *     pools already report and where nothing was listening;
 *   - a trap on a heap running out, which is the same silence one level down
 *     (Heap_Alloc's AllocFail is written exactly like ErrorHandling_AssertFail)
 *     and is what a raised capacity runs into first.
 *
 * The client half of the same ceiling is entity.h's slot cap and the free-slot
 * check in platrevamp_boot.c's spawn path: a crowd past what the table holds is
 * refused before the glue calls into the engine, so in ordinary play the traps
 * below are unreachable. They exist for the run where that is wrong.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nitro.h>

#include "pc_field_tex.h" /* the field's texture pool, the engine's knobs */

#include "../../../include/endpoint.h"
#include "../../../include/platform.h"

/* What this build uses. The engine's own numbers are 64 objects, 32 texture
 * slots, 80 animation managers and 160 system tasks.
 *
 * MEASURED 2026-10-02 over the forty busiest maps the warp graph reaches
 * (most authored objects first, Union Room and Fight Area left out because
 * they end a sweep on their own), one boot a configuration with a synthetic
 * crowd standing on the player and stepping, counting every engine assertion:
 *
 *   objects anims tasks | nobody  12   24        48         64
 *      80     88   160  |   27    95   crash     crash
 *      80     88   512  |   13     -   172       848
 *     160    200   160  |   40   crash crash     crash
 *     128    160   512  |    -     -     -         7
 *     160    200   256  |    -     -     -        40
 *     160    200   320  |    -     -     -         0
 *     160    200   512  |    0     -     0         0          0
 *
 * THE TASK POOL WAS THE CEILING NOBODY HAD LISTED. Every map object holds a
 * system task for as long as it exists and every animation manager holds
 * another, so a bigger table with the engine's 160 tasks was WORSE than a
 * small one: the asserts 6.7.2 read as the animation list running out were
 * mostly this, and a move task that failed left a NULL that the next map
 * change dereferenced. With the tasks sized, 160 objects and 200 managers
 * hold 64 players on every one of the forty maps, and the base game's own
 * overflow on its busiest maps (13 to 40 asserts with nobody else there) is
 * gone too.
 *
 * The cost is FIELD1 and FIELD2 per map (a table slot is 236 bytes of the
 * one and 296 of the other, a manager 232 of the first) and 11 KB of the
 * arena's tail for the tasks: Jubilife settles at 68,748 bytes of FIELD1
 * free against 119,904 at the old sizes, and the arena keeps 60,600 bytes
 * nothing touches after boot. FIELD1 is the budget to watch -- what runs it
 * out is not anything resident but the sheets loading at once, which
 * platrevamp_boot.c's body pump paces.
 *
 * Each can be moved for one run with the environment variable beside it, and
 * each accepts values BELOW the engine's own, which is the only way to reach a
 * wall on purpose: tests/crowd_test.sh starves the object table to prove the
 * trap is loud, and a value that low in a real run is loud rather than silent,
 * which is the whole point of the traps. */
#define PLATREVAMP_MAP_OBJECTS_DEFAULT 160
/* The texture pool is the engine's now (pc_field_tex.h): PC_FIELD_TEX_SLOTS,
 * which platrevamp_field_tex_apply sets to 64 unless a run says otherwise. */
#define PLATREVAMP_OVERWORLD_ANIMS_DEFAULT 200

/* A failed engine assertion is reported and counted; PLATREVAMP_ASSERT=fatal stops
 * on the first one instead.
 *
 * Stopping was the going-in default and the measurement took it away: on the
 * five busiest maps in the game the base game trips its own assertions with no
 * crowd on them at all -- 35 of them at the engine's own capacities, every one
 * `MapObjectMan_AddMapObjectFromHeader` returning NULL because the map's own
 * streamed objects do not fit in a 64-slot table. That is a missing NPC, not a
 * corrupted heap, and a client that aborts where the cartridge shipped a shrug
 * is a worse client. So: loud by default, fatal on request, and the two failures
 * that are NOT survivable -- a heap with no room and the texture pool's NULL --
 * stop the process whatever this says. */
enum {
    ASSERT_FATAL = 1,
    ASSERT_WARN = 0,
};

/* A ceiling out of the environment. Every caller of this is a door -- the
 * three below resize the engine's own map-object, texture and animation
 * tables -- so the read goes through platrevamp_dev_env (endpoint.h) and a
 * release keeps the numbers it was built with whatever the environment says. */
static int env_int(const char *name, int fallback, int lo, int hi)
{
    const char *v = platrevamp_dev_env(name);
    char *end;
    long n;

    if (v == NULL || v[0] == '\0') {
        return fallback;
    }

    n = strtol(v, &end, 0);
    if (*end != '\0' || n < lo || n > hi) {
        fprintf(stderr,
                "platrevamp: %s=%s is not a count in [%d,%d]; using %d\n",
                name, v, lo, hi, fallback);
        fflush(stderr);
        return fallback;
    }

    return (int)n;
}

/* How many map objects one map may hold at once: the local player, every
 * scripted NPC the map file lists, and every remote player drawn on it. The
 * table is sizeof(MapObject) * N out of HEAP_ID_FIELD2 (0x1C000), and the
 * billboard queues that follow it are three more arrays of the same length out
 * of HEAP_ID_FIELD1 (0x20000), so this number is spent four times over. */
int platrevamp_map_object_capacity(void)
{
    static int cached;

    if (cached == 0) {
        cached = env_int("PLATREVAMP_MAP_OBJECTS", PLATREVAMP_MAP_OBJECTS_DEFAULT, 16, 1024);
    }

    return cached;
}

/* How many distinct overworld appearances may be resident. Keyed by graphics
 * id, not by object: a crowd wearing one of two trainer models costs two slots
 * however many people are standing in it (ov5_021ED334 returns early when the
 * id is already loaded). The engine reserves preloadCount + 3 of these for the
 * map's own preloads, so the free-for-anyone half is what is left. The number
 * is the engine's knob, PC_FIELD_TEX_SLOTS. */
int platrevamp_texture_slot_capacity(void)
{
    return pc_field_tex_slots();
}

/* What this client asks the engine's field for, before the first map: 64
 * texture slots and three VRAM banks. Set only where a run has not said
 * otherwise, so PC_FIELD_TEX_SLOTS=4 in tests/crowd_test.sh still starves the
 * pool and a player's own environment still wins. Called from NitroMain
 * beside platrevamp_mixer_apply (patches/src/main.c.patch), the same hook the
 * mixer's rate is asked for from. */
void platrevamp_field_tex_apply(void)
{
    mmo_plat_setenv("PC_FIELD_TEX_SLOTS", "64", 0);
    mmo_plat_setenv("PC_FIELD_TEX_BANKS", "3", 0);
}

/* How many overworld animation managers a map may have running. Every map object
 * that is animating -- which is every remote player who is walking -- holds one,
 * and FieldEffectManager_InitAnimManager asserts on the NULL it gets when the
 * list is empty. This was not in anyone's inventory of the crowd ceilings; it was
 * found by the assertion trap, with a crowd of 32 on a map that also had its own
 * NPCs moving. The engine's number is 80 (112 in the Distortion World, which is
 * left alone: it is a one-room set piece with no remote players in it). */
int platrevamp_overworld_anim_capacity(void)
{
    static int cached;

    if (cached == 0) {
        cached = env_int("PLATREVAMP_OVERWORLD_ANIMS", PLATREVAMP_OVERWORLD_ANIMS_DEFAULT, 16, 512);
    }

    return cached;
}

/* How many system tasks the main loop may hold: the engine's MAIN_TASK_MAX,
 * 160, carved once from the arena at boot (patches/src/system.c). Every map
 * object holds one for as long as it exists (its move task), and every
 * running movement command and field effect holds another, so this is a
 * crowd ceiling too -- the fifth, found 2026-10-02 by a sweep of the forty
 * busiest maps: at 24 remote players MapObjectMan_AddMoveTask's GF_ASSERT
 * fired, and the object it had just built kept a NULL task that
 * SysTask_Delete dereferenced at the next map change. A task is 4 bytes of
 * index and one SysTask, out of the arena's tail. */
#define PLATREVAMP_MAIN_TASKS_DEFAULT 512

u32 platrevamp_main_task_capacity(void)
{
    static int cached;

    if (cached == 0) {
        cached = env_int("PLATREVAMP_MAIN_TASKS", PLATREVAMP_MAIN_TASKS_DEFAULT, 160, 4096);
    }

    return (u32)cached;
}

/* Shared by the traps below. Frame 0 is this function, frame 1 is the trap that
 * called it and frame 2 is the engine function that failed; the frames past that
 * say which screen or task it was reached from. `addr2line -e
 * mmo/build/fused/pokeplatinum <addr>...` resolves the lot. */
static void report(const char *what, long count)
{
    void *frames[10];
    int depth, i;

    depth = mmo_plat_backtrace(frames, (int)(sizeof frames / sizeof frames[0]));

    fprintf(stderr, "platrevamp: %s (%ld so far), at", what, count);
    for (i = 2; i < depth; i++) {
        fprintf(stderr, " %p", frames[i]);
    }
    fprintf(stderr, "\n");
    fflush(stderr);
}

static int assert_mode(void)
{
    static int mode = -1;

    if (mode < 0) {
        const char *v = platrevamp_dev_env("PLATREVAMP_ASSERT");
        mode = (v != NULL && strcmp(v, "fatal") == 0) ? ASSERT_FATAL : ASSERT_WARN;
    }

    return mode;
}

/* Stop the process with the reason already printed above. */
static void stop(void)
{
    fprintf(stderr,
            "platrevamp: this build stops here -- on a console the game would have"
            " shown an error screen and reset, and on a host it used to carry on"
            " into the state the check ruled out.\n"
            "platrevamp: addr2line -e mmo/build/fused/pokeplatinum resolves the"
            " addresses above.\n");
    fflush(stderr);
    abort();
}

/* The texture pool had no free slot. The caller is about to write through the
 * NULL it was handed, so there is nothing to return to and nothing to survive:
 * say which pool, how big it is and how to make it bigger, and stop here rather
 * than in the memcpy. */
void platrevamp_texture_pool_full(int id)
{
    fprintf(stderr,
            "platrevamp: the overworld texture pool is full -- %d slots, all taken,"
            " and graphics id %d wanted one more.\n"
            "platrevamp: raise PC_FIELD_TEX_SLOTS (up to 128; this client asks for 64"
            " in platrevamp_field_tex_apply) or draw fewer distinct appearances at"
            " once.\n",
            platrevamp_texture_slot_capacity(), id);
    fflush(stderr);
    stop();
}

/* The engine's assertions, which on this port were being thrown away.
 * ErrorHandling_AssertFail's own body only speaks when CommManager is up, so a
 * failed GF_ASSERT on a host returned quietly and the caller carried on into
 * whatever the assertion existed to prevent. This is called before that body. */
void platrevamp_engine_assert_failed(const void *caller)
{
    static long count;
    extern void ErrorHandling_AssertFail(void);

    report("engine assertion failed", ++count);
    /* Retail's assert carries no file or line, so the one thing that names
     * the asserter is where it will return to. Printed as an offset from
     * ErrorHandling_AssertFail, which is in the same image whatever the
     * loader did with the base, so a log from any machine resolves against
     * this build's symbol table (nm on the .exe or the elf). */
    fprintf(stderr, "platrevamp:   the asserter returns to ErrorHandling_AssertFail%+ld (%p)\n",
            (long)((const char *)caller - (const char *)ErrorHandling_AssertFail),
            caller);
    fflush(stderr);
    if (assert_mode() == ASSERT_FATAL) {
        stop();
    }
}

/* A heap had no room. The engine's own AllocFail() is the same silence as the
 * assertion above -- it speaks only with the DS comm stack up -- and Heap_Alloc
 * then returns NULL to a caller that mostly asserts on it and carries on. On a
 * cartridge every heap size was fixed at build time and this could not happen,
 * and no run of this build at the engine's own capacities has ever seen it: it
 * is reachable only by raising something, which is why it stops the process
 * outright rather than being counted like an assertion. What it looks like
 * without the trap is a map load that simply never finishes. */
void platrevamp_engine_heap_full(u32 heapID, u32 size)
{
    static long count;

    fprintf(stderr, "platrevamp: heap %lu had no room for %lu bytes\n",
            (unsigned long)heapID, (unsigned long)size);
    report("a heap is full", ++count);
    stop();
}
