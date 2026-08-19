package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `IronIslandB1FRightRoom_OnTransition`:
 * ```
 * InitPersistedMapFeaturesForPlatformLift
 * End
 * ```
 */
internal object IronIslandB1FRightRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Not ported yet. Decomp `IronIslandB1FRightRoom_CoordEvent_PlatformLift`:
 * ```
 * TriggerPlatformLift
 * End
 * ```
 */
internal object IronIslandB1FRightRoom_CoordEvent_PlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_IRON_ISLAND_B1F_RIGHT_ROOM`, keyed `region:bank:map:id`. */
internal val IronIslandB1fRightRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:35:1" to IronIslandB1FRightRoom_OnTransition,
        "3:1:35:2" to IronIslandB1FRightRoom_CoordEvent_PlatformLift,
    )
