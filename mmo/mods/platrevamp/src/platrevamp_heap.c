/*
 * platrevamp_heap.c -- how much memory the field is allowed, on a machine that is
 * not a cartridge.
 *
 * The engine carves every heap out of one 4 MB arena, because that is all a DS
 * has. `Heap_InitSystem` takes four top-level heaps from the main arena --
 * SYSTEM, SAVE, DEBUG and APPLICATION -- and everything a screen needs is then a
 * child of APPLICATION, created on the way in and destroyed on the way out. The
 * field's three are FIELD1, FIELD2 and FIELD3, and they are what bound a crowd:
 * the map-object table comes out of FIELD2 at 296 bytes a slot, and the
 * billboard queues (236 bytes a slot) and the overworld animation managers (232
 * each) out of FIELD1.
 *
 * FIELD1's size is not the constant it looks like. `HEAP_SIZE_FIELD1` (0x20000)
 * is used at exactly one site -- clear_game.c, the hall-of-fame sequence -- and
 * the field's own FIELD1 is created at overlay005/fieldmap.c from
 * `fieldSystem->mapLoadMode->unk_04`, which is 0xC4000 for four of the five
 * load modes in field_map_change.c's sMapLoadMode[] and 0xA0000 for the fifth.
 * So the number to move is per load mode, and the hook below takes the engine's
 * own size and returns it adjusted rather than replacing it: a mode the engine
 * deliberately made smaller stays smaller by the same amount.
 *
 * Which walls are ours to move, and which are not:
 *
 *   - A CHILD of APPLICATION may grow into whatever APPLICATION is not using
 *     while that screen is up. That is a plain arithmetic budget with a number
 *     on it -- `PLATREVAMP_HEAP_REPORT=1` prints it -- and it is where the field's
 *     headroom comes from.
 *   - APPLICATION itself may grow into whatever the main arena is not using.
 *     The arena is the 4 MB main-RAM mapping the port makes at 0x02000000
 *     (armrec_rt.h: ARM_MAIN_RAM_BASE/SIZE), running from SDK_MAIN_ARENA_LO to
 *     HW_MAIN_MEM_MAIN_END, and both ends are fixed before any of our code runs.
 *     The report prints what is left of it too.
 *   - Nothing here moves a wall that is the console's LAYOUT rather than its
 *     size. VRAM banks, OAM's 128 sprites, the four background layers and the
 *     palettes are hardware-shaped registers the port emulates at their real
 *     addresses; they are not allocations and no heap number changes them.
 *
 * So this file holds the adjustments, an environment variable per heap to move
 * one for a run, and the report that says what a real map load actually costs --
 * because a heap number chosen without that is a guess, and the failure it buys
 * is a map that never finishes loading.
 */

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/heap.h"
#include "heap.h"

#include "../../../include/endpoint.h"

/* How much bigger than the engine's own each field heap is built, in bytes.
 *
 * These are adjustments and not sizes: the engine's number for FIELD1 varies by
 * map load mode (above), so an absolute would flatten a distinction the engine
 * made on purpose. Zero here is exactly the engine's behaviour.
 *
 * The budget they are spent from is APPLICATION's free space with the field up,
 * measured rather than assumed -- see mods/platrevamp/README.md for the numbers and
 * how they were taken. FIELD1 gets the larger share because that is where a
 * crowd is spent: 6.7.2 found the strictest map load leaving about 7 KB of it,
 * which is twelve remote players' worth of billboard queues and animation
 * managers and no more.
 *
 * Each moves for one run with the variable beside it, taking a signed byte count
 * that strtol reads at base 0 -- so `PLATREVAMP_HEAP_FIELD1_EXTRA=0` is the engine's
 * own heap and `=-0x4000` is a smaller one, which is the only way to reach the
 * wall on purpose. The heap trap in platrevamp_crowd.c is what says so when a run
 * does.
 *
 * FIELD1 was +0x14000 until a session entering Jubilife with the hgss package
 * stopped in FieldMap_Init's map-texture load, "heap 4 had no room for 1668
 * bytes": the area's textures are read whole into FIELD1 before upload, and
 * hgss's set for that area peaks above what +0x14000 leaves, though the map
 * settles with 69 KB free. +0x18000 was the first step that loaded
 * (2026-10-04, online, 160 objects and 200 animation managers); +0x1E000
 * keeps 24 KB past it for areas nobody has measured. */
