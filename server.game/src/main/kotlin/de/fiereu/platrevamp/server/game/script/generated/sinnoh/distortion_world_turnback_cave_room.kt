package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.DistortionWorldTurnbackCaveRoom
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object DistortionWorldTurnbackCaveRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object DistortionWorldTurnbackCaveRoom_Portal : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(DistortionWorldTurnbackCaveRoom.LeapIntoPortal)) return
    ctx.say(DistortionWorldTurnbackCaveRoom.PlayerLeaptIntoPortal)
    ctx.setPartyGiratinaForm(DistortionWorld.FORM_ALTERED)
    ctx.warp(
        DistortionWorld.REGION,
        TURNBACK_GIRATINA_BANK,
        TURNBACK_GIRATINA_MAP,
        TURNBACK_GIRATINA_X,
        TURNBACK_GIRATINA_Y,
        DistortionWorld.SOUTH,
    )
  }
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_TURNBACK_CAVE_ROOM`, keyed `region:bank:map:id`. */
internal val DistortionWorldTurnbackCaveRoomScripts: Map<String, Script> =
    mapOf(
        "3:2:71:1" to DistortionWorldTurnbackCaveRoom_OnTransition,
        "3:2:71:2" to DistortionWorldTurnbackCaveRoom_Portal,
    )

private const val TURNBACK_GIRATINA_BANK = 1
private const val TURNBACK_GIRATINA_MAP = 14
private const val TURNBACK_GIRATINA_X = 11
private const val TURNBACK_GIRATINA_Y = 15
