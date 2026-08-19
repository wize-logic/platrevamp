package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleTowerCorridorMulti_OnTransition`:
 * ```
 * GoToIfEq VAR_BATTLE_TOWER_CORRIDOR_MULTI_LOAD_ACTION, 0, BattleTowerCorridorMulti_OnTransitionEnd
 * GetCurNetID VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, 1, BattleTowerCorridorMulti_SetPlayer2Graphics
 * CallBattleTowerFunction BT_FUNC_GET_PARTNER_PARAM, BT_PARAM_PLAYER_GRAPHICS_ID, VAR_MAP_LOCAL_0x00
 * SetVar VAR_OBJ_GFX_ID_0, VAR_MAP_LOCAL_0x00
 * CallBattleTowerFunction BT_FUNC_GET_PARTNER_PARAM, BT_PARAM_PARTNER_GRAPHICS_ID, VAR_MAP_LOCAL_0x00
 * SetVar VAR_OBJ_GFX_ID_1, VAR_MAP_LOCAL_0x00
 * ```
 */
internal object BattleTowerCorridorMulti_BattleTowerCorridorMulti_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerCorridorMulti_OnTransition")
}

/**
 * Not ported yet. Decomp `BattleTowerCorridorMulti_OnResume`:
 * ```
 * CallIfNe VAR_BATTLE_TOWER_CORRIDOR_MULTI_LOAD_ACTION, 0, BattleTowerCorridorMulti_HidePlayerMoveCamera
 * HideObject LOCALID_LEADER
 * HideObject LOCALID_PARTNER
 * End
 * ```
 */
internal object BattleTowerCorridorMulti_BattleTowerCorridorMulti_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerCorridorMulti_OnResume")
}

/**
 * Not ported yet. Decomp `BattleTowerCorridorMulti_OnFrame_EnterBattleRoom`:
 * ```
 * LockAll
 * Call BattleTowerCorridorMulti_EnterCorridor
 * Call BattleTowerCorridorMulti_WalkToBattleRoom
 * Call BattleTowerCorridorMulti_EnterBattleRoom
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_BATTLE_TOWER_MULTI_BATTLE_ROOM, 7, 5, DIR_NORTH
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object BattleTowerCorridorMulti_BattleTowerCorridorMulti_OnFrame_EnterBattleRoom : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerCorridorMulti_OnFrame_EnterBattleRoom")
}

/** Script ids on `MAP_HEADER_BATTLE_TOWER_CORRIDOR_MULTI`, keyed `region:bank:map:id`. */
internal val BattleTowerCorridorMultiScripts: Map<String, Script> =
    mapOf(
        "3:1:73:1" to BattleTowerCorridorMulti_BattleTowerCorridorMulti_OnTransition,
        "3:1:73:2" to BattleTowerCorridorMulti_BattleTowerCorridorMulti_OnResume,
        "3:1:73:3" to BattleTowerCorridorMulti_BattleTowerCorridorMulti_OnFrame_EnterBattleRoom,
    )
