package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Villa_OnTransition`:
 * ```
 * InitPersistedMapFeaturesForVilla
 * GetPlayerGender VAR_MAP_LOCAL_0x00
 * CallIfEq VAR_MAP_LOCAL_0x00, GENDER_MALE, Villa_SetCounterpartGraphicsDawn
 * CallIfEq VAR_MAP_LOCAL_0x00, GENDER_FEMALE, Villa_SetCounterpartGraphicsLucas
 * GoToIfSet FLAG_VILLA_VISITOR_OUTSIDE, Villa_OnTransitionEnd
 * SetFlag FLAG_HIDE_VILLA_RIVAL
 * SetFlag FLAG_HIDE_VILLA_COUNTERPART
 * SetFlag FLAG_HIDE_VILLA_PROF_ROWAN
 * SetFlag FLAG_HIDE_VILLA_MOM
 * SetFlag FLAG_HIDE_VILLA_ROARK
 * SetFlag FLAG_HIDE_VILLA_GARDENIA
 * SetFlag FLAG_HIDE_VILLA_FANTINA
 * SetFlag FLAG_HIDE_VILLA_MAYLENE
 * SetFlag FLAG_HIDE_VILLA_CRASHER_WAKE
 * SetFlag FLAG_HIDE_VILLA_BYRON
 * SetFlag FLAG_HIDE_VILLA_CANDICE
 * SetFlag FLAG_HIDE_VILLA_VOLKNER
 * SetFlag FLAG_HIDE_VILLA_CYNTHIA
 * SetFlag FLAG_HIDE_VILLA_FLINT
 * GoToIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_NONE, Villa_DontShowVisitor
 * SetVar VAR_MAP_LOCAL_0x0F, VAR_RESORT_VILLA_VISITOR
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_RIVAL, Villa_ShowRival
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_COUNTERPART, Villa_ShowCounterpart
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_PROF_ROWAN, Villa_TryShowProfRowan
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_MOM, Villa_ShowMom
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_ROARK, Villa_TryShowRoark
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_GARDENIA, Villa_TryShowGardenia
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_FANTINA, Villa_OnTransitionFantinaReturn
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_MAYLENE, Villa_TryShowMaylene
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_CRASHER_WAKE, Villa_OnTransitionWakeReturn
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_BYRON, Villa_TryShowByron
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_CANDICE, Villa_OnTransitionCandiceReturn
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_VOLKNER, Villa_ShowVolkner
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_CYNTHIA, Villa_OnTransitionCynthiaReturn
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_FLINT_VOLKNER, Villa_ShowFlintAndVolkner
 * CallIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_MAYLENE_CANDICE, Villa_ShowMayleneAndCandice
 * End
 * ```
 */
internal object Villa_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_OnTransition")
}

/**
 * Not ported yet. Decomp `Villa_Rival`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferRivalName 0
 * BufferPlayerName 1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_RivalMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_RivalMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_RivalMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_RivalMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_RivalMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Rival : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Rival")
}

/**
 * Not ported yet. Decomp `Villa_Counterpart`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_CounterpartMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_CounterpartMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_CounterpartMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_CounterpartMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_CounterpartMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Counterpart : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Counterpart")
}

/**
 * Not ported yet. Decomp `Villa_ProfRowan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_RowanMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_RowanMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_RowanMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_RowanMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_RowanMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_ProfRowan")
}

