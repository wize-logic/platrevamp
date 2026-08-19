package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnionRoom
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `UnionRoom_OnTransition`:
 * ```
 * End
 * ```
 */
internal object UnionRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port UnionRoom_OnTransition")
}

/**
 * Not ported yet. Decomp `UnionRoom_OnLoad`:
 * ```
 * End
 * ```
 */
internal object UnionRoom_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port UnionRoom_OnLoad")
}

/**
 * Not ported yet. Decomp `UnionRoom_OnResume`:
 * ```
 * ScrCmd_142
 * End
 * ```
 */
internal object UnionRoom_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port UnionRoom_OnResume")
}

/**
 * Not ported yet. Decomp `UnionRoom_Player`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * ScrCmd_140 VAR_RESULT
 * SetVar VAR_0x8004, VAR_RESULT
 * GoToIfEq VAR_RESULT, 5, UnionRoom_TrainerAppearsBusy
 * DoUnionRoomGreeting 0
 * GoToIfEq VAR_RESULT, 2, UnionRoom_PlayerAskJoinDraw
 * GoToIfEq VAR_RESULT, 3, UnionRoom_PlayerAskJoinMixRecords
 * GoToIfEq VAR_RESULT, 4, UnionRoom_PlayerAskJoinSpinTrade
 * ScrCmd_146 VAR_0x8004, VAR_RESULT
 * ScrCmd_140 VAR_RESULT
 * GoToIfEq VAR_RESULT, 5, UnionRoom_TrainerAppearsBusy
 * Message UnionRoom_Text_TalkingToPlayer
 * ScrCmd_141 VAR_RESULT
 * SetVar VAR_0x8008, VAR_RESULT
 * GoToIfEq VAR_0x8008, 3, UnionRoom_PlayerContactedYou
 * GoToIfEq VAR_0x8008, 2, UnionRoom_SorrySomethingElseToDo
 * GoTo UnionRoom_ThisIsPlayerDoSomething
 * End
 * ```
 */
internal object UnionRoom_Player : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port UnionRoom_Player")
}

/**
 * Not ported yet. Decomp `UnionRoom_PlayerContactedYou`:
 * ```
 * LockAll
 * PlaySE SEQ_SE_DP_BUTTON9_sseq
 * DoUnionRoomGreeting 1
 * MessageAutoScroll UnionRoom_Text_PlayerContactedYou
 * WaitABPressTime 30
 * GoTo UnionRoom_AwaitingResponse
 * End
 * ```
 */
internal object UnionRoom_PlayerContactedYou : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port UnionRoom_PlayerContactedYou")
}

internal object UnionRoom_Dummy6 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(UnionRoom.Dummy207)
}

/**
 * Not ported yet. Decomp `UnionRoom_PlayerBusy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoTo UnionRoom_TrainerAppearsBusy
 * End
 * ```
 */
internal object UnionRoom_PlayerBusy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port UnionRoom_PlayerBusy")
}

/**
 * Not ported yet. Decomp `UnionRoom_Teala`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoTo UnionRoom_TealaMenu
 * End
 * ```
 */
internal object UnionRoom_Teala : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port UnionRoom_Teala")
}

/** Script ids on `MAP_HEADER_UNION_ROOM`, keyed `region:bank:map:id`. */
internal val UnionRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:210:1" to UnionRoom_OnTransition,
        "3:1:210:2" to UnionRoom_OnLoad,
        "3:1:210:3" to UnionRoom_OnResume,
        "3:1:210:4" to UnionRoom_Player,
        "3:1:210:5" to UnionRoom_PlayerContactedYou,
        "3:1:210:6" to UnionRoom_Dummy6,
        "3:1:210:7" to UnionRoom_PlayerBusy,
        "3:1:210:8" to UnionRoom_Teala,
    )
