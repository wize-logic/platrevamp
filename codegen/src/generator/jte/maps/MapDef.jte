@import de.fiereu.platrevamp.codegen.maps.ParsedMap
@import de.fiereu.platrevamp.codegen.maps.RenderUtil

@param String packageName
@param String objectName
@param ParsedMap map
package ${packageName}

import de.fiereu.platrevamp.common.HealLocation
import de.fiereu.platrevamp.common.Tile2D
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.EncounterMethod
import de.fiereu.platrevamp.common.enums.EncounterType
import de.fiereu.platrevamp.common.enums.Lighting
import de.fiereu.platrevamp.common.enums.MapType
import de.fiereu.platrevamp.common.enums.MovementType
import de.fiereu.platrevamp.common.enums.Weather
import de.fiereu.platrevamp.maps.BgEventDef
import de.fiereu.platrevamp.maps.MapCoordScript
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.MapFrameScript
import de.fiereu.platrevamp.maps.NpcDef
import de.fiereu.platrevamp.maps.WarpTile
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.maps.EncounterVariant
import de.fiereu.platrevamp.maps.HeadbuttTree
import de.fiereu.platrevamp.maps.RockSmashRubble
import de.fiereu.platrevamp.maps.WildEncounterForms
import de.fiereu.platrevamp.maps.WildEncounterOverride
import de.fiereu.platrevamp.maps.WildEncounterSlot
import de.fiereu.platrevamp.maps.WildEncounterTable
import de.fiereu.platrevamp.net.game.packets.MapData

internal val ${objectName}: MapDef =
    MapDef(
        name = "${map.getSourceName()}",
        regionId = ${map.getRegion()}.toByte(),
        bankId = ${map.getBank()}.toByte(),
        mapId = ${map.getIndex()}.toByte(),
        width = ${map.getWidth()},
        height = ${map.getHeight()},
        paletteIdx1 = ${map.getPaletteIdx1()},
        paletteIdx2 = ${map.getPaletteIdx2()},
        unknownShort = ${map.getMusicId()},
        unknownByte = ${map.getMapsecId()},
        borderTiles = ${RenderUtil.INSTANCE.borderTiles(map.getBorderTiles())},
        blockData = "${map.getBlockData()}",
        behaviorData = "${map.getBehaviorData()}",
        wildEncounters = ${RenderUtil.INSTANCE.encounters(map.getEncounters())},
        wildEncounterForms = ${RenderUtil.INSTANCE.encounterForms(map.getEncounterForms())},
        lighting = ${map.getLighting()},
        weather = ${map.getWeather()},
        mapType = ${map.getMapType()},
        encounterType = ${map.getEncounterType()},
        connections = ${RenderUtil.INSTANCE.connections(map.getConnections())},
        warps = ${RenderUtil.INSTANCE.warps(map.getWarps())},
        npcs = ${RenderUtil.INSTANCE.npcs(map.getVisibleNpcs())},
        bgEvents = ${RenderUtil.INSTANCE.bgEvents(map.getBgEvents())},
        onTransitionScript = "${map.getOnTransitionScript()}",
        healLocation = ${RenderUtil.INSTANCE.healLocation(map.getHealLocation())},
        onFrameScripts = ${RenderUtil.INSTANCE.frameScripts(map.getOnFrameScripts())},
        coordScripts = ${RenderUtil.INSTANCE.coordScripts(map.getCoordScripts())},
        staticSite = "${map.getStaticSite()}",
@if(map.getFlyAllowed())
        flyAllowed = true,
@endif
@if(!map.getTerrainRef().isEmpty())
        hasGrass = ${map.getHasGrass()},
        terrain = ${map.getTerrainRef()},
        headbuttTrees = ${RenderUtil.INSTANCE.headbuttTrees(map.getHeadbuttTrees())},
        rubble = ${RenderUtil.INSTANCE.rubble(map.getRubble())},
@endif
    )
