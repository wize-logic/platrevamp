package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CanalaveLibrary2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveLibrary2F_SchoolKidM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_LAKE_VALOR_EXPLODED, CanalaveLibrary2F_TremorWasWicked
 * Message CanalaveLibrary2F_Text_ThirdFloorEasyRead
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object CanalaveLibrary2F_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveLibrary2F_SchoolKidM")
}

/**
 * Not ported yet. Decomp `CanalaveLibrary2F_Bookshelves`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfGe VAR_ARCEUS_EVENT_STATE, 3, CanalaveLibrary2F_SinnohAsToldOnPlates
 * Message CanalaveLibrary2F_Text_BookshelvesAreCrammed
 * GoTo CanalaveLibrary2F_BookshelvesEnd
 * End
 * ```
 */
internal object CanalaveLibrary2F_Bookshelves : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveLibrary2F_Bookshelves")
}

internal object CanalaveLibrary2F_Shelves : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(CanalaveLibrary2f.CanalaveLibrary2F_Text_ShelvesLinedWithBooks)
}

internal object CanalaveLibrary2F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(CanalaveLibrary2f.CanalaveLibrary2F_Text_RefrainFromBringingFood)
}

/**
 * Not ported yet. Decomp `CanalaveLibrary2F_OnTransition`:
 * ```
 * SetFlag FLAG_HIDE_CANALAVE_LIBRARY_2F_HIKER
 * CallIfEq VAR_ARCEUS_EVENT_STATE, 2, CanalaveLibrary2F_ShowHiker
 * End
 * ```
 */
internal object CanalaveLibrary2F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveLibrary2F_OnTransition")
}

/**
 * Not ported yet. Decomp `CanalaveLibrary2F_OnFrame_Hiker`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_HIKER, CanalaveLibrary2F_Movement_HikerNoticeWalkToPlayer
 * WaitMovement
 * Message CanalaveLibrary2F_Text_WantToHearAboutJourney
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, CanalaveLibrary2F_TheWayISeeIt
 * GoToIfEq VAR_RESULT, MENU_NO, CanalaveLibrary2F_LetsNotBeHasty
 * End
 * ```
 */
internal object CanalaveLibrary2F_OnFrame_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveLibrary2F_OnFrame_Hiker")
}

/** Script ids on `MAP_HEADER_CANALAVE_LIBRARY_2F`, keyed `region:bank:map:id`. */
internal val CanalaveLibrary2fScripts: Map<String, Script> =
    mapOf(
        "3:0:39:1" to CanalaveLibrary2F_SchoolKidM,
        "3:0:39:2" to CanalaveLibrary2F_Bookshelves,
        "3:0:39:3" to CanalaveLibrary2F_Shelves,
        "3:0:39:4" to CanalaveLibrary2F_BgSign,
        "3:0:39:5" to CanalaveLibrary2F_OnTransition,
        "3:0:39:6" to CanalaveLibrary2F_OnFrame_Hiker,
    )
