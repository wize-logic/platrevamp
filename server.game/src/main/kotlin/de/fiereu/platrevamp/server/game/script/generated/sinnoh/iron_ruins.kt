package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `IronRuins_OnTransition`:
 * ```
 * GoToIfLt VAR_IRON_RUINS_STATE, RUINS_STATE_DID_NOT_CATCH_REGI, IronRuins_ResetState
 * End
 * ```
 */
internal object IronRuins_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_OnTransition")
}

/**
 * Not ported yet. Decomp `IronRuins_Statue`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_IRON_RUINS_STATE, RUINS_STATE_CAUGHT_REGI, IronRuins_CaughtRegisteelStatueStoppedEmanatingPower
 * GoToIfEq VAR_IRON_RUINS_STATE, RUINS_STATE_DID_NOT_CATCH_REGI, IronRuins_DidNotCatchRegisteelStatueStoppedEmanatingPower
 * GoToIfUnset FLAG_GAME_COMPLETED, IronRuins_BecomeStrongerYouMust
 * CheckPartyHasFatefulEncounterRegigigas VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, IronRuins_ItsAStatueOfAPokemon
 * GoToIfEq VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_STATUE, IronRuins_EncounterRegisteel
 * GoToIfLt VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IronRuins_ItsAStatueOfAPokemon
 * WaitSE SE_CONFIRM_sseq_3
 * ScrCmd_29F 1
 * SetVar VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_STATUE
 * Message IronRuins_Text_SomethingChangedInTheAir
 * GoTo IronRuins_StatueEnd
 * End
 * ```
 */
internal object IronRuins_Statue : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_Statue")
}

/**
 * Not ported yet. Decomp `IronRuins_DotNorthWest`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x01, 1
 * GoToIfGe VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IronRuins_DotEnd
 * GoTo IronRuins_ActivateDot
 * End
 * ```
 */
internal object IronRuins_DotNorthWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_DotNorthWest")
}

/**
 * Not ported yet. Decomp `IronRuins_DotNorthEast`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x02, 1
 * GoToIfGe VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IronRuins_DotEnd
 * GoTo IronRuins_ActivateDot
 * End
 * ```
 */
internal object IronRuins_DotNorthEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_DotNorthEast")
}

/**
 * Not ported yet. Decomp `IronRuins_DotWest`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * GoToIfGe VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IronRuins_DotEnd
 * GoTo IronRuins_ActivateDot
 * End
 * ```
 */
internal object IronRuins_DotWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_DotWest")
}

/**
 * Not ported yet. Decomp `IronRuins_DotMiddle`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x04, 1
 * GoToIfGe VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IronRuins_DotEnd
 * GoTo IronRuins_ActivateDot
 * End
 * ```
 */
internal object IronRuins_DotMiddle : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_DotMiddle")
}

/**
 * Not ported yet. Decomp `IronRuins_DotEast`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x05, 1
 * GoToIfGe VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IronRuins_DotEnd
 * GoTo IronRuins_ActivateDot
 * End
 * ```
 */
internal object IronRuins_DotEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_DotEast")
}

/**
 * Not ported yet. Decomp `IronRuins_DotSouthWest`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x06, 1
 * GoToIfGe VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IronRuins_DotEnd
 * GoTo IronRuins_ActivateDot
 * End
 * ```
 */
internal object IronRuins_DotSouthWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_DotSouthWest")
}

/**
 * Not ported yet. Decomp `IronRuins_DotSouthEast`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x07, 1
 * GoToIfGe VAR_IRON_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IronRuins_DotEnd
 * GoTo IronRuins_ActivateDot
 * End
 * ```
 */
internal object IronRuins_DotSouthEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronRuins_DotSouthEast")
}

/** Script ids on `MAP_HEADER_IRON_RUINS`, keyed `region:bank:map:id`. */
internal val IronRuinsScripts: Map<String, Script> =
    mapOf(
        "3:2:76:1" to IronRuins_OnTransition,
        "3:2:76:2" to IronRuins_Statue,
        "3:2:76:3" to IronRuins_DotNorthWest,
        "3:2:76:4" to IronRuins_DotNorthEast,
        "3:2:76:5" to IronRuins_DotWest,
        "3:2:76:6" to IronRuins_DotMiddle,
        "3:2:76:7" to IronRuins_DotEast,
        "3:2:76:8" to IronRuins_DotSouthWest,
        "3:2:76:9" to IronRuins_DotSouthEast,
    )
