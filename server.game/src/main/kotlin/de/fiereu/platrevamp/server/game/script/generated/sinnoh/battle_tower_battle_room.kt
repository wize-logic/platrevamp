package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleTowerBattleRoom_OnTransition`:
 * ```
 * GoToIfEq VAR_BATTLE_TOWER_BATTLE_ROOM_LOAD_ACTION, 0, BattleTowerBattleRoom_OnTransitionEnd
 * SetFlag FLAG_HIDE_BATTLE_TOWER_BATTLE_ROOM_OPPONENT
 * CallBattleTowerFunction BT_FUNC_GET_PARTNER_PARAM, BT_PARAM_PLAYER_GRAPHICS_ID, VAR_MAP_LOCAL_0x00
 * SetVar VAR_OBJ_GFX_ID_0, VAR_MAP_LOCAL_0x00
 * ```
 */
internal object BattleTowerBattleRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleRoom_OnTransition")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleRoom_OnFrame_StartChallenge`:
 * ```
 * LockAll
 * SetVar VAR_BATTLE_TOWER_BATTLE_ROOM_LOAD_ACTION, 3
 * CallBattleTowerFunction BT_FUNC_CHECK_IS_NULL, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, BattleTowerBattleRoom_WarpToLobbby
 * Call BattleTowerBattleRoom_PlayerEnter
 * GoTo BattleTowerBattleRoom_Opponent
 * End
 * ```
 */
internal object BattleTowerBattleRoom_OnFrame_StartChallenge : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerBattleRoom_OnFrame_StartChallenge")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleRoom_OnFrame_ResumeChallenge`:
 * ```
 * LockAll
 * SetVar VAR_BATTLE_TOWER_BATTLE_ROOM_LOAD_ACTION, 3
 * CallBattleTowerFunction BT_FUNC_CHECK_IS_NULL, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, BattleTowerBattleRoom_WarpToLobbby
 * Call BattleTowerBattleRoom_PlayerEnter
 * Call BattleTowerBattleRoom_AttendantWalkToPlayer
 * GoTo BattleTowerBattleRoom_NextOpponent
 * End
 * ```
 */
internal object BattleTowerBattleRoom_OnFrame_ResumeChallenge : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerBattleRoom_OnFrame_ResumeChallenge")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleRoom_OpponentEnterAndBattle_Unused`:
 * ```
 * SetVar VAR_BATTLE_TOWER_BATTLE_ROOM_LOAD_ACTION, 0
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Call BattleTowerBattleRoom_OpponentEnterAndBattle
 * ReleaseAll
 * End
 * ```
 */
internal object BattleTowerBattleRoom_OpponentEnterAndBattle_Unused : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerBattleRoom_OpponentEnterAndBattle_Unused")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleRoom_OnResume`:
 * ```
 * HideObject LOCALID_PLAYER
 * GoToIfEq VAR_BATTLE_TOWER_BATTLE_ROOM_LOAD_ACTION, 3, BattleTowerBattleRoom_SetPlayerPositionForBattle
 * End
 * ```
 */
internal object BattleTowerBattleRoom_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleRoom_OnResume")
}

/** Script ids on `MAP_HEADER_BATTLE_TOWER_BATTLE_ROOM`, keyed `region:bank:map:id`. */
internal val BattleTowerBattleRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:74:1" to BattleTowerBattleRoom_OnTransition,
        "3:1:74:2" to BattleTowerBattleRoom_OnFrame_StartChallenge,
        "3:1:74:3" to BattleTowerBattleRoom_OnFrame_ResumeChallenge,
        "3:1:74:4" to BattleTowerBattleRoom_OpponentEnterAndBattle_Unused,
        "3:1:74:5" to BattleTowerBattleRoom_OnResume,
    )
