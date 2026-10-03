/*
 * platrevamp_grade.c -- the season and the place, laid over the world's colour.
 *
 * The engine's gl producer can grade the 3D layer before the 2D engine
 * composes the screen over it (pc_gpu3d_grade, pc/include/pc_gpu3d.h): the
 * field takes the grade and the text, the menus and the bottom screen never
 * do. The engine has no opinion about what the grade should be. This is the
 * opinion, and every input to it is something the world already states:
 *
 *   - THE SEASON is the server's rule (common Season.forMonth, the Gen 5
 *     rotation: January spring, February summer, March autumn, April
 *     winter, and round again), applied to the month the game's own clock
 *     reads -- the world's clock once the server has seated one
 *     (platrevamp_worldclock.c), the cartridge's own before that and offline.
 *     So everyone in the world stands in the same season.
 *   - THE PLACE is the map header's battle background, which is the
 *     cartridge's own statement of what kind of ground a place is. The map
 *     TYPE was the obvious key and is wrong for a third of the open sky in
 *     Sinnoh: the three lakes, Eterna Forest, Floaroma Meadow, Sendoff
 *     Spring and Spear Pillar are all MAP_TYPE_CAVE, and Lake Acuity is
 *     SNOW by its background. A ported region's headers carry their own
 *     background, crossed by name (mmo/tools/portmap.py BATTLE_BG), so
 *     Johto's routes and caves sort the same way.
 *
 * THE HOUR IS NOT AN INPUT, on purpose. Platinum already colours the hour
 * on the land and on the people (warm at dusk, blue at night -- measured
 * 2026-09-14 when the sun's first table doubled it), and the producer's
 * daylight adds only the sun's direction. A third hour tint here would be
 * the same mistake again.
 *
 * Indoors is never graded: a room is the same room in winter. The snow is
 * winter whatever the month says (Snowpoint does not thaw), and a cave is
 * its own green-grey in every season. Every grade but winter's holds the
 * pixel's brightness; winter's lift is the one thing here that makes a
 * picture lighter, a little, because a winter day is pale.
 *
 * A change of grade while the field stays up -- the month turning, a walk
 * from a route onto the water or into the snow without a warp -- leans
 * across two seconds rather than cutting. Coming back into the field (a warp,
 * a battle's end) takes the grade at once: the screen is fading in from
 * black there anyway, and a lean would be a world changing colour as it
 * appears.
 *
 * Only the gl producer draws any of this, and only with the lighting row on
 * (PC_GPU3D_LIGHT soft or full; the front door's Seasons switch);
 * PC_GPU3D_GRADE=0 turns it off, and PC_GPU3D_GRADE=T,G,S,L replaces the
 * numbers below for the eye. The line this prints when the place or the
 * season changes is what was ASKED for; whether the producer drew it is the
 * engine's exit line (`the world was graded on N of M frames`).
 */

#include <stdio.h>

#include <nitro.h>

#include "field/field_system.h"
#include "field_system.h"
#include "map_header.h"
#include "rtc.h"

#include "pc_gpu3d.h"

#include "../../../include/platform.h"

extern int platrevamp_world_clock(RTCDate *date, RTCTime *time);
extern int pc_rtc_cached_hour(int *minute);

enum grade_place {
    PLACE_NONE,     /* indoors, the Distortion World, the Frontier: as drawn */
    PLACE_OPEN,     /* under the sky: the season */
    PLACE_SNOW,     /* always winter */
    PLACE_CAVE,     /* under rock, in every season */
};

/* Temperature (+ warm), tint (+ green), saturation, lift. */
static const float kSeason[4][4] = {
    { 0.01f, 0.02f, 1.08f, 0.0f },     /* spring: fresh, a little greener */
    { 0.04f, 0.0f, 1.10f, 0.0f },      /* summer: warm and full */
    { 0.08f, 0.02f, 0.94f, 0.0f },     /* autumn: golden, a little muted */
    { -0.07f, 0.0f, 0.80f, 0.03f },    /* winter: cool and pale */
};
static const float kCave[4] = { -0.02f, 0.02f, 0.85f, 0.0f };
static const char *const kSeasonName[4] = { "spring", "summer", "autumn",
                                            "winter" };

/* Two seconds, in the clock mmo_plat_mono_ns counts. */
#define GRADE_LEAN_NS 2000000000LL

static int s_live;              /* the field was graded last frame */
static int s_key = -1;          /* season * 4 + place, for the report */
static float s_from[4], s_cur[4], s_to[4];
static long long s_since;

/* enum MapType's MAP_TYPE_UNDERGROUND. The enum lives in
 * include/data/map_headers.h, which is the header table itself and cannot be
 * included twice into one program; the Underground's battle background is
 * FOREST, so the type is the only thing that says it is under the ground. */
