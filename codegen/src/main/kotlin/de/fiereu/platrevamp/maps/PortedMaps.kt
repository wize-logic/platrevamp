package de.fiereu.platrevamp.maps

import de.fiereu.platrevamp.common.enums.Lighting
import de.fiereu.platrevamp.common.enums.MapType
import de.fiereu.platrevamp.common.enums.Weather
import de.fiereu.platrevamp.maps.generated.ported.terrain.GOLDENROD
import de.fiereu.platrevamp.maps.generated.ported.terrain.GOLDENROD_POKECENTER_1F

/**
 * Maps that reached the client out of another cartridge and have no generated source here yet.
 *
 * The generated maps come from reading a game this repository can parse end to end. A PORTED map
 * arrives the other way round: `mmo/tools/portmap.py` converts it into the client's own archives
 * out of the player's image, and the engine draws it from there. So the client already has the
 * geometry, the textures, and the collision, which rides in the land data as bit 15 of every tile.
 *
 * What the server needs is a row saying the map EXISTS, because `WarpService` checks that before it
 * moves anyone ("Moving the player onto one we do not have would strand it there"), and a
 * [TerrainPlane] so that walking on it is checked rather than waved through — `MovementService`
 * reads `tileAt(x, y) ?: return true`, so a tile the server has no record of is a tile it allows.
 *
 * The plane is not carried in this repository. It is generated at build time out of the HeartGold
 * decompilation, translated through `mmo/TERRAIN_MAP` into the same bytes the porter writes into
 * the client's own archives — see `codegen/.../maps/PortedTerrainParser.kt` — which is the same
 * arrangement Sinnoh already has, where the terrain comes from the pokeplatinum decomp rather than
 * from anyone's cartridge.
 *
 * Registering a map here is still a manual step, and deliberately: the wire address a ported map
 * answers to is a decision, not something the cartridge knows.
 */
object PortedMaps {

  fun loadInto(maps: MapManager) {
    // Goldenrod City, out of Heart Gold / SoulSilver. Six cells of that game's 47x17 overworld,
    // cut into a 3x2 matrix of their own, which is 96x64 tiles. Its header on the client is 594,
    // and a header is split across the two bytes a packet has for it, so the wire address is
    // bank 2 map 82.
    maps.register(
        MapDef(
            regionId = 3,
            bankId = 2,
            mapId = 82,
            width = GOLDENROD.width,
            height = GOLDENROD.height,
            lighting = Lighting.REGULAR,
            weather = Weather.REGULAR_WEATHER,
            mapType = MapType.CITY,
            terrain = GOLDENROD,
        ))

    // Goldenrod's Pokemon Center, out of the same cartridge and the same package. An interior sits
    // on a matrix of its own rather than on the overworld, so this one is a single 32x32 cell. Its
    // header on the client is 595, which is bank 2 map 83.
    //
    // It is reachable rather than only addressable: the city's door and this room's mat are a pair
    // of warp events that both crossed, and a warp is engine-driven rather than scripted, so the
    // door works without a line of script behind it.
    maps.register(
        MapDef(
            regionId = 3,
            bankId = 2,
            mapId = 83,
            width = GOLDENROD_POKECENTER_1F.width,
            height = GOLDENROD_POKECENTER_1F.height,
            lighting = Lighting.REGULAR,
            weather = Weather.REGULAR_WEATHER,
            mapType = MapType.INSIDE,
            terrain = GOLDENROD_POKECENTER_1F,
        ))
  }
}
