package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleTowerMultiBattleRoom_OnTransition`:
 * ```
 * GoToIfEq VAR_BATTLE_TOWER_MULTI_BATTLE_ROOM_LOAD_ACTION, 0, BattleTowerMultiBattleRoom_DontSetPlayerGraphics
 * SetFlag FLAG_HIDE_MULTI_BATTLE_ROOM_OPPONENT_1
 * SetFlag FLAG_HIDE_MULTI_BATTLE_ROOM_OPPONENT_2
 * GetCurNetID VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, 1, BattleTowerMultiBattleRoom_SetPlayer2Graphics
 * CallBattleTowerFunction BT_FUNC_GET_PARTNER_PARAM, BT_PARAM_PLAYER_GRAPHICS_ID, VAR_MAP_LOCAL_0x00
 * SetVar VAR_OBJ_GFX_ID_0, VAR_MAP_LOCAL_0x00
 * CallBattleTowerFunction BT_FUNC_GET_PARTNER_PARAM, BT_PARAM_PARTNER_GRAPHICS_ID, VAR_MAP_LOCAL_0x00
 * SetVar VAR_OBJ_GFX_ID_1, VAR_MAP_LOCAL_0x00
 * ```
 */
internal object BattleTowerMultiBattleRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerMultiBattleRoom_OnTransition")
}

/**
 * Not ported yet. Decomp `BattleTowerMultiBattleRoom_OnResume`:
 * ```
 * CallIfNe VAR_BATTLE_TOWER_MULTI_BATTLE_ROOM_LOAD_ACTION, 0, BattleTowerMultiBattleRoom_HidePlayer
 * GoToIfEq VAR_BATTLE_TOWER_MULTI_BATTLE_ROOM_LOAD_ACTION, 3, BattleTowerMultiBattleRoom_SetPlayerPositionsForBattle
 * ```
 */
internal object BattleTowerMultiBattleRoom_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerMultiBattleRoom_OnResume")
}

/**
 * Not ported yet. Decomp `BattleTowerMultiBattleRoom_OnFrame_Enter`:
 * ```
 * LockAll
 * SetVar VAR_BATTLE_TOWER_MULTI_BATTLE_ROOM_LOAD_ACTION, 3
 * Call BattleTowerMultiBattleRoom_PlayersEnter
 * CallBattleTowerFunction BT_FUNC_GET_CHALLENGE_MODE, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, BATTLE_TOWER_MODE_LINK_MULTI, BattleTowerMultiBattleRoom_DoLinkMultiBattle
 * GoTo BattleTowerMultiBattleRoom_DoMultiBattle
 * End
 * ```
 */
internal object BattleTowerMultiBattleRoom_OnFrame_Enter : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerMultiBattleRoom_OnFrame_Enter")
}

/**
 * Not ported yet. Decomp `BattleTowerMultiBattleRoom_OnFrame_ContinueMultiChallenge`:
 * ```
 * LockAll
 * SetVar VAR_BATTLE_TOWER_MULTI_BATTLE_ROOM_LOAD_ACTION, 3
 * Call BattleTowerMultiBattleRoom_PlayersEnter
 * Call BattleTowerMultiBattleRoom_PlayersAndAttendantFaceEachOther
 * GoTo BattleTowerMultiBattleRoom_NextOpponentsMenu
 * End
 * ```
 */
internal object BattleTowerMultiBattleRoom_OnFrame_ContinueMultiChallenge : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerMultiBattleRoom_OnFrame_ContinueMultiChallenge")
}

/** Script ids on `MAP_HEADER_BATTLE_TOWER_MULTI_BATTLE_ROOM`, keyed `region:bank:map:id`. */
internal val BattleTowerMultiBattleRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:75:1" to BattleTowerMultiBattleRoom_OnTransition,
        "3:1:75:2" to BattleTowerMultiBattleRoom_OnResume,
        "3:1:75:3" to BattleTowerMultiBattleRoom_OnFrame_Enter,
        "3:1:75:4" to BattleTowerMultiBattleRoom_OnFrame_ContinueMultiChallenge,
    )
