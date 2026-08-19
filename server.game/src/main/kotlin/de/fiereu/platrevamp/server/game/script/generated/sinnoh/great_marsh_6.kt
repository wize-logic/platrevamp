package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GreatMarsh6_AceTrainerM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_RECEIVED_GREAT_MARSH_6_RANDOM_SHARD, GreatMarsh6_IllTryFindingMore
 * Message GreatMarsh6_Text_IPickedThisUp
 * GetRandom VAR_0x8004, 4
 * SetVar VAR_0x8008, VAR_0x8004
 * GoToIfEq VAR_0x8008, 0, GreatMarsh6_SetRedShard
 * GoToIfEq VAR_0x8008, 1, GreatMarsh6_SetBlueShard
 * GoToIfEq VAR_0x8008, 2, GreatMarsh6_SetYellowShard
 * GoTo GreatMarsh6_SetGreenShard
 * End
 * ```
 */
internal object GreatMarsh6_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GreatMarsh6_AceTrainerM")
}

/**
 * Not ported yet. Decomp `GreatMarsh6_SignboardArea6`:
 * ```
 * ShowLandmarkSign GreatMarsh6_Text_Area6
 * End
 * ```
 */
internal object GreatMarsh6_SignboardArea6 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GreatMarsh6_SignboardArea6")
}

/** Script ids on `MAP_HEADER_GREAT_MARSH_6`, keyed `region:bank:map:id`. */
internal val GreatMarsh6Scripts: Map<String, Script> =
    mapOf(
        "3:1:253:1" to GreatMarsh6_AceTrainerM,
        "3:1:253:2" to GreatMarsh6_SignboardArea6,
    )
