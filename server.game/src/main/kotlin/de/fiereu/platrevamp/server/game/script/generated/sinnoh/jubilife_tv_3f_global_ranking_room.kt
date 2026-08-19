package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeTv3fGlobalRankingRoom
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeTV3FGlobalRankingRoom_RecordMachinePokemon`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * StartRankingsMachine 0
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV3FGlobalRankingRoom_RecordMachinePokemon : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port JubilifeTV3FGlobalRankingRoom_RecordMachinePokemon")
}

/**
 * Not ported yet. Decomp `JubilifeTV3FGlobalRankingRoom_RecordMachineBattles`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * StartRankingsMachine 1
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV3FGlobalRankingRoom_RecordMachineBattles : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port JubilifeTV3FGlobalRankingRoom_RecordMachineBattles")
}

/**
 * Not ported yet. Decomp `JubilifeTV3FGlobalRankingRoom_RecordMachineContests`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * StartRankingsMachine 2
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV3FGlobalRankingRoom_RecordMachineContests : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port JubilifeTV3FGlobalRankingRoom_RecordMachineContests")
}

internal object JubilifeTV3FGlobalRankingRoom_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          JubilifeTv3fGlobalRankingRoom
              .JubilifeTV3FGlobalRankingRoom_Text_SomeoneBrokeMyCatchingRecord)
}

internal object JubilifeTV3FGlobalRankingRoom_Collector : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          JubilifeTv3fGlobalRankingRoom.JubilifeTV3FGlobalRankingRoom_Text_NumberOneWouldFeelGreat)
}

internal object JubilifeTV3FGlobalRankingRoom_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          JubilifeTv3fGlobalRankingRoom
              .JubilifeTV3FGlobalRankingRoom_Text_ImTryingForRecordAtFishing)
}

internal object JubilifeTV3FGlobalRankingRoom_Worker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          JubilifeTv3fGlobalRankingRoom
              .JubilifeTV3FGlobalRankingRoom_Text_ImStillFineTuningThisThingy)
}

/** Script ids on `MAP_HEADER_JUBILIFE_TV_3F_GLOBAL_RANKING_ROOM`, keyed `region:bank:map:id`. */
internal val JubilifeTv3fGlobalRankingRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:16:1" to JubilifeTV3FGlobalRankingRoom_RecordMachinePokemon,
        "3:0:16:2" to JubilifeTV3FGlobalRankingRoom_RecordMachineBattles,
        "3:0:16:3" to JubilifeTV3FGlobalRankingRoom_RecordMachineContests,
        "3:0:16:4" to JubilifeTV3FGlobalRankingRoom_AceTrainerF,
        "3:0:16:5" to JubilifeTV3FGlobalRankingRoom_Collector,
        "3:0:16:6" to JubilifeTV3FGlobalRankingRoom_Fisherman,
        "3:0:16:7" to JubilifeTV3FGlobalRankingRoom_Worker,
    )