#define PLATREVAMP_HEAP_FIELD1_EXTRA_DEFAULT 0x1E000
#define PLATREVAMP_HEAP_FIELD2_EXTRA_DEFAULT 0x4000
#define PLATREVAMP_HEAP_FIELD3_EXTRA_DEFAULT 0

/* And how much bigger APPLICATION itself is, which is where the two above are
 * spent from. Deliberately a little more than their sum: creating a child of an
 * expanding heap costs a block header each, and the point of taking the raise
 * from the arena rather than from APPLICATION's own spare is that no allocation
 * that fitted before may stop fitting.
 *
 * The main arena is the port's 4 MB main-RAM mapping and it is carved exactly
 * once, at boot, by Heap_InitSystem and the handful of allocations InitSystem
 * makes after it -- measured with the field up, its unused tail never moves.
 * That tail is the budget: it was 178,360 bytes untouched, and with the
 * reserve below kept back the most APPLICATION can take is 0x23C30 (the same
 * on Linux and Windows). This is 0x1000 over the field raises' sum and short of
 * that ceiling, so the clamp never fires and APPLICATION keeps the ~70 KB
 * spare the trade table's and the Underground's heaps are taken from. */
#define PLATREVAMP_HEAP_APPLICATION_EXTRA_DEFAULT 0x23000

/* What is left of the arena for the allocations InitSystem makes after the heaps
 * -- four task managers and the filesystem table -- plus room to spare. The raise
 * is clamped to keep this much back, and says so rather than silently taking a
 * heap the port then cannot boot with. */
#define PLATREVAMP_ARENA_RESERVE 0x10000

/* An adjustment past this is a typo rather than an intent: every field heap
 * lives inside APPLICATION (0x10D800) and none of them has any business moving
 * by half of it. The floor is what a heap is clamped to if an adjustment would
 * take it below one. */
#define PLATREVAMP_HEAP_EXTRA_LIMIT 0x80000
#define PLATREVAMP_HEAP_FLOOR 0x1000

int platrevamp_heap_report_enabled(void);

/* An adjustment out of the environment. Every caller of this is a door: a heap
 * sized from outside is one a player could shrink until a map load fails, so
 * the read goes through platrevamp_dev_env (endpoint.h) and a release keeps the
 * defaults above. */
static long env_delta(const char *name, long fallback)
{
    const char *v = platrevamp_dev_env(name);
    char *end;
    long n;

    if (v == NULL || v[0] == '\0') {
        return fallback;
    }

    n = strtol(v, &end, 0);
    if (*end != '\0' || n < -PLATREVAMP_HEAP_EXTRA_LIMIT || n > PLATREVAMP_HEAP_EXTRA_LIMIT) {
        fprintf(stderr,
                "platrevamp: %s=%s is not a byte adjustment in [-%#x,%#x]; using %#lx\n",
                name, v, PLATREVAMP_HEAP_EXTRA_LIMIT, PLATREVAMP_HEAP_EXTRA_LIMIT, fallback);
        fflush(stderr);
        return fallback;
    }

    return n;
}

static long field_extra(int which, const char *name, long fallback)
{
    static long cached[3];
    static int have[3];

    if (!have[which]) {
        cached[which] = env_delta(name, fallback);
        have[which] = 1;
    }

    return cached[which];
}

/* The size a field heap is created at, given the size the engine asked for.
 * Called from the sites that used to pass their own number straight to
 * Heap_Create: fieldmap.c for FIELD1, field_system.c for FIELD2 and FIELD3. A
 * heap this does not know keeps the engine's number untouched. */