/**
 * Not ported yet. Decomp `Villa_Mom`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferRivalName 0
 * BufferPlayerName 1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_MomMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_MomMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_MomMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_MomMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_MomMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Mom : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Mom")
}

/**
 * Not ported yet. Decomp `Villa_Roark`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_RoarkMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_RoarkMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_RoarkMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_RoarkMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_RoarkMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Roark : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Roark")
}

/**
 * Not ported yet. Decomp `Villa_Gardenia`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_GardeniaMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_GardeniaMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_GardeniaMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_GardeniaMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_GardeniaMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Gardenia : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Gardenia")
}

/**
 * Not ported yet. Decomp `Villa_Fantina`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_FantinaMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_FantinaMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_FantinaMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_FantinaMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_FantinaMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Fantina : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Fantina")
}

/**
 * Not ported yet. Decomp `Villa_Maylene`:
 * ```
 * GoToIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_MAYLENE_CANDICE, Villa_MayleneAndCandice
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_MayleneMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_MayleneMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_MayleneMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_MayleneMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_MayleneMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Maylene : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Maylene")
}

/**
 * Not ported yet. Decomp `Villa_CrasherWake`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_WakeMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_WakeMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_WakeMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_WakeMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_WakeMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_CrasherWake : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_CrasherWake")
}

/**
 * Not ported yet. Decomp `Villa_Byron`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_ByronMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_ByronMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_ByronMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_ByronMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_ByronMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Byron : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Byron")
}

/**
 * Not ported yet. Decomp `Villa_Candice`:
 * ```
 * GoToIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_MAYLENE_CANDICE, Villa_MayleneAndCandice
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_CandiceMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_CandiceMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_CandiceMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_CandiceMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_CandiceMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Candice : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Candice")
}

/**
 * Not ported yet. Decomp `Villa_Volkner`:
 * ```
 * GoToIfEq VAR_RESORT_VILLA_VISITOR, VILLA_VISITOR_FLINT_VOLKNER, Villa_FlintAndVolkner
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_VolknerMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_VolknerMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_VolknerMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_VolknerMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_VolknerMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Volkner : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Volkner")
}

/**
 * Not ported yet. Decomp `Villa_Cynthia`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_CynthiaMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_CynthiaMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_CynthiaMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_CynthiaMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_CynthiaMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Cynthia")
}

/**
 * Not ported yet. Decomp `Villa_Flint`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_FlintMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_FlintMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_FlintMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_FlintMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_FlintMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_Flint : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Flint")
}

/**
 * Not ported yet. Decomp `Villa_MayleneAndCandice`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * BufferPlayerName 1
 * ApplyMovement LOCALID_CANDICE, Villa_Movement_CandiceFaceMaylene
 * ApplyMovement LOCALID_MAYLENE, Villa_Movement_MayleneFaceCandice
 * WaitMovement
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 0, Villa_MayleneAndCandiceMessage0
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 1, Villa_MayleneAndCandiceMessage1
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 2, Villa_MayleneAndCandiceMessage2
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 3, Villa_MayleneAndCandiceMessage3
 * CallIfEq VAR_RESORT_VILLA_VISITOR_MESSAGE_NUM, 4, Villa_MayleneAndCandiceMessage4
 * GoTo Villa_VisitorEnd
 * End
 * ```
 */
internal object Villa_MayleneAndCandice : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_MayleneAndCandice")
}

/**
 * Not ported yet. Decomp `Villa_CoordEvent_Fantina`:
 * ```
 * LockAll
 * PlaySE SEQ_SE_DP_DOOR_OPEN_sseq
 * ClearFlag FLAG_HIDE_VILLA_FANTINA
 * SetObjectEventPos LOCALID_FANTINA, 11, 11
 * SetObjectEventMovementType LOCALID_FANTINA, MOVEMENT_TYPE_LOOK_NORTH
 * SetObjectEventDir LOCALID_FANTINA, DIR_NORTH
 * AddObject LOCALID_FANTINA
 * WaitSE SEQ_SE_DP_DOOR_OPEN_sseq
 * ApplyMovement LOCALID_PLAYER, Villa_Movement_PlayerWatchFantinaEnter
 * ApplyMovement LOCALID_FANTINA, Villa_Movement_FantinaEnter
 * WaitMovement
 * SetFlag FLAG_VILLA_VISITOR_OUTSIDE
 * SetVar VAR_MAP_LOCAL_0x0F, 0
 * ReleaseAll
 * End
 * ```
 */
internal object Villa_CoordEvent_Fantina : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_CoordEvent_Fantina")
}

/**
 * Not ported yet. Decomp `Villa_CoordEvent_CrasherWake`:
 * ```
 * LockAll
 * PlaySE SEQ_SE_DP_DOOR_OPEN_sseq
 * ClearFlag FLAG_HIDE_VILLA_CRASHER_WAKE
 * SetObjectEventPos LOCALID_CRASHER_WAKE, 11, 11
 * SetObjectEventMovementType LOCALID_CRASHER_WAKE, MOVEMENT_TYPE_LOOK_NORTH
 * SetObjectEventDir LOCALID_CRASHER_WAKE, DIR_NORTH
 * AddObject LOCALID_CRASHER_WAKE
 * WaitSE SEQ_SE_DP_DOOR_OPEN_sseq
 * ApplyMovement LOCALID_PLAYER, Villa_Movement_PlayerWatchWakeEnter
 * ApplyMovement LOCALID_CRASHER_WAKE, Villa_Movement_WakeEnter
 * WaitMovement
 * SetFlag FLAG_VILLA_VISITOR_OUTSIDE
 * SetVar VAR_MAP_LOCAL_0x0F, 0
 * ReleaseAll
 * End
 * ```
 */
internal object Villa_CoordEvent_CrasherWake : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_CoordEvent_CrasherWake")
}

