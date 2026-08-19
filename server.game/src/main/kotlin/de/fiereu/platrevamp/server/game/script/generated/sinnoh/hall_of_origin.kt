package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HallOfOrigin_OnLoad`:
 * ```
 * GoToIfSet FLAG_MAP_LOCAL_REMOVE_OBJECT, HallOfOrigin_RemoveArceus
 * End
 * ```
 */
internal object HallOfOrigin_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HallOfOrigin_OnLoad")
}

/**
 * Not ported yet. Decomp `HallOfOrigin_CoordEvent_Arceus`:
 * ```
 * LockAll
 * SetVar VAR_HALL_OF_ORIGIN_STATE, 0
 * Call HallOfOrigin_PlayerNoticeArceus
 * Call HallOfOrigin_PlayerWalkToArceus
 * PlayCry SPECIES_ARCEUS
 * WaitCry
 * Call HallOfOrigin_PlayerWalkNorth
 * PlayCry SPECIES_ARCEUS
 * Message HallOfOrigin_Text_ArceusCry
 * CloseMessage
 * SetFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * StartLegendaryBattle SPECIES_ARCEUS, 80
 * ClearFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, HallOfOrigin_BlackOut
 * CheckDidNotCapture VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, HallOfOrigin_DefeatedArceus
 * CallIfEq VAR_ARCEUS_EVENT_STATE, 0, HallOfOrigin_IncreaseArceusEventState
 * SetFlag FLAG_CAUGHT_ARCEUS
 * ReleaseAll
 * End
 * ```
 */
internal object HallOfOrigin_CoordEvent_Arceus : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HallOfOrigin_CoordEvent_Arceus")
}

/**
 * Not ported yet. Decomp `HallOfOrigin_OnTransition`:
 * ```
 * CheckDistributionEvent DISTRIBUTION_EVENT_ARCEUS, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, HallOfOrigin_HideArceus
 * GoToIfSet FLAG_CAUGHT_ARCEUS, HallOfOrigin_HideArceus
 * ClearFlag FLAG_HIDE_HALL_OF_ORIGIN_ARCEUS
 * End
 * ```
 */
internal object HallOfOrigin_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HallOfOrigin_OnTransition")
}

/** Script ids on `MAP_HEADER_HALL_OF_ORIGIN`, keyed `region:bank:map:id`. */
internal val HallOfOriginScripts: Map<String, Script> =
    mapOf(
        "3:1:254:1" to HallOfOrigin_OnLoad,
        "3:1:254:2" to HallOfOrigin_CoordEvent_Arceus,
        "3:1:254:3" to HallOfOrigin_OnTransition,
        "3:1:254:4" to HallOfOrigin_CoordEvent_Arceus,
    )
