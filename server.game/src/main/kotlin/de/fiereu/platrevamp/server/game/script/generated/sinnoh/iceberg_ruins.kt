package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `IcebergRuins_OnTransition`:
 * ```
 * GoToIfLt VAR_ICEBERG_RUINS_STATE, RUINS_STATE_DID_NOT_CATCH_REGI, IcebergRuins_ResetState
 * End
 * ```
 */
internal object IcebergRuins_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_OnTransition")
}

/**
 * Not ported yet. Decomp `IcebergRuins_Statue`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_ICEBERG_RUINS_STATE, RUINS_STATE_CAUGHT_REGI, IcebergRuins_CaughtRegiceStatueStoppedEmanatingPower
 * GoToIfEq VAR_ICEBERG_RUINS_STATE, RUINS_STATE_DID_NOT_CATCH_REGI, IcebergRuins_DidNotCatchRegiceStatueStoppedEmanatingPower
 * GoToIfUnset FLAG_GAME_COMPLETED, IcebergRuins_BecomeStrongerYouMust
 * CheckPartyHasFatefulEncounterRegigigas VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, IcebergRuins_ItsAStatueOfAPokemon
 * GoToIfEq VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_STATUE, IcebergRuins_EncounterRegice
 * GoToIfLt VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IcebergRuins_ItsAStatueOfAPokemon
 * WaitSE SE_CONFIRM_sseq_3
 * ScrCmd_29F 1
 * SetVar VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_STATUE
 * Message IcebergRuins_Text_SomethingChangedInTheAir
 * GoTo IcebergRuins_StatueEnd
 * End
 * ```
 */
internal object IcebergRuins_Statue : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_Statue")
}

/**
 * Not ported yet. Decomp `IcebergRuins_DotNorth`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x01, 1
 * GoToIfGe VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IcebergRuins_DotEnd
 * GoTo IcebergRuins_ActivateDot
 * End
 * ```
 */
internal object IcebergRuins_DotNorth : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_DotNorth")
}

/**
 * Not ported yet. Decomp `IcebergRuins_DotFarWest`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x02, 1
 * GoToIfGe VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IcebergRuins_DotEnd
 * GoTo IcebergRuins_ActivateDot
 * End
 * ```
 */
internal object IcebergRuins_DotFarWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_DotFarWest")
}

/**
 * Not ported yet. Decomp `IcebergRuins_DotMiddleWest`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * GoToIfGe VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IcebergRuins_DotEnd
 * GoTo IcebergRuins_ActivateDot
 * End
 * ```
 */
internal object IcebergRuins_DotMiddleWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_DotMiddleWest")
}

/**
 * Not ported yet. Decomp `IcebergRuins_DotMiddle`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x04, 1
 * GoToIfGe VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IcebergRuins_DotEnd
 * GoTo IcebergRuins_ActivateDot
 * End
 * ```
 */
internal object IcebergRuins_DotMiddle : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_DotMiddle")
}

/**
 * Not ported yet. Decomp `IcebergRuins_DotMiddleEast`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x05, 1
 * GoToIfGe VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IcebergRuins_DotEnd
 * GoTo IcebergRuins_ActivateDot
 * End
 * ```
 */
internal object IcebergRuins_DotMiddleEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_DotMiddleEast")
}

/**
 * Not ported yet. Decomp `IcebergRuins_DotFarEast`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x06, 1
 * GoToIfGe VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IcebergRuins_DotEnd
 * GoTo IcebergRuins_ActivateDot
 * End
 * ```
 */
internal object IcebergRuins_DotFarEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_DotFarEast")
}

/**
 * Not ported yet. Decomp `IcebergRuins_DotSouth`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x07, 1
 * GoToIfGe VAR_ICEBERG_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, IcebergRuins_DotEnd
 * GoTo IcebergRuins_ActivateDot
 * End
 * ```
 */
internal object IcebergRuins_DotSouth : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IcebergRuins_DotSouth")
}

/** Script ids on `MAP_HEADER_ICEBERG_RUINS`, keyed `region:bank:map:id`. */
internal val IcebergRuinsScripts: Map<String, Script> =
    mapOf(
        "3:2:78:1" to IcebergRuins_OnTransition,
        "3:2:78:2" to IcebergRuins_Statue,
        "3:2:78:3" to IcebergRuins_DotNorth,
        "3:2:78:4" to IcebergRuins_DotFarWest,
        "3:2:78:5" to IcebergRuins_DotMiddleWest,
        "3:2:78:6" to IcebergRuins_DotMiddle,
        "3:2:78:7" to IcebergRuins_DotMiddleEast,
        "3:2:78:8" to IcebergRuins_DotFarEast,
        "3:2:78:9" to IcebergRuins_DotSouth,
    )
