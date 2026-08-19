package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ContestHallStageNoContest
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object ContestHallStageNoContest_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ContestHallStageNoContest.DressUpYourPokemon)
}

internal object ContestHallStageNoContest_Idol : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ContestHallStageNoContest.MimicTheLeadDancer)
}

internal object ContestHallStageNoContest_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ContestHallStageNoContest.PokemonNeedTheRightMoves)
}

internal object ContestHallStageNoContest_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ContestHallStageNoContest.PullOffACoolMove)
}

/** Script ids on `MAP_HEADER_CONTEST_HALL_STAGE_NO_CONTEST`, keyed `region:bank:map:id`. */
internal val ContestHallStageNoContestScripts: Map<String, Script> =
    mapOf(
        "3:2:46:1" to ContestHallStageNoContest_Hiker,
        "3:2:46:2" to ContestHallStageNoContest_Idol,
        "3:2:46:3" to ContestHallStageNoContest_Beauty,
        "3:2:46:4" to ContestHallStageNoContest_BlackBelt,
    )