u32 platrevamp_heap_size(int heapID, u32 engineSize)
{
    static u32 said[3];
    long extra;
    u32 built;
    int which;
    const char *name;

    switch (heapID) {
    case HEAP_ID_FIELD1:
        which = 0;
        name = "FIELD1";
        extra = field_extra(0, "PLATREVAMP_HEAP_FIELD1_EXTRA", PLATREVAMP_HEAP_FIELD1_EXTRA_DEFAULT);
        break;
    case HEAP_ID_FIELD2:
        which = 1;
        name = "FIELD2";
        extra = field_extra(1, "PLATREVAMP_HEAP_FIELD2_EXTRA", PLATREVAMP_HEAP_FIELD2_EXTRA_DEFAULT);
        break;
    case HEAP_ID_FIELD3:
        which = 2;
        name = "FIELD3";
        extra = field_extra(2, "PLATREVAMP_HEAP_FIELD3_EXTRA", PLATREVAMP_HEAP_FIELD3_EXTRA_DEFAULT);
        break;
    default:
        return engineSize;
    }

    if (extra < 0 && (u32)(-extra) + PLATREVAMP_HEAP_FLOOR > engineSize) {
        built = PLATREVAMP_HEAP_FLOOR;
    } else {
        built = (u32)((long)engineSize + extra);
    }

    /* Say what this heap was actually built at, beside the number the engine
     * asked for. Printed from inside the engine's own Heap_Create site, so the
     * line is absent or unchanged if the patch that routes it here stops being
     * applied -- which is the failure mode a raise has, and it is silent. Once
     * per heap per distinct engine size: FIELD1's varies by map load mode and a
     * line per map load would bury it. */
    if (platrevamp_heap_report_enabled() && said[which] != engineSize) {
        said[which] = engineSize;
        fprintf(stderr,
                "platrevamp: field heap %s -- engine %#x, built %#x (%s%#lx)\n",
                name, engineSize, built, extra < 0 ? "-" : "+",
                extra < 0 ? -extra : extra);
        fflush(stderr);
    }

    return built;
}

/* Adjust the top-level heap sizes before Heap_InitSystem carves them out of the
 * main arena. Called from system.c's InitHeapSystem with a writable copy of its
 * own sHeapInitParams[], which is a const table on a console because on a console
 * there was nothing to decide.
 *
 * Only APPLICATION moves. SYSTEM, SAVE and DEBUG are left exactly as they are:
 * nothing measured here allocates from them under pressure, and a heap that has
 * never been short is not a heap to spend arena on.
 *
 * The raise is clamped to what the arena actually has, minus a reserve for the
 * allocations InitSystem makes after this point. A clamp is reported: a client
 * quietly running with less than the size its own source names is exactly the
 * kind of thing that turns into an unreproducible map-load failure later. */
void platrevamp_heap_resize_templates(HeapParam *params, u32 count)
{
    long extra = env_delta("PLATREVAMP_HEAP_APPLICATION_EXTRA",
                           PLATREVAMP_HEAP_APPLICATION_EXTRA_DEFAULT);
    u32 arenaLo = (u32)(uintptr_t)OS_GetArenaLo(OS_ARENA_MAIN);
    u32 arenaHi = (u32)(uintptr_t)OS_GetArenaHi(OS_ARENA_MAIN);
    u32 wanted = 0;
    u32 room;
    u32 i;
    int found = 0;

    for (i = 0; i < count; i++) {
        wanted += params[i].size;
    }

    room = arenaHi - arenaLo;
    if (room < wanted + PLATREVAMP_ARENA_RESERVE) {
        room = 0;
    } else {
        room -= wanted + PLATREVAMP_ARENA_RESERVE;
    }

    if (extra > 0 && (u32)extra > room) {
        fprintf(stderr,
                "platrevamp: APPLICATION asked for %#lx more than the engine's, the"
                " arena has %#x to give; taking that instead\n",
                extra, room);
        fflush(stderr);
        extra = (long)room;
    }

    for (i = 0; i < count; i++) {
        if (params[i].size == HEAP_SIZE_APPLICATION) {
            params[i].size = (u32)((long)params[i].size + extra);
            found = 1;
        }
    }

    if (!found) {
        fprintf(stderr,
                "platrevamp: no APPLICATION heap in the engine's %u templates --"
                " the field heaps are on the engine's own budget this run\n",
                (unsigned)count);
        fflush(stderr);
    }

    if (platrevamp_heap_report_enabled()) {
        fprintf(stderr,
                "platrevamp: heaps at init -- arena %#x, templates %#x, APPLICATION"
                " +%#lx, arena left %#x\n",
                arenaHi - arenaLo, wanted, extra,
                (unsigned)(arenaHi - arenaLo - wanted - (u32)extra));
        fflush(stderr);
    }
}

