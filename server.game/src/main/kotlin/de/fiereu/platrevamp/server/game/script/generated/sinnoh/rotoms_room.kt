package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.RotomsRoom
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `RotomsRoom_Microwave`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar LOCAL_VAR_ROTOM_FORM, ROTOM_FORM_HEAT
 * GoTo RotomsRoom_CheckAppliance
 * End
 * ```
 */
internal object RotomsRoom_Microwave : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_Microwave")
}

/**
 * Not ported yet. Decomp `RotomsRoom_Refrigerator`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar LOCAL_VAR_ROTOM_FORM, ROTOM_FORM_FROST
 * GoTo RotomsRoom_CheckAppliance
 * End
 * ```
 */
internal object RotomsRoom_Refrigerator : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_Refrigerator")
}

/**
 * Not ported yet. Decomp `RotomsRoom_WashingMachine`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar LOCAL_VAR_ROTOM_FORM, ROTOM_FORM_WASH
 * GoTo RotomsRoom_CheckAppliance
 * End
 * ```
 */
internal object RotomsRoom_WashingMachine : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_WashingMachine")
}

/**
 * Not ported yet. Decomp `RotomsRoom_Fan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar LOCAL_VAR_ROTOM_FORM, ROTOM_FORM_FAN
 * GoTo RotomsRoom_CheckAppliance
 * End
 * ```
 */
internal object RotomsRoom_Fan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_Fan")
}

/**
 * Not ported yet. Decomp `RotomsRoom_LawnMower`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar LOCAL_VAR_ROTOM_FORM, ROTOM_FORM_MOW
 * GoTo RotomsRoom_CheckAppliance
 * End
 * ```
 */
internal object RotomsRoom_LawnMower : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_LawnMower")
}

internal object RotomsRoom_MysteriousNotebook : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(RotomsRoom.InformationAboutRotom)
}

/**
 * Not ported yet. Decomp `RotomsRoom_OnTransition`:
 * ```
 * SetFlag FLAG_HIDE_ROTOMS_ROOM_MICROWAVE
 * SetFlag FLAG_HIDE_ROTOMS_ROOM_WASHING_MACHINE
 * SetFlag FLAG_HIDE_ROTOMS_ROOM_REFRIGERATOR
 * SetFlag FLAG_HIDE_ROTOMS_ROOM_FAN
 * SetFlag FLAG_HIDE_ROTOMS_ROOM_LAWN_MOWER
 * CheckDistributionEvent DISTRIBUTION_EVENT_ROTOM, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, RotomsRoom_RemoveBgEvents
 * GetRotomFormsInSave VAR_MAP_LOCAL_0x00, VAR_MAP_LOCAL_0x01, VAR_MAP_LOCAL_0x02, VAR_MAP_LOCAL_0x03, VAR_MAP_LOCAL_0x04
 * CallIfEq VAR_MAP_LOCAL_0x00, FALSE, RotomsRoom_ShowMicrowave
 * CallIfEq VAR_MAP_LOCAL_0x01, FALSE, RotomsRoom_ShowWashingMachine
 * CallIfEq VAR_MAP_LOCAL_0x02, FALSE, RotomsRoom_ShowRefrigerator
 * CallIfEq VAR_MAP_LOCAL_0x03, FALSE, RotomsRoom_ShowFan
 * CallIfEq VAR_MAP_LOCAL_0x04, FALSE, RotomsRoom_ShowLawnMower
 * End
 * ```
 */
internal object RotomsRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_OnTransition")
}

/**
 * Not ported yet. Decomp `RotomsRoom_OnResume`:
 * ```
 * End
 * ```
 */
internal object RotomsRoom_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_OnResume")
}

