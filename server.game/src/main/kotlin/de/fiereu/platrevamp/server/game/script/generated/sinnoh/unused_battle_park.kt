package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedBattlePark
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattlePark_CoordEvent_PalmerRival`:
 * ```
 * LockAll
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8004, 23, BattlePark_SetPalmerRivalPositionX23
 * CallIfEq VAR_0x8004, 24, BattlePark_SetPalmerRivalPositionX24
 * CallIfEq VAR_0x8004, 25, BattlePark_SetPalmerRivalPositionX25
 * CallIfEq VAR_0x8004, 26, BattlePark_SetPalmerRivalPositionX26
 * ClearFlag FLAG_HIDE_BATTLE_PARK_PALMER
 * AddObject LOCALID_PALMER
 * LockObject LOCALID_PALMER
 * ApplyMovement LOCALID_PALMER, BattlePark_Movement_PalmerRivalEnter
 * ApplyMovement LOCALID_PLAYER, BattlePark_Movement_PlayerGetPushedBack
 * WaitMovement
 * PlaySE SEQ_SE_DP_WALL_HIT2_sseq
 * BufferPlayerName 1
 * Message BattlePark_Text_BigThudPalmer
 * CloseMessage
 * WaitTime 30, VAR_RESULT
 * ApplyMovement LOCALID_PALMER, BattlePark_Movement_PalmerLookAround
 * WaitMovement
 * Message BattlePark_Text_WhatThe
 * CloseMessage
 * ApplyMovement LOCALID_PALMER, BattlePark_Movement_PalmerWalkOnSpotNorth
 * WaitMovement
 * Message BattlePark_Text_SorryAboutThat
 * ApplyMovement LOCALID_PALMER, BattlePark_Movement_PalmerExclamationMark
 * WaitMovement
 * Message BattlePark_Text_YourePlayerFromTwinleaf
 * CloseMessage
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8004, 23, BattlePark_PalmerLeaveX23
 * CallIfEq VAR_0x8004, 24, BattlePark_PalmerLeaveX24
 * CallIfEq VAR_0x8004, 25, BattlePark_PalmerLeaveX25
 * CallIfEq VAR_0x8004, 26, BattlePark_PalmerLeaveX26
 * RemoveObject LOCALID_PALMER
 * ClearFlag FLAG_HIDE_BATTLE_PARK_RIVAL
 * AddObject LOCALID_RIVAL
 * LockObject LOCALID_RIVAL
 * ApplyMovement LOCALID_RIVAL, BattlePark_Movement_PalmerRivalEnter
 * ApplyMovement LOCALID_PLAYER, BattlePark_Movement_PlayerGetPushedBack
 * WaitMovement
 * PlaySE SEQ_SE_DP_WALL_HIT2_sseq
 * BufferRivalName 0
 * BufferPlayerName 1
 * Message BattlePark_Text_BigThudRival
 * CloseMessage
 * WaitTime 30, VAR_RESULT
 * CallIfLt VAR_STARK_MOUNTAIN_ROOM_3_STATE, 1, BattlePark_MeasureUpBeforeStarkMountain
 * CallIfGe VAR_STARK_MOUNTAIN_ROOM_3_STATE, 1, BattlePark_MeasureUpForMyQuest
 * CloseMessage
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8004, 23, BattlePark_RivalLeaveX23
 * CallIfEq VAR_0x8004, 24, BattlePark_RivalLeaveX24
 * CallIfEq VAR_0x8004, 25, BattlePark_RivalLeaveX25
 * CallIfEq VAR_0x8004, 26, BattlePark_RivalLeaveX26
 * RemoveObject LOCALID_RIVAL
 * SetVar VAR_BATTLE_PARK_STATE, 1
 * ReleaseAll
 * End
 * ```
 */
internal object BattlePark_CoordEvent_PalmerRival : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattlePark_CoordEvent_PalmerRival")
}

internal object BattlePark_Rival_Unused : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedBattlePark.BattlePark_Text_MeasureUpForMyQuest)
}

/**
 * Not ported yet. Decomp `BattlePark_SignboardExchangeServiceCorner`:
 * ```
 * ShowLandmarkSign BattlePark_Text_SignExchangeServiceCorner
 * End
 * ```
 */
internal object BattlePark_SignboardExchangeServiceCorner : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattlePark_SignboardExchangeServiceCorner")
}

/**
 * Not ported yet. Decomp `BattlePark_SignboardBattleTower`:
 * ```
 * ShowLandmarkSign BattlePark_Text_SignBattleTower
 * End
 * ```
 */
internal object BattlePark_SignboardBattleTower : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattlePark_SignboardBattleTower")
}

internal object BattlePark_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(UnusedBattlePark.BattlePark_Text_SeventhTrainerIsBoss)
}

internal object BattlePark_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(UnusedBattlePark.BattlePark_Text_BattleRealSuperstars)
}

internal object BattlePark_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedBattlePark.BattlePark_Text_EarnedLotsOfBP)
}

internal object BattlePark_BabyInPram : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(UnusedBattlePark.BattlePark_Text_Aah)
}

internal object BattlePark_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedBattlePark.BattlePark_Text_ImABabysittingTrainer)
}

internal object BattlePark_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedBattlePark.BattlePark_Text_WorldsBestGatherHere)
}

internal object BattlePark_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedBattlePark.BattlePark_Text_NoDetailCanBeOverlooked)
}

internal object BattlePark_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedBattlePark.BattlePark_Text_HookUpWithBeauty)
}

/** Script ids on `MAP_HEADER_UNUSED_BATTLE_PARK`, keyed `region:bank:map:id`. */
internal val UnusedBattleParkScripts: Map<String, Script> =
    mapOf(
        "3:1:66:1" to BattlePark_CoordEvent_PalmerRival,
        "3:1:66:2" to BattlePark_Rival_Unused,
        "3:1:66:3" to BattlePark_SignboardExchangeServiceCorner,
        "3:1:66:4" to BattlePark_SignboardBattleTower,
        "3:1:66:5" to BattlePark_Beauty,
        "3:1:66:6" to BattlePark_SchoolKidM,
        "3:1:66:7" to BattlePark_ExpertF,
        "3:1:66:8" to BattlePark_BabyInPram,
        "3:1:66:9" to BattlePark_PokefanM,
        "3:1:66:10" to BattlePark_MiddleAgedMan,
        "3:1:66:11" to BattlePark_AceTrainerM,
        "3:1:66:12" to BattlePark_BlackBelt,
    )