/* What a real map load actually costs, printed under PLATREVAMP_HEAP_REPORT=1.
 *
 * `HeapExp_FndGetTotalFreeSize` is the engine's own accessor and answers 0 for a
 * heap that does not currently exist, which is the honest answer for a field
 * heap between map loads -- the field destroys all three on the way out. The two
 * lines that decide anything are APPLICATION's, which is the budget the field
 * heaps are spent from, and the arena's, which is the budget APPLICATION itself
 * would have to be spent from. */
void platrevamp_heap_report(const char *when)
{
    static const struct {
        int id;
        const char *name;
    } watched[] = {
        { HEAP_ID_APPLICATION, "APPLICATION" },
        { HEAP_ID_FIELD1, "FIELD1" },
        { HEAP_ID_FIELD2, "FIELD2" },
        { HEAP_ID_FIELD3, "FIELD3" },
    };
    unsigned i;
    u32 arenaLo = (u32)(uintptr_t)OS_GetArenaLo(OS_ARENA_MAIN);
    u32 arenaHi = (u32)(uintptr_t)OS_GetArenaHi(OS_ARENA_MAIN);

    fprintf(stderr, "platrevamp: heaps at %s -- arena free %u", when,
            (unsigned)(arenaHi - arenaLo));
    for (i = 0; i < sizeof watched / sizeof watched[0]; i++) {
        fprintf(stderr, ", %s free %u", watched[i].name,
                (unsigned)HeapExp_FndGetTotalFreeSize((u32)watched[i].id));
    }
    fprintf(stderr, "\n");
    fflush(stderr);
}

int platrevamp_heap_report_enabled(void)
{
    static int on = -1;

    if (on < 0) {
        const char *v = getenv("PLATREVAMP_HEAP_REPORT");
        on = (v != NULL && v[0] != '\0' && v[0] != '0');
    }

    return on;
}

/* ---- the communication heap -------------------------------------------- *
 *
 * HEAP_ID_COMMUNICATION is made by the radio coming up (comm_manager.c makes it
 * at 0xF000 for wireless and 0x7080 for the field's own link modes) and this
 * client never brings a radio up: its group is a server. But the engine code
 * those modes run is unchanged, and three features go through the engine's own
 * command dispatcher -- the trade table, the Underground and the link contest
 * -- whose manager `CommCmd_Init` allocates from that heap the first time it is
 * asked. With no heap there is no allocation, and the failure is not a refusal:
 * `Heap_Alloc` asserts and hands back NULL, `CommCmd_Init` writes through it and
 * the process dies with a fatal signal inside the SDK's expanded heap. That is
 * what a link contest did on every seat, on the frame `Contest_SetUpLinkContest`
 * registered the contest's own sixteen-entry table (measured 2026-09-10).
 *
 * Counted rather than made once per feature, because two of them can be up in
 * one session and each had its own answer: the trade table made one and kept it
 * for the process, the Underground made and destroyed one per descent, and a
 * contest made none. A second `Heap_CreateAtEnd` on a live id asserts and
 * returns FALSE, so whichever ran second lost.
 *
 * The dispatcher's manager is freed on the last put, before the heap goes. It
 * is a static inside the engine (`sCommCmdManager`) that is only allocated when
 * it is NULL, so a heap destroyed out from under it leaves every later
 * `CommCmd_Init` writing into memory APPLICATION has handed to somebody else.
 */

/* unk_02032798.c: the command dispatcher's own teardown, which is the only
 * thing that puts `sCommCmdManager` back to NULL. */
extern void sub_020327E0(void);

static int s_comm_heap_users;

int platrevamp_comm_heap_take(u32 size)
{
    if (s_comm_heap_users > 0) {
        s_comm_heap_users++;
        return 1;
    }
    if (!Heap_CreateAtEnd(HEAP_ID_APPLICATION, HEAP_ID_COMMUNICATION, size)) {
        printf("platrevamp: no room for the communication heap (%#x wanted,"
               " APPLICATION had %#x)\n", (unsigned)size,
               (unsigned)HeapExp_FndGetTotalFreeSize(HEAP_ID_APPLICATION));
        return 0;
    }
    s_comm_heap_users = 1;
    return 1;
}

void platrevamp_comm_heap_put(void)
{
    if (s_comm_heap_users <= 0)
        return;
    if (--s_comm_heap_users > 0)
        return;
    sub_020327E0();
    Heap_Destroy(HEAP_ID_COMMUNICATION);
}
