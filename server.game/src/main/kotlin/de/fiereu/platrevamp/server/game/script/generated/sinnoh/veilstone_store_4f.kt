package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneStore4f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneStore4F_Attendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckIsDepartmentStoreRegular VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, VeilstoneStore4F_AttendantPersonalized
 * Message VeilstoneStore4F_Text_MayIHelpYou
 * InitGlobalTextMenu 1, 1, 0, VAR_RESULT
 * AddMenuEntryImm MenuEntries_Text_WhatIsRecommended, 1
 * AddMenuEntryImm MenuEntries_Text_NothingThanks, 0
 * ShowMenu
 * GoToIfEq VAR_RESULT, 1, VeilstoneStore4F_AttendantYellowCushion
 * GoTo VeilstoneStore4F_AttendantPleaseEnjoyYourself
 * ```
 */
internal object VeilstoneStore4F_Attendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore4F_Attendant")
}

internal object VeilstoneStore4F_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore4f.VeilstoneStore4F_Text_QuickBallOrTimerBall)
}

internal object VeilstoneStore4F_Pokefan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore4f.VeilstoneStore4F_Text_BoyIsTrainingHisImage)
}

internal object VeilstoneStore4F_SchoolBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore4f.VeilstoneStore4F_Text_NeedAnotherCopyOfGame)
}

/**
 * Not ported yet. Decomp `VeilstoneStore4F_TopDecorVendor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Common_VendorGreeting
 * CloseMessageWithoutErasing
 * PokeMartDecor MART_DECOR_ID_VEILSTONE_4F_UP
 * ReleaseAll
 * End
 * ```
 */
internal object VeilstoneStore4F_TopDecorVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore4F_TopDecorVendor")
}

/**
 * Not ported yet. Decomp `VeilstoneStore4F_BottomDecorVendor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Common_VendorGreeting
 * CloseMessageWithoutErasing
 * PokeMartDecor MART_DECOR_ID_VEILSTONE_4F_DOWN
 * ReleaseAll
 * End
 * ```
 */
internal object VeilstoneStore4F_BottomDecorVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore4F_BottomDecorVendor")
}

internal object VeilstoneStore4F_Directory : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneStore4f.VeilstoneStore4F_Text_Directory)
}

/** Script ids on `MAP_HEADER_VEILSTONE_STORE_4F`, keyed `region:bank:map:id`. */
internal val VeilstoneStore4fScripts: Map<String, Script> =
    mapOf(
        "3:0:140:1" to VeilstoneStore4F_Attendant,
        "3:0:140:2" to VeilstoneStore4F_NinjaBoy,
        "3:0:140:3" to VeilstoneStore4F_Pokefan,
        "3:0:140:4" to VeilstoneStore4F_SchoolBoy,
        "3:0:140:5" to VeilstoneStore4F_TopDecorVendor,
        "3:0:140:6" to VeilstoneStore4F_BottomDecorVendor,
        "3:0:140:7" to VeilstoneStore4F_Directory,
    )