/**
 * Not ported yet. Decomp `RotomsRoom_ApplianceSpot`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GetPartyRotomCountAndFirst VAR_0x8003, VAR_RESULT
 * GoToIfEq VAR_0x8003, 0, RotomsRoom_ThereWasAnApplianceHere
 * Message RotomsRoom_Text_RevertRotomToOriginalForm
 * InitLocalTextMenu 31, 15, 0, VAR_RESULT
 * SetMenuXOriginToRight
 * AddMenuEntryImm RotomsRoom_Text_Recall, 0
 * ShowMenu
 * SetVar VAR_0x8008, VAR_RESULT
 * GoToIfEq VAR_0x8008, 0, RotomsRoom_GetRotomForRecall
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object RotomsRoom_ApplianceSpot : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_ApplianceSpot")
}

/**
 * Not ported yet. Decomp `RotomsRoom_OldNotebook`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message RotomsRoom_Text_ReadOldNotebook
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_PokemonEmergedFromLawnMower
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_PokemonHoveredInTheAir
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_INameThisRotom
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_AbilityToEnterMachinery
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_RotomAndIBecameFriends
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_FeelingOfMischief
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_RotomDisappeared
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_SearchForRotom
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, RotomsRoom_StopReading
 * Message RotomsRoom_Text_NotebookEnds
 * GoTo RotomsRoom_NotebookEnd
 * End
 * ```
 */
internal object RotomsRoom_OldNotebook : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_OldNotebook")
}

/**
 * Not ported yet. Decomp `RotomsRoom_OnFrame_ProfRowan`:
 * ```
 * LockAll
 * ClearFlag FLAG_HIDE_ROTOMS_ROOM_PROF_ROWAN
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * AddObject LOCALID_PROF_ROWAN
 * WaitSE SEQ_SE_DP_KAIDAN2_sseq
 * ApplyMovement LOCALID_PLAYER, RotomsRoom_Movement_PlayerNoticeRowan
 * ApplyMovement LOCALID_PROF_ROWAN, RotomsRoom_Movement_RowanEnter
 * WaitMovement
 * BufferPlayerName 0
 * Message RotomsRoom_Text_ImagineFindingYouHere
 * CloseMessage
 * GetPlayerMapPos VAR_0x8006, VAR_0x8007
 * CallIfGe VAR_0x8006, 10, RotomsRoom_EastReturn
 * CallIfLe VAR_0x8006, 4, RotomsRoom_WestReturn
 * ApplyMovement LOCALID_PROF_ROWAN, RotomsRoom_Movement_RowanWalkAround
 * WaitMovement
 * Message RotomsRoom_Text_PokemonThatSlipsIntoAppliances
 * CloseMessage
 * ApplyMovement LOCALID_PROF_ROWAN, RotomsRoom_Movement_RowanWalkBack
 * WaitMovement
 * Message RotomsRoom_Text_RotomInterestingPokemon
 * CloseMessage
 * ApplyMovement LOCALID_PROF_ROWAN, RotomsRoom_Movement_RowanLeave
 * WaitMovement
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * RemoveObject LOCALID_PROF_ROWAN
 * WaitSE SEQ_SE_DP_KAIDAN2_sseq
 * SetVar VAR_ROTOMS_ROOM_STATE, 2
 * ReleaseAll
 * End
 * ```
 */
internal object RotomsRoom_OnFrame_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RotomsRoom_OnFrame_ProfRowan")
}

/** Script ids on `MAP_HEADER_ROTOMS_ROOM`, keyed `region:bank:map:id`. */
internal val RotomsRoomScripts: Map<String, Script> =
    mapOf(
        "3:2:59:1" to RotomsRoom_Microwave,
        "3:2:59:2" to RotomsRoom_Refrigerator,
        "3:2:59:3" to RotomsRoom_WashingMachine,
        "3:2:59:4" to RotomsRoom_Fan,
        "3:2:59:5" to RotomsRoom_LawnMower,
        "3:2:59:6" to RotomsRoom_MysteriousNotebook,
        "3:2:59:7" to RotomsRoom_OnTransition,
        "3:2:59:8" to RotomsRoom_OnResume,
        "3:2:59:9" to RotomsRoom_ApplianceSpot,
        "3:2:59:10" to RotomsRoom_OldNotebook,
        "3:2:59:11" to RotomsRoom_OnFrame_ProfRowan,
    )