#define GRADE_MAP_TYPE_UNDERGROUND 6

static enum grade_place place_of(int header)
{
    if (MapHeader_IsBuilding(header))
        return PLACE_NONE;
    if (MapHeader_GetMapType(header) == GRADE_MAP_TYPE_UNDERGROUND)
        return PLACE_CAVE;
    switch (MapHeader_GetBattleBG(header)) {
    case BACKGROUND_PLAIN:
    case BACKGROUND_WATER:
    case BACKGROUND_CITY:
    case BACKGROUND_FOREST:
    case BACKGROUND_MOUNTAIN:
        return PLACE_OPEN;
    case BACKGROUND_SNOW:
        return PLACE_SNOW;
    case BACKGROUND_CAVE_1:
    case BACKGROUND_CAVE_2:
    case BACKGROUND_CAVE_3:
        return PLACE_CAVE;
    default:
        return PLACE_NONE;
    }
}

/* The season the game's clock is in, by the server's rule, or -1 before the
 * game has read a clock at all. */
static int season_now(void)
{
    RTCDate date;
    RTCTime time;

    if (!platrevamp_world_clock(&date, &time)) {
        if (pc_rtc_cached_hour(NULL) < 0)
            return -1;
        GetCurrentDate(&date);
    }
    if (date.month < 1 || date.month > 12)
        return -1;
    return (int)((date.month - 1) % 4);
}

static void report(int season, enum grade_place place, const float *g)
{
    static const char *const kPlace[4] = { "indoors", "under the sky",
                                           "in the snow", "in a cave" };
    int key = season * 4 + (int)place;

    if (key == s_key)
        return;
    s_key = key;
    if (g == NULL)
        printf("platrevamp: the season and the place ask for no grade (%s)\n",
               kPlace[place]);
    else
        printf("platrevamp: the season and the place ask for %s %s --"
               " temperature %+.2f, tint %+.2f, saturation %.2f, lift %.2f\n",
               place == PLACE_CAVE ? "any season"
                   : kSeasonName[place == PLACE_SNOW ? 3 : season],
               kPlace[place], g[0], g[1], g[2], g[3]);
}

/* Once a frame, with the field system or NULL. */
void platrevamp_grade_frame(FieldSystem *fs)
{
    static const float kNone[4] = { 0.0f, 0.0f, 1.0f, 0.0f };
    const float *want;
    enum grade_place place;
    int season, i;
    long long now;

    if (fs == NULL || fs->location == NULL
        || !FieldSystem_IsRunningFieldMap(fs)) {
        pc_gpu3d_grade(NULL);
        s_live = 0;
        return;
    }
    place = place_of((int)fs->location->mapHeaderID);
    season = season_now();
    if (season < 0 && place == PLACE_OPEN)
        place = PLACE_NONE;
    switch (place) {
    case PLACE_OPEN:
        want = kSeason[season];
        break;
    case PLACE_SNOW:
        want = kSeason[3];
        break;
    case PLACE_CAVE:
        want = kCave;
        break;
    default:
        want = kNone;
        break;
    }
    report(season < 0 ? 0 : season, place, want == kNone ? NULL : want);

    now = mmo_plat_mono_ns();
    if (!s_live) {
        for (i = 0; i < 4; i++)
            s_from[i] = s_cur[i] = s_to[i] = want[i];
        s_since = now;
        s_live = 1;
    } else if (s_to[0] != want[0] || s_to[1] != want[1]
               || s_to[2] != want[2] || s_to[3] != want[3]) {
        for (i = 0; i < 4; i++) {
            s_from[i] = s_cur[i];
            s_to[i] = want[i];
        }
        s_since = now;
    }
    {
        float t = (float)(now - s_since) / (float)GRADE_LEAN_NS;

        if (t > 1.0f)
            t = 1.0f;
        if (t < 0.0f)
            t = 0.0f;
        t = t * t * (3.0f - 2.0f * t);
        for (i = 0; i < 4; i++)
            s_cur[i] = s_from[i] + (s_to[i] - s_from[i]) * t;
    }
    /* Settled on none is none, not four numbers that change nothing: a
     * room is not a place the host asked to grade, so PC_GPU3D_GRADE's
     * fixed numbers for the eye stay out of it too. */
    if (want == kNone && s_cur[0] == kNone[0] && s_cur[1] == kNone[1]
        && s_cur[2] == kNone[2] && s_cur[3] == kNone[3])
        pc_gpu3d_grade(NULL);
    else
        pc_gpu3d_grade(s_cur);
}
