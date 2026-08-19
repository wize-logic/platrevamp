package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VerityLakefront_OnLoad`:
 * ```
 * GoToIfUnset FLAG_DEFEATED_COMMANDER_SATURN_VALOR_CAVERN, VerityLakefront_RemoveWarpsLakeVerityNormal
 * GoToIfSet FLAG_DEFEATED_COMMANDER_SATURN_VALOR_CAVERN, VerityLakefront_RemoveWarpsLakeVerityLowWater
 * End
 * ```
 */
internal object VerityLakefront_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VerityLakefront_OnLoad")
}

/**
 * Not ported yet. Decomp `VerityLakefront_OnTransition`:
 * ```
 * GoToIfUnset FLAG_DEFEATED_COMMANDER_SATURN_VALOR_CAVERN, VerityLakefront_RemoveWarpsLakeVerityNormal
 * GoToIfSet FLAG_DEFEATED_COMMANDER_SATURN_VALOR_CAVERN, VerityLakefront_RemoveWarpsLakeVerityLowWater
 * End
 * ```
 */
internal object VerityLakefront_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VerityLakefront_OnTransition")
}

/**
 * Not ported yet. Decomp `VerityLakefront_CoordEvent_WereAtTheLake`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_FOLLOWER, VerityLakefront_Movement_RivalWalkOnSpotNorth
 * ApplyMovement LOCALID_PLAYER, VerityLakefront_Movement_PlayerFaceRival
 * WaitMovement
 * BufferRivalName 0
 * Message VerityLakefront_Text_WereAtTheLake
 * CloseMessage
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * GoToIfInRange VAR_0x8004, 80, 85, VerityLakefront_WalkToLakeVerity
 * End
 * ```
 */
internal object VerityLakefront_CoordEvent_WereAtTheLake : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port VerityLakefront_CoordEvent_WereAtTheLake")
}

/**
 * Not ported yet. Decomp `VerityLakefront_TrainerTipsSignpost`:
 * ```
 * ShowScrollingSign VerityLakefront_Text_LakeVerityAhead
 * End
 * ```
 */
internal object VerityLakefront_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VerityLakefront_TrainerTipsSignpost")
}

/** Script ids on `MAP_HEADER_VERITY_LAKEFRONT`, keyed `region:bank:map:id`. */
internal val VerityLakefrontScripts: Map<String, Script> =
    mapOf(
        "3:1:78:1" to VerityLakefront_OnLoad,
        "3:1:78:2" to VerityLakefront_OnTransition,
        "3:1:78:3" to VerityLakefront_CoordEvent_WereAtTheLake,
        "3:1:78:4" to VerityLakefront_TrainerTipsSignpost,
    )
