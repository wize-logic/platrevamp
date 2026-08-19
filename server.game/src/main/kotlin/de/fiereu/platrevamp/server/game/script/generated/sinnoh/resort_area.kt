package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ResortArea
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object ResortArea_Beauty1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ResortArea.TraveledLongWay)
}

internal object ResortArea_Beauty2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ResortArea.NothingTooGood)
}

/**
 * Not ported yet. Decomp `ResortArea_AceTrainerF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfUnset FLAG_JOINED_RIBBON_SYNDICATE, ResortArea_LongToBecomeMember
 * CallIfSet FLAG_JOINED_RIBBON_SYNDICATE, ResortArea_YouAreAMember
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object ResortArea_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_AceTrainerF")
}

internal object ResortArea_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ResortArea.DigUpCoolStuff)
}

/**
 * Not ported yet. Decomp `ResortArea_MapSignpost`:
 * ```
 * ShowMapSign ResortArea_Text_MapSign
 * End
 * ```
 */
internal object ResortArea_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_MapSignpost")
}

/**
 * Not ported yet. Decomp `ResortArea_SignboardRibbonSyndicate`:
 * ```
 * ShowLandmarkSign ResortArea_Text_SignRibbonSyndicate
 * End
 * ```
 */
internal object ResortArea_SignboardRibbonSyndicate : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_SignboardRibbonSyndicate")
}

internal object ResortArea_SwimmerM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ResortArea.SomethingLurks)
}

/**
 * Not ported yet. Decomp `ResortArea_CoordEvent_SchoolKidM`:
 * ```
 * LockAll
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8005, 472, ResortArea_SchoolKidMWalkToPlayerZ472
 * CallIfEq VAR_0x8005, 473, ResortArea_SchoolKidMWalkToPlayerZ473
 * CallIfEq VAR_0x8005, 474, ResortArea_SchoolKidMWalkToPlayerZ474
 * Message ResortArea_Text_HaveThisVilla
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, ResortArea_DeclinedVilla
 * SaveTVSegmentHomeAndManorNoFurniture
 * Message ResortArea_Text_LoadOffMyMind
 * CloseMessage
 * CallIfEq VAR_0x8005, 472, ResortArea_WalkToVillaZ472
 * CallIfEq VAR_0x8005, 473, ResortArea_WalkToVillaZ473
 * CallIfEq VAR_0x8005, 474, ResortArea_WalkToVillaZ474
 * Message ResortArea_Text_StepInside
 * CloseMessage
 * ApplyMovement LOCALID_SCHOOL_KID_M, ResortArea_Movement_SchoolKidMWalkOnSpotNorth
 * WaitMovement
 * LoadDoorAnimation 25, 14, 22, 21, ANIMATION_TAG_DOOR_1
 * PlayDoorOpenAnimation ANIMATION_TAG_DOOR_1
 * WaitForAnimation ANIMATION_TAG_DOOR_1
 * ApplyMovement LOCALID_SCHOOL_KID_M, ResortArea_Movement_SchoolKidMEnterVilla
 * ApplyMovement LOCALID_PLAYER, ResortArea_Movement_PlayerEnterVilla
 * WaitMovement
 * PlayDoorCloseAnimation ANIMATION_TAG_DOOR_1
 * WaitForAnimation ANIMATION_TAG_DOOR_1
 * UnloadAnimation ANIMATION_TAG_DOOR_1
 * RemoveObject LOCALID_SCHOOL_KID_M
 * SetVar VAR_RESORT_AREA_STATE, 1
 * SetVar VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_NONE
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_VILLA, 10, 6, DIR_WEST
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object ResortArea_CoordEvent_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_CoordEvent_SchoolKidM")
}

/**
 * Not ported yet. Decomp `ResortArea_ProfRowan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message ResortArea_Text_RowanAskVisit
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, ResortArea_ProfRowanDeclinedVisit
 * Message ResortArea_Text_RowanAcceptedVisit
 * CloseMessage
 * SetFlag FLAG_HIDE_RESORT_AREA_PROF_ROWAN
 * SetVar VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_PROF_ROWAN
 * SetFlag FLAG_VILLA_VISITOR_INSIDE
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_VILLA, 11, 11, DIR_NORTH
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object ResortArea_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_ProfRowan")
}

/**
 * Not ported yet. Decomp `ResortArea_Roark`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message ResortArea_Text_RoarkAskVisit
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, ResortArea_RoarkDeclinedVisit
 * Message ResortArea_Text_RoarkAcceptedVisit
 * CloseMessage
 * SetFlag FLAG_HIDE_RESORT_AREA_ROARK
 * SetVar VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_ROARK
 * SetFlag FLAG_VILLA_VISITOR_INSIDE
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_VILLA, 11, 11, DIR_NORTH
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object ResortArea_Roark : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_Roark")
}

/**
 * Not ported yet. Decomp `ResortArea_Gardenia`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message ResortArea_Text_GardeniaAskVisit
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, ResortArea_GardeniaDeclinedVisit
 * Message ResortArea_Text_GardeniaAcceptedVisit
 * CloseMessage
 * SetFlag FLAG_HIDE_RESORT_AREA_GARDENIA
 * SetVar VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_GARDENIA
 * SetFlag FLAG_VILLA_VISITOR_INSIDE
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_VILLA, 11, 11, DIR_NORTH
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object ResortArea_Gardenia : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_Gardenia")
}

/**
 * Not ported yet. Decomp `ResortArea_Maylene`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message ResortArea_Text_MayleneAskVisit
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, ResortArea_MayleneDeclinedVisit
 * Message ResortArea_Text_MayleneAcceptedVisit
 * CloseMessage
 * SetFlag FLAG_HIDE_RESORT_AREA_MAYLENE
 * SetVar VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_MAYLENE
 * SetFlag FLAG_VILLA_VISITOR_INSIDE
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_VILLA, 11, 11, DIR_NORTH
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object ResortArea_Maylene : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_Maylene")
}

/**
 * Not ported yet. Decomp `ResortArea_Byron`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message ResortArea_Text_ByronAskVisit
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, ResortArea_ByronDeclinedVisit
 * Message ResortArea_Text_ByronAcceptedVisit
 * CloseMessage
 * SetFlag FLAG_HIDE_RESORT_AREA_BYRON
 * SetVar VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_BYRON
 * SetFlag FLAG_VILLA_VISITOR_INSIDE
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_VILLA, 11, 11, DIR_NORTH
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object ResortArea_Byron : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_Byron")
}

/**
 * Not ported yet. Decomp `ResortArea_OnTransition`:
 * ```
 * SetFlag FLAG_HIDE_RESORT_AREA_PROF_ROWAN
 * SetFlag FLAG_HIDE_RESORT_AREA_ROARK
 * SetFlag FLAG_HIDE_RESORT_AREA_GARDENIA
 * SetFlag FLAG_HIDE_RESORT_AREA_MAYLENE
 * SetFlag FLAG_HIDE_RESORT_AREA_BYRON
 * GoToIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_NONE, ResortArea_DontShowVisitor
 * GoToIfEq VAR_RESORT_AREA_STATE, 0, ResortArea_DontShowVisitor
 * GoToIfSet FLAG_VILLA_VISITOR_INSIDE, ResortArea_DontShowVisitor
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_PROF_ROWAN, ResortArea_ShowProfRowan
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_ROARK, ResortArea_ShowRoark
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_GARDENIA, ResortArea_ShowGardenia
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_MAYLENE, ResortArea_ShowMaylene
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_BYRON, ResortArea_ShowByron
 * End
 * ```
 */
