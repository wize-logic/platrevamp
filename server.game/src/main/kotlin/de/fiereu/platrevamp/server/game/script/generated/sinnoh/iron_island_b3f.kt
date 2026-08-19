package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `IronIslandB3F_OnTransition`:
 * ```
 * InitPersistedMapFeaturesForPlatformLift
 * CallIfNe VAR_IRON_RUINS_STATE, RUINS_STATE_CAUGHT_REGI, IronIslandB3F_ResetIronRuinsState
 * CheckPartyHasFatefulEncounterRegigigas VAR_MAP_LOCAL_0x04
 * GoToIfEq VAR_MAP_LOCAL_0x04, FALSE, IronIslandB3F_RemoveWarpIronRuinsWithRegisteel
 * GoToIfEq VAR_MAP_LOCAL_0x04, TRUE, IronIslandB3F_RemoveWarpIronRuinsWithoutRegisteel
 * End
 * ```
 */
internal object IronIslandB3F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandB3F_OnTransition")
}

/**
 * Not ported yet. Decomp `IronIslandB3F_CoordEvent_PlatformLift`:
 * ```
 * TriggerPlatformLift
 * End
 * ```
 */
internal object IronIslandB3F_CoordEvent_PlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Not ported yet. Decomp `IronIslandB3F_Dummy3`:
 * ```
 * End
 * ```
 */
internal object IronIslandB3F_Dummy3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandB3F_Dummy3")
}

/**
 * Not ported yet. Decomp `IronIslandB3F_OnLoad`:
 * ```
 * CheckPartyHasFatefulEncounterRegigigas VAR_MAP_LOCAL_0x04
 * GoToIfEq VAR_MAP_LOCAL_0x04, FALSE, IronIslandB3F_RemoveWarpIronRuinsWithRegisteel
 * GoToIfEq VAR_MAP_LOCAL_0x04, TRUE, IronIslandB3F_RemoveWarpIronRuinsWithoutRegisteel
 * End
 * ```
 */
internal object IronIslandB3F_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandB3F_OnLoad")
}

/** Script ids on `MAP_HEADER_IRON_ISLAND_B3F`, keyed `region:bank:map:id`. */
internal val IronIslandB3fScripts: Map<String, Script> =
    mapOf(
        "3:1:38:1" to IronIslandB3F_OnTransition,
        "3:1:38:2" to IronIslandB3F_CoordEvent_PlatformLift,
        "3:1:38:3" to IronIslandB3F_Dummy3,
        "3:1:38:4" to IronIslandB3F_OnLoad,
    )
