package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ContestHallStageOngoingContest_Dummy1`:
 * ```
 * End
 * ```
 */
internal object ContestHallStageOngoingContest_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallStageOngoingContest_Dummy1")
}

/** Script ids on `MAP_HEADER_CONTEST_HALL_STAGE_ONGOING_CONTEST`, keyed `region:bank:map:id`. */
internal val ContestHallStageOngoingContestScripts: Map<String, Script> =
    mapOf(
        "3:0:118:1" to ContestHallStageOngoingContest_Dummy1,
    )
