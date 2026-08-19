package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SurvivalAreaNorthHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SurvivalAreaNorthHouse_Psychic : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SurvivalAreaNorthHouse.LookingForwardToVisitors)
}

/**
 * Not ported yet. Decomp `SurvivalAreaNorthHouse_Hiker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message SurvivalAreaNorthHouse_Text_WantToTeachMove
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, SurvivalAreaNorthHouse_TryTeachMove
 * GoToIfEq VAR_RESULT, MENU_NO, SurvivalAreaNorthHouse_SeeYouThen
 * End
 * ```
 */
internal object SurvivalAreaNorthHouse_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalAreaNorthHouse_Hiker")
}

internal object SurvivalAreaNorthHouse_Book : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SurvivalAreaNorthHouse.ShardColorsEmphasize)
}

/** Script ids on `MAP_HEADER_SURVIVAL_AREA_NORTH_HOUSE`, keyed `region:bank:map:id`. */
internal val SurvivalAreaNorthHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:200:1" to SurvivalAreaNorthHouse_Psychic,
        "3:1:200:2" to SurvivalAreaNorthHouse_Hiker,
        "3:1:200:3" to SurvivalAreaNorthHouse_Book,
    )
