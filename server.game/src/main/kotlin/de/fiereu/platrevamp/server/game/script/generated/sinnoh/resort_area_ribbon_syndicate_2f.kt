package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ResortAreaRibbonSyndicate2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicate2F_Receptionist3`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_GOT_SPA_TREATMENT_RESORT_AREA_RIBBON_SYNDICATE_2F, ResortAreaRibbonSyndicate2F_OneSessionADay
 * GoToIfEq VAR_MAP_LOCAL_0x0A, 1, ResortAreaRibbonSyndicate2F_OneSessionADay
 * GetFirstNonEggInParty VAR_MAP_LOCAL_0x00
 * BufferPlayerName 0
 * BufferPartyMonNickname 1, VAR_MAP_LOCAL_0x00
 * Message ResortAreaRibbonSyndicate2F_Text_CareToHaveSpaTreatment
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, ResortAreaRibbonSyndicate2F_SeeYouAgain
 * GoTo ResortAreaRibbonSyndicate2F_RightThisWayPlease
 * ```
 */
internal object ResortAreaRibbonSyndicate2F_Receptionist3 : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port ResortAreaRibbonSyndicate2F_Receptionist3")
}

internal object ResortAreaRibbonSyndicate2F_Receptionist1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ResortAreaRibbonSyndicate2f.ResortAreaRibbonSyndicate2F_Text_KeepFromSeeingOthers)
}

internal object ResortAreaRibbonSyndicate2F_Receptionist2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ResortAreaRibbonSyndicate2f.ResortAreaRibbonSyndicate2F_Text_OnlyFiveMembersADay)
}

internal object ResortAreaRibbonSyndicate2F_Receptionist4 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ResortAreaRibbonSyndicate2f.ResortAreaRibbonSyndicate2F_Text_BringMembersCloser)
}

/** Script ids on `MAP_HEADER_RESORT_AREA_RIBBON_SYNDICATE_2F`, keyed `region:bank:map:id`. */
internal val ResortAreaRibbonSyndicate2fScripts: Map<String, Script> =
    mapOf(
        "3:1:206:1" to ResortAreaRibbonSyndicate2F_Receptionist3,
        "3:1:206:2" to ResortAreaRibbonSyndicate2F_Receptionist1,
        "3:1:206:3" to ResortAreaRibbonSyndicate2F_Receptionist2,
        "3:1:206:4" to ResortAreaRibbonSyndicate2F_Receptionist4,
    )
