package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route228NorthHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route228NorthHouse_ExpertM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_TALKED_TO_ROUTE_228_NORTH_HOUSE_EXPERT_M, Route228NorthHouse_AskTeachUltimateMove
 * SetFlag FLAG_TALKED_TO_ROUTE_228_NORTH_HOUSE_EXPERT_M
 * Message Route228NorthHouse_Text_RewardWithUltimateMove
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route228NorthHouse_TryTeachUltimateMove
 * GoTo Route228NorthHouse_ThatIsFine
 * ```
 */
internal object Route228NorthHouse_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route228NorthHouse_ExpertM")
}

internal object Route228NorthHouse_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(Route228NorthHouse.PokemonListedLearnUltimateMoves)
}

/** Script ids on `MAP_HEADER_ROUTE_228_NORTH_HOUSE`, keyed `region:bank:map:id`. */
internal val Route228NorthHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:246:1" to Route228NorthHouse_ExpertM,
        "3:1:246:2" to Route228NorthHouse_BgSign,
    )