internal object ResortArea_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_OnTransition")
}

/**
 * Not ported yet. Decomp `ResortArea_SignboardVilla`:
 * ```
 * ShowLandmarkSign ResortArea_Text_SignVilla
 * End
 * ```
 */
internal object ResortArea_SignboardVilla : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortArea_SignboardVilla")
}

/** Script ids on `MAP_HEADER_RESORT_AREA`, keyed `region:bank:map:id`. */
internal val ResortAreaScripts: Map<String, Script> =
    mapOf(
        "3:1:201:1" to ResortArea_Beauty1,
        "3:1:201:2" to ResortArea_Beauty2,
        "3:1:201:3" to ResortArea_AceTrainerF,
        "3:1:201:4" to ResortArea_BlackBelt,
        "3:1:201:5" to ResortArea_MapSignpost,
        "3:1:201:6" to ResortArea_SignboardRibbonSyndicate,
        "3:1:201:7" to ResortArea_SwimmerM,
        "3:1:201:8" to ResortArea_CoordEvent_SchoolKidM,
        "3:1:201:9" to ResortArea_ProfRowan,
        "3:1:201:10" to ResortArea_Roark,
        "3:1:201:11" to ResortArea_Gardenia,
        "3:1:201:12" to ResortArea_Maylene,
        "3:1:201:13" to ResortArea_Byron,
        "3:1:201:14" to ResortArea_OnTransition,
        "3:1:201:15" to ResortArea_SignboardVilla,
    )
