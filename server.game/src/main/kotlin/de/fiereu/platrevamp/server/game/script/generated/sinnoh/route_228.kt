package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route228_ArrowSignpostRt226`:
 * ```
 * ShowArrowSign Route228_Text_SignRt226
 * End
 * ```
 */
internal object Route228_ArrowSignpostRt226 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route228_ArrowSignpostRt226")
}

/**
 * Not ported yet. Decomp `Route228_ArrowSignpostRt229`:
 * ```
 * ShowArrowSign Route228_Text_SignRt229
 * End
 * ```
 */
internal object Route228_ArrowSignpostRt229 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route228_ArrowSignpostRt229")
}

/**
 * Not ported yet. Decomp `Route228_OnTransition`:
 * ```
 * CallIfNe VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_CAUGHT_REGI, Route228_ResetRockPeakRuinsState
 * CheckPartyHasFatefulEncounterRegigigas VAR_MAP_LOCAL_0x01
 * GoToIfEq VAR_MAP_LOCAL_0x01, FALSE, Route228_RemoveWarpRockPeakRuinsWithRegirock
 * GoToIfEq VAR_MAP_LOCAL_0x01, TRUE, Route228_RemoveWarpRockPeakRuinsWithoutRegirock
 * End
 * ```
 */
internal object Route228_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route228_OnTransition")
}

/**
 * Not ported yet. Decomp `Route228_OnLoad`:
 * ```
 * CheckPartyHasFatefulEncounterRegigigas VAR_MAP_LOCAL_0x01
 * GoToIfEq VAR_MAP_LOCAL_0x01, FALSE, Route228_RemoveWarpRockPeakRuinsWithRegirock
 * GoToIfEq VAR_MAP_LOCAL_0x01, TRUE, Route228_RemoveWarpRockPeakRuinsWithoutRegirock
 * End
 * ```
 */
internal object Route228_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route228_OnLoad")
}

/** Script ids on `MAP_HEADER_ROUTE_228`, keyed `region:bank:map:id`. */
internal val Route228Scripts: Map<String, Script> =
    mapOf(
        "3:1:150:1" to Route228_ArrowSignpostRt226,
        "3:1:150:2" to Route228_ArrowSignpostRt229,
        "3:1:150:3" to Route228_OnTransition,
        "3:1:150:4" to Route228_OnLoad,
    )
