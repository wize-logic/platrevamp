package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeTv3fGroupRankingRoom
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeTV3FGroupRankingRoom_RecordMachinePokemon`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * StartRankingsMachine 3
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV3FGroupRankingRoom_RecordMachinePokemon : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port JubilifeTV3FGroupRankingRoom_RecordMachinePokemon")
}

/**
 * Not ported yet. Decomp `JubilifeTV3FGroupRankingRoom_RecordMachineBattles`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * StartRankingsMachine 4
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV3FGroupRankingRoom_RecordMachineBattles : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port JubilifeTV3FGroupRankingRoom_RecordMachineBattles")
}

/**
 * Not ported yet. Decomp `JubilifeTV3FGroupRankingRoom_RecordMachineContests`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * StartRankingsMachine 5
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV3FGroupRankingRoom_RecordMachineContests : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port JubilifeTV3FGroupRankingRoom_RecordMachineContests")
}

internal object JubilifeTV3FGroupRankingRoom_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv3fGroupRankingRoom.JubilifeTV3FGroupRankingRoom_Text_SeeRankingsInGroupHere)
}

internal object JubilifeTV3FGroupRankingRoom_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv3fGroupRankingRoom.JubilifeTV3FGroupRankingRoom_Text_TheseRankingsAreNifty)
}

internal object JubilifeTV3FGroupRankingRoom_Worker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          JubilifeTv3fGroupRankingRoom
              .JubilifeTV3FGroupRankingRoom_Text_ImStillFineTuningThisThingy)
}

/** Script ids on `MAP_HEADER_JUBILIFE_TV_3F_GROUP_RANKING_ROOM`, keyed `region:bank:map:id`. */
internal val JubilifeTv3fGroupRankingRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:17:1" to JubilifeTV3FGroupRankingRoom_RecordMachinePokemon,
        "3:0:17:2" to JubilifeTV3FGroupRankingRoom_RecordMachineBattles,
        "3:0:17:3" to JubilifeTV3FGroupRankingRoom_RecordMachineContests,
        "3:0:17:4" to JubilifeTV3FGroupRankingRoom_Youngster,
        "3:0:17:5" to JubilifeTV3FGroupRankingRoom_BattleGirl,
        "3:0:17:6" to JubilifeTV3FGroupRankingRoom_Worker,
    )
