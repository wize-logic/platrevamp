@import de.fiereu.platrevamp.maps.generator.ParsedMap
@import de.fiereu.platrevamp.maps.generator.RenderUtil

@param String packageName
@param String objectName
@param ParsedMap map
package ${packageName}

import de.fiereu.platrevamp.common.Tile2D
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.EncounterType
import de.fiereu.platrevamp.common.enums.Lighting
import de.fiereu.platrevamp.common.enums.MapType
import de.fiereu.platrevamp.common.enums.MovementType
import de.fiereu.platrevamp.common.enums.Weather
import de.fiereu.platrevamp.maps.BgEventDef
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.NpcDef
import de.fiereu.platrevamp.maps.WarpTile
import de.fiereu.platrevamp.net.game.packets.MapData

internal val ${objectName}: MapDef =
    MapDef(
        regionId = ${map.getRegion()},
        bankId = ${map.getBank()},
        mapId = ${map.getIndex()},
        width = ${map.getWidth()},
        height = ${map.getHeight()},
        paletteIdx1 = ${map.getPaletteIdx1()},
        paletteIdx2 = ${map.getPaletteIdx2()},
        unknownShort = ${map.getMusicId()},
        unknownByte = ${map.getMapsecId()},
        borderTiles = ${RenderUtil.INSTANCE.borderTiles(map.getBorderTiles())},
        blockData = "${map.getBlockData()}",
        lighting = ${map.getLighting()},
        weather = ${map.getWeather()},
        mapType = ${map.getMapType()},
        encounterType = ${map.getEncounterType()},
        connections = ${RenderUtil.INSTANCE.connections(map.getConnections())},
        warps = ${RenderUtil.INSTANCE.warps(map.getWarps())},
        npcs = ${RenderUtil.INSTANCE.npcs(map.getVisibleNpcs())},
        bgEvents = ${RenderUtil.INSTANCE.bgEvents(map.getBgEvents())},
    )