/**
 * Not ported yet. Decomp `Villa_CoordEvent_Candice`:
 * ```
 * LockAll
 * PlaySE SEQ_SE_DP_DOOR_OPEN_sseq
 * ClearFlag FLAG_HIDE_VILLA_CANDICE
 * SetObjectEventPos LOCALID_CANDICE, 11, 11
 * SetObjectEventMovementType LOCALID_CANDICE, MOVEMENT_TYPE_LOOK_NORTH
 * SetObjectEventDir LOCALID_CANDICE, DIR_NORTH
 * AddObject LOCALID_CANDICE
 * WaitSE SEQ_SE_DP_DOOR_OPEN_sseq
 * ApplyMovement LOCALID_PLAYER, Villa_Movement_PlayerWatchCandiceEnter
 * ApplyMovement LOCALID_CANDICE, Villa_Movement_CandiceEnter
 * WaitMovement
 * SetFlag FLAG_VILLA_VISITOR_OUTSIDE
 * SetVar VAR_MAP_LOCAL_0x0F, 0
 * ReleaseAll
 * End
 * ```
 */
internal object Villa_CoordEvent_Candice : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_CoordEvent_Candice")
}

/**
 * Not ported yet. Decomp `Villa_CoordEvent_Cynthia`:
 * ```
 * LockAll
 * PlaySE SEQ_SE_DP_DOOR_OPEN_sseq
 * ClearFlag FLAG_HIDE_VILLA_CYNTHIA
 * SetObjectEventPos LOCALID_CYNTHIA, 11, 11
 * SetObjectEventMovementType LOCALID_CYNTHIA, MOVEMENT_TYPE_LOOK_NORTH
 * SetObjectEventDir LOCALID_CYNTHIA, DIR_NORTH
 * AddObject LOCALID_CYNTHIA
 * WaitSE SEQ_SE_DP_DOOR_OPEN_sseq
 * ApplyMovement LOCALID_PLAYER, Villa_Movement_PlayerWatchCynthiaEnter
 * ApplyMovement LOCALID_CYNTHIA, Villa_Movement_CynthiaEnter
 * WaitMovement
 * SetFlag FLAG_VILLA_VISITOR_OUTSIDE
 * SetVar VAR_MAP_LOCAL_0x0F, 0
 * ReleaseAll
 * End
 * ```
 */
internal object Villa_CoordEvent_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_CoordEvent_Cynthia")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_Table`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionTable
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_Table : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_Table")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_BigSofa`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionBigSofa
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_BigSofa : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_BigSofa")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_SmallSofa`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionSmallSofa
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_SmallSofa : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_SmallSofa")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_Bed`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionBed
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_Bed : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_Bed")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_NightTable`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionNightTable
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_NightTable : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_NightTable")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_TVDummy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionTV
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_TVDummy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_TVDummy")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_AudioSystem`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * PlayMusic SEQ_PL_AUDIO_sseq
 * Message Villa_Text_DescriptionAudioSystem
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_AudioSystem : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_AudioSystem")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_Bookshelf`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionBookshelf
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_Bookshelf : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_Bookshelf")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_Rack`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfSet FLAG_VILLA_FURNITURE_MUSIC_BOX, Villa_StartMusicBox
 * Message Villa_Text_DescriptionRack
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_Rack : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_Rack")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_Houseplant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionHouseplant
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_Houseplant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_Houseplant")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_PCDesk`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * BufferPlayerName 0
 * Message Villa_Text_DescriptionPCDesk
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_PCDesk : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_PCDesk")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_MusicBox`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoTo Villa_StartMusicBox
 * End
 * ```
 */
internal object Villa_Furniture_MusicBox : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_MusicBox")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_PokemonBust`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionPokemonBust
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_PokemonBust : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_PokemonBust")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_PokemonBustSilver`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionPokemonBustSilver
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_PokemonBustSilver : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_PokemonBustSilver")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_Piano`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * PlayMusic SEQ_PL_PIANO_sseq
 * Message Villa_Text_DescriptionPiano
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_Piano : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_Piano")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_GuestSet`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionGuestSet
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_GuestSet : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_GuestSet")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_WallClock`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionWallClock
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_WallClock : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_WallClock")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_Masterpiece`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionMasterpiece
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_Masterpiece : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_Masterpiece")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_TeaSet`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionTeaSet
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_TeaSet : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_TeaSet")
}

/**
 * Not ported yet. Decomp `Villa_Furniture_Chandelier`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Villa_Text_DescriptionChandelier
 * GoTo Villa_Furniture_End
 * End
 * ```
 */
internal object Villa_Furniture_Chandelier : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_Furniture_Chandelier")
}

/**
 * Not ported yet. Decomp `Villa_OnFrame_FirstEntry`:
 * ```
 * LockAll
 * SetVar VAR_VILLA_STATE, 1
 * ShowMoney 21, 1
 * Message Villa_Text_OriginalFurnitureIsGone
 * InitLocalTextListMenu 1, 1, 0, VAR_0x8002
 * AddListMenuEntry Villa_Text_EntryTableFree, 0
 * ShowListMenu
 * GoToIfNe VAR_0x8002, VILLA_FURNITURE_TABLE, Villa_OrderTable
 * Call Villa_BuyFurniture
 * CloseMessage
 * Call Villa_WarpAndShowDeliveryGuyAndBook
 * ReleaseAll
 * End
 * ```
 */
