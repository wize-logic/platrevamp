package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route224_OnTransition`:
 * ```
 * CallIfEq VAR_SHAYMIN_EVENT_STATE, 1, Route224_IncreaseVars
 * GoToIfSet FLAG_WROTE_ON_ROUTE_224_TABLET, Route224_DontHideProfOak
 * CheckGameCompleted VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route224_DontHideProfOak
 * GetNationalDexEnabled VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route224_DontHideProfOak
 * CheckItem ITEM_OAKS_LETTER, 1, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route224_DontHideProfOak
 * CheckDistributionEvent DISTRIBUTION_EVENT_SHAYMIN, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route224_DontHideProfOak
 * ClearFlag FLAG_HIDE_ROUTE_224_PROF_OAK
 * ```
 */
internal object Route224_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route224_OnTransition")
}

/**
 * Not ported yet. Decomp `Route224_OnResume`:
 * ```
 * GoToIfSet FLAG_WROTE_ON_ROUTE_224_TABLET, Route224_OnResumeEnd
 * CallIfEq VAR_ROUTE_224_PROF_OAK_STATE, 1, Route224_SetProfOakDirNorth
 * ```
 */
internal object Route224_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route224_OnResume")
}

/**
 * Not ported yet. Decomp `Route224_Tablet`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_WROTE_ON_ROUTE_224_TABLET, Route224_NameWhomIThank
 * Message Route224_Text_SurfaceIsUnmarked
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route224_Tablet : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route224_Tablet")
}

/**
 * Not ported yet. Decomp `Route224_ProfOak`:
 * ```
 * GoToIfSet FLAG_WROTE_ON_ROUTE_224_TABLET, Route224_WhatWasThatPokemon2Return2
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_ROUTE_224_PROF_OAK_STATE, 1
 * BufferPlayerName 0
 * GetPlayerGender VAR_RESULT
 * GoToIfEq VAR_RESULT, GENDER_FEMALE, Route224_ExamineTabletFemale
 * Message Route224_Text_ExamineTabletMale
 * ```
 */
internal object Route224_ProfOak : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route224_ProfOak")
}

/**
 * Not ported yet. Decomp `Route224_CoordEvent_Marley`:
 * ```
 * LockAll
 * ClearFlag FLAG_HIDE_ROUTE_224_MARLEY
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * GoToIfEq VAR_0x8005, 496, Route224_MarleyWalkToPlayerZ496
 * GoToIfEq VAR_0x8005, 497, Route224_MarleyWalkToPlayerZ497
 * GoToIfEq VAR_0x8005, 498, Route224_MarleyWalkToPlayerZ498
 * End
 * ```
 */
internal object Route224_CoordEvent_Marley : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route224_CoordEvent_Marley")
}

/**
 * Not ported yet. Decomp `Route224_Marley`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_WROTE_ON_ROUTE_224_TABLET, Route224_ThankYouToo
 * Message Route224_Text_ThatStoneTablet
 * WaitButton
 * CloseMessage
 * ApplyMovement LOCALID_MARLEY, Route224_Movement_MarleyFaceNorth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object Route224_Marley : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route224_Marley")
}

/** Script ids on `MAP_HEADER_ROUTE_224`, keyed `region:bank:map:id`. */
internal val Route224Scripts: Map<String, Script> =
    mapOf(
        "3:1:143:1" to Route224_OnTransition,
        "3:1:143:2" to Route224_OnResume,
        "3:1:143:3" to Route224_Tablet,
        "3:1:143:4" to Route224_ProfOak,
        "3:1:143:5" to Route224_CoordEvent_Marley,
        "3:1:143:6" to Route224_Marley,
    )
