package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneStore2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneStore2F_Attendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckIsDepartmentStoreRegular VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, VeilstoneStore2F_AttendantPersonalized
 * Message VeilstoneStore2F_Text_MayIHelpYou
 * InitGlobalTextMenu 1, 1, 0, VAR_RESULT
 * AddMenuEntryImm MenuEntries_Text_WhatIsRecommended, 1
 * AddMenuEntryImm MenuEntries_Text_NothingThanks, 0
 * ShowMenu
 * GoToIfEq VAR_RESULT, 1, VeilstoneStore2F_AttendantProtein
 * GoTo VeilstoneStore2F_AttendantPleaseEnjoyYourself
 * ```
 */
internal object VeilstoneStore2F_Attendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore2F_Attendant")
}

internal object VeilstoneStore2F_Lady : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore2f.VeilstoneStore2F_Text_MatchingDresses)
}

internal object VeilstoneStore2F_BugCatcher1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore2f.VeilstoneStore2F_Text_GivingHPUpToKricketot)
}

internal object VeilstoneStore2F_BugCatcher2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore2f.VeilstoneStore2F_Text_GettingTheCarbos)
}

/**
 * Not ported yet. Decomp `VeilstoneStore2F_PoketchVendor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckPoketchAppRegistered POKETCH_APPID_COUNTER, VAR_RESULT
 * GoToIfEq VAR_RESULT, 1, VeilstoneStore2F_PoketchVendorAfterAppGiven
 * Message VeilstoneStore2F_Text_GivingCounterAppAsPromotion
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, VeilstoneStore2F_PoketchVendorDeclined
 * Message VeilstoneStore2F_Text_HereYouGo
 * SetVar VAR_0x8004, POKETCH_APPID_COUNTER
 * Common_GivePoketchApp
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object VeilstoneStore2F_PoketchVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore2F_PoketchVendor")
}

/**
 * Not ported yet. Decomp `VeilstoneStore2F_TopVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_VEILSTONE_2F_UP
 * End
 * ```
 */
internal object VeilstoneStore2F_TopVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore2F_TopVendor")
}

/**
 * Not ported yet. Decomp `VeilstoneStore2F_MiddleVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_VEILSTONE_2F_MID
 * End
 * ```
 */
internal object VeilstoneStore2F_MiddleVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore2F_MiddleVendor")
}

internal object VeilstoneStore2F_Directory : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneStore2f.VeilstoneStore2F_Text_Directory)
}

/** Script ids on `MAP_HEADER_VEILSTONE_STORE_2F`, keyed `region:bank:map:id`. */
internal val VeilstoneStore2fScripts: Map<String, Script> =
    mapOf(
        "3:0:138:1" to VeilstoneStore2F_Attendant,
        "3:0:138:2" to VeilstoneStore2F_Lady,
        "3:0:138:3" to VeilstoneStore2F_BugCatcher1,
        "3:0:138:4" to VeilstoneStore2F_BugCatcher2,
        "3:0:138:5" to VeilstoneStore2F_PoketchVendor,
        "3:0:138:6" to VeilstoneStore2F_TopVendor,
        "3:0:138:7" to VeilstoneStore2F_MiddleVendor,
        "3:0:138:8" to VeilstoneStore2F_Directory,
    )