internal object Villa_OnFrame_FirstEntry : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_OnFrame_FirstEntry")
}

/**
 * Not ported yet. Decomp `Villa_SchoolKidM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * ShowMoney 21, 1
 * Message Villa_Text_OrderTable
 * InitLocalTextListMenu 1, 1, 0, VAR_0x8002
 * AddListMenuEntry Villa_Text_EntryTableFree, 0
 * ShowListMenu
 * GoToIfNe VAR_0x8002, VILLA_FURNITURE_TABLE, Villa_OrderTable2
 * Call Villa_BuyFurniture
 * CloseMessage
 * Call Villa_WarpAndShowDeliveryGuyAndBook
 * ReleaseAll
 * End
 * ```
 */
internal object Villa_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_SchoolKidM")
}

/**
 * Not ported yet. Decomp `Villa_CoordEvent_DontGoYet`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_SCHOOL_KID_M, Villa_Movement_SchoolKidMWalkOnSpotSouth
 * WaitMovement
 * Message Villa_Text_DontGoYet
 * CloseMessage
 * ApplyMovement LOCALID_PLAYER, Villa_Movement_PlayerWalkNorth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object Villa_CoordEvent_DontGoYet : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_CoordEvent_DontGoYet")
}

/**
 * Not ported yet. Decomp `Villa_OrderForm`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * ShowMoney 21, 1
 * BufferPlayerName 1
 * Message Villa_Text_PlayerOpenedOrderForm
 * Call Villa_CheckHasAllFurniture
 * GoToIfEq VAR_RESULT, TRUE, Villa_ListOfPurchases
 * GoTo Villa_OrderWhichFurniture
 * End
 * ```
 */
internal object Villa_OrderForm : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Villa_OrderForm")
}

/** Script ids on `MAP_HEADER_VILLA`, keyed `region:bank:map:id`. */
internal val VillaScripts: Map<String, Script> =
    mapOf(
        "3:1:208:1" to Villa_OnTransition,
        "3:1:208:2" to Villa_Rival,
        "3:1:208:3" to Villa_Counterpart,
        "3:1:208:4" to Villa_ProfRowan,
        "3:1:208:5" to Villa_Mom,
        "3:1:208:6" to Villa_Roark,
        "3:1:208:7" to Villa_Gardenia,
        "3:1:208:8" to Villa_Fantina,
        "3:1:208:9" to Villa_Maylene,
        "3:1:208:10" to Villa_CrasherWake,
        "3:1:208:11" to Villa_Byron,
        "3:1:208:12" to Villa_Candice,
        "3:1:208:13" to Villa_Volkner,
        "3:1:208:14" to Villa_Cynthia,
        "3:1:208:15" to Villa_Flint,
        "3:1:208:16" to Villa_MayleneAndCandice,
        "3:1:208:17" to Villa_CoordEvent_Fantina,
        "3:1:208:18" to Villa_CoordEvent_CrasherWake,
        "3:1:208:19" to Villa_CoordEvent_Candice,
        "3:1:208:20" to Villa_CoordEvent_Cynthia,
        "3:1:208:21" to Villa_Furniture_Table,
        "3:1:208:22" to Villa_Furniture_BigSofa,
        "3:1:208:23" to Villa_Furniture_SmallSofa,
        "3:1:208:24" to Villa_Furniture_Bed,
        "3:1:208:25" to Villa_Furniture_NightTable,
        "3:1:208:26" to Villa_Furniture_TVDummy,
        "3:1:208:27" to Villa_Furniture_AudioSystem,
        "3:1:208:28" to Villa_Furniture_Bookshelf,
        "3:1:208:29" to Villa_Furniture_Rack,
        "3:1:208:30" to Villa_Furniture_Houseplant,
        "3:1:208:31" to Villa_Furniture_PCDesk,
        "3:1:208:32" to Villa_Furniture_MusicBox,
        "3:1:208:33" to Villa_Furniture_PokemonBust,
        "3:1:208:34" to Villa_Furniture_PokemonBustSilver,
        "3:1:208:35" to Villa_Furniture_Piano,
        "3:1:208:36" to Villa_Furniture_GuestSet,
        "3:1:208:37" to Villa_Furniture_WallClock,
        "3:1:208:38" to Villa_Furniture_Masterpiece,
        "3:1:208:39" to Villa_Furniture_TeaSet,
        "3:1:208:40" to Villa_Furniture_Chandelier,
        "3:1:208:41" to Villa_OnFrame_FirstEntry,
        "3:1:208:42" to Villa_SchoolKidM,
        "3:1:208:43" to Villa_CoordEvent_DontGoYet,
        "3:1:208:44" to Villa_OrderForm,
    )
