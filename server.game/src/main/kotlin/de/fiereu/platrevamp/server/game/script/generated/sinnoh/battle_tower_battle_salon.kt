package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_Attendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * Message BattleTowerBattleSalon_Text_WouldYouLikeToQuit
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleTowerBattleSalon_Quit
 * Message BattleTowerBattleSalon_Text_PleaseFindAPartner
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object BattleTowerBattleSalon_Attendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleSalon_Attendant")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_Cheryl`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 2, BattleTowerBattleSalon_CherylDontTeamUp
 * SetVar VAR_MAP_LOCAL_0x09, BT_PARTNER_CHERYL
 * GetBattleTowerPartnerSpeciesAndMove VAR_MAP_LOCAL_0x09, 0, VAR_0x8004, VAR_0x8005
 * BufferSpeciesNameWithArticle 0, VAR_0x8004
 * BufferMoveName 1, VAR_0x8005
 * GetBattleTowerPartnerSpeciesAndMove VAR_MAP_LOCAL_0x09, 1, VAR_0x8004, VAR_0x8005
 * BufferSpeciesNameWithArticle 2, VAR_0x8004
 * BufferMoveName 3, VAR_0x8005
 * Message BattleTowerBattleSalon_Text_CherylAskTeamUp
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleTowerBattleSalon_CherylTeamUp
 * ```
 */
internal object BattleTowerBattleSalon_Cheryl : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleSalon_Cheryl")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_Mira`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 2, BattleTowerBattleSalon_MiraDontTeamUp
 * SetVar VAR_MAP_LOCAL_0x09, BT_PARTNER_MIRA
 * Call BattleTowerBattleSalon_BufferSpeciesAndMoveNames
 * BufferPlayerName 4
 * Message BattleTowerBattleSalon_Text_MiraAskTeamUp
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleTowerBattleSalon_MiraTeamUp
 * ```
 */
internal object BattleTowerBattleSalon_Mira : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleSalon_Mira")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_Riley`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 2, BattleTowerBattleSalon_RileyDontTeamUp
 * SetVar VAR_MAP_LOCAL_0x09, BT_PARTNER_RILEY
 * Call BattleTowerBattleSalon_BufferSpeciesAndMoveNames
 * Message BattleTowerBattleSalon_Text_RileyAskTeamUp
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleTowerBattleSalon_RileyTeamUp
 * ```
 */
internal object BattleTowerBattleSalon_Riley : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleSalon_Riley")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_Marley`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 2, BattleTowerBattleSalon_MarleyDontTeamUp
 * SetVar VAR_MAP_LOCAL_0x09, BT_PARTNER_MARLEY
 * Call BattleTowerBattleSalon_BufferSpeciesAndMoveNames
 * Message BattleTowerBattleSalon_Text_MarleyAskTeamUp
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleTowerBattleSalon_MarleyTeamUp
 * ```
 */
internal object BattleTowerBattleSalon_Marley : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleSalon_Marley")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_Buck`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 2, BattleTowerBattleSalon_BuckDontTeamUp
 * SetVar VAR_MAP_LOCAL_0x09, BT_PARTNER_BUCK
 * Call BattleTowerBattleSalon_BufferSpeciesAndMoveNames
 * Message BattleTowerBattleSalon_Text_BuckAskTeamUp
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleTowerBattleSalon_BuckTeamUp
 * ```
 */
internal object BattleTowerBattleSalon_Buck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleSalon_Buck")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_OnTransition`:
 * ```
 * GoToIfUnset FLAG_TRAVELED_WITH_CHERYL, BattleTowerBattleSalon_HideCheryl
 * GoToIfNe VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 2, BattleTowerBattleSalon_ShowCheryl
 * CallBattleTowerFunction BT_FUNC_GET_PARTNER_PARAM, BT_PARAM_PARTNER_ID, VAR_MAP_LOCAL_0x09
 * GoToIfEq VAR_MAP_LOCAL_0x09, BT_PARTNER_CHERYL, BattleTowerBattleSalon_HideCheryl
 * ```
 */
internal object BattleTowerBattleSalon_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleSalon_OnTransition")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_OnResume`:
 * ```
 * CallIfEq VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 1, BattleTowerBattleSalon_HidePlayer
 * GoToIfEq VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 2, BattleTowerBattleSalon_SetAttendantPositionAtDoor
 * End
 * ```
 */
internal object BattleTowerBattleSalon_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerBattleSalon_OnResume")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_OnFrame_EnterBattleSalon`:
 * ```
 * LockAll
 * SetVar VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 0
 * Call BattleTowerBattleSalon_EnterBattleSalon
 * Message BattleTowerBattleSalon_Text_PleaseFindAPartner
 * CloseMessage
 * CallBattleTowerFunction BT_FUNC_UNK_56, 0, 0
 * ReleaseAll
 * End
 * ```
 */
internal object BattleTowerBattleSalon_OnFrame_EnterBattleSalon : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerBattleSalon_OnFrame_EnterBattleSalon")
}

/**
 * Not ported yet. Decomp `BattleTowerBattleSalon_OnFrame_EnterBattleRoom`:
 * ```
 * LockAll
 * SetVar VAR_BATTLE_TOWER_BATTLE_SALON_STATE, 0
 * Message BattleTowerBattleSalon_Text_ShowYouToMultiBattleRoom
 * CloseMessage
 * Call BattleTowerBattleSalon_EnterBattleRoom
 * SetVar VAR_BATTLE_TOWER_ELEVATOR_LOAD_ACTION, 2
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_BATTLE_TOWER_ELEVATOR, 3, 6, DIR_NORTH
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object BattleTowerBattleSalon_OnFrame_EnterBattleRoom : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerBattleSalon_OnFrame_EnterBattleRoom")
}

/** Script ids on `MAP_HEADER_BATTLE_TOWER_BATTLE_SALON`, keyed `region:bank:map:id`. */
internal val BattleTowerBattleSalonScripts: Map<String, Script> =
    mapOf(
        "3:1:237:1" to BattleTowerBattleSalon_Attendant,
        "3:1:237:2" to BattleTowerBattleSalon_Cheryl,
        "3:1:237:3" to BattleTowerBattleSalon_Mira,
        "3:1:237:4" to BattleTowerBattleSalon_Riley,
        "3:1:237:5" to BattleTowerBattleSalon_Marley,
        "3:1:237:6" to BattleTowerBattleSalon_Buck,
        "3:1:237:7" to BattleTowerBattleSalon_OnTransition,
        "3:1:237:8" to BattleTowerBattleSalon_OnResume,
        "3:1:237:9" to BattleTowerBattleSalon_OnFrame_EnterBattleSalon,
        "3:1:237:10" to BattleTowerBattleSalon_OnFrame_EnterBattleRoom,
    )
