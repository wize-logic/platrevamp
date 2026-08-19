package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route211East_AceTrainerM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfSet FLAG_RECEIVED_ROUTE_211_EAST_TM77, Route211East_ExplainPsychUp
 * Message Route211East_Text_ImStrong
 * CloseMessage
 * FacePlayer
 * ApplyMovement VAR_LAST_TALKED, Route211East_Movement_ExclamationMark
 * WaitMovement
 * Message Route211East_Text_YouStartledMe
 * SetVar VAR_0x8004, ITEM_TM77
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route211East_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_ROUTE_211_EAST_TM77
 * GoTo Route211East_ExplainPsychUp
 * ```
 */
internal object Route211East_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route211East_AceTrainerM")
}

/**
 * Not ported yet. Decomp `Route211East_ArrowSignpostMtCoronet`:
 * ```
 * ShowArrowSign Route211East_Text_SignMtCoronet
 * End
 * ```
 */
internal object Route211East_ArrowSignpostMtCoronet : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route211East_ArrowSignpostMtCoronet")
}

/**
 * Not ported yet. Decomp `Route211East_TrainerTipsSignpost`:
 * ```
 * ShowScrollingSign Route211East_Text_TrainerTipsCheckSupply
 * End
 * ```
 */
internal object Route211East_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route211East_TrainerTipsSignpost")
}

/**
 * Not ported yet. Decomp `Route211East_ArrowSignpostCelesticTown`:
 * ```
 * ShowArrowSign Route211East_Text_SignCelesticTown
 * End
 * ```
 */
internal object Route211East_ArrowSignpostCelesticTown : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route211East_ArrowSignpostCelesticTown")
}

/** Script ids on `MAP_HEADER_ROUTE_211_EAST`, keyed `region:bank:map:id`. */
internal val Route211EastScripts: Map<String, Script> =
    mapOf(
        "3:1:110:1" to Route211East_AceTrainerM,
        "3:1:110:2" to Route211East_ArrowSignpostMtCoronet,
        "3:1:110:3" to Route211East_TrainerTipsSignpost,
        "3:1:110:4" to Route211East_ArrowSignpostCelesticTown,
    )
