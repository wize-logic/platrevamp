/*
 * pc/src/pc_field_sky.c -- which maps are under the sky (pc_field_sky.h).
 */

#include <nitro.h>

#include "map_header.h"

#include "pc_field_sky.h"

/* enum MapType's MAP_TYPE_UNDERGROUND. The enum lives in
 * build/rom/res/field/maps/headers.h, which is the header table itself and cannot be
 * included twice into one program; the Underground's battle background is
 * FOREST, so the type is the only thing that says it is under the ground. */
#define SKY_MAP_TYPE_UNDERGROUND 6

enum pc_field_place pc_field_place(int mapHeaderID)
{
    if (MapHeader_IsBuilding(mapHeaderID)) {
        return PC_FIELD_INDOORS;
    }
    if (MapHeader_GetMapType(mapHeaderID) == SKY_MAP_TYPE_UNDERGROUND) {
        return PC_FIELD_CAVE;
    }
    switch (MapHeader_GetBattleBG(mapHeaderID)) {
    case BACKGROUND_PLAIN:
    case BACKGROUND_WATER:
    case BACKGROUND_CITY:
    case BACKGROUND_FOREST:
    case BACKGROUND_MOUNTAIN:
        return PC_FIELD_OPEN;
    case BACKGROUND_SNOW:
        return PC_FIELD_SNOW;
    case BACKGROUND_CAVE_1:
    case BACKGROUND_CAVE_2:
    case BACKGROUND_CAVE_3:
        return PC_FIELD_CAVE;
    default:
        return PC_FIELD_INDOORS;
    }
}

int pc_field_sunlit(int mapHeaderID)
{
    enum pc_field_place place;

    if (MapHeader_IsOutdoors(mapHeaderID)) {
        return 1;
    }
    if (!MapHeader_IsCave(mapHeaderID)) {
        return 0;
    }
    place = pc_field_place(mapHeaderID);
    return place == PC_FIELD_OPEN || place == PC_FIELD_SNOW;
}
