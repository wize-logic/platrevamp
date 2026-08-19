package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneStore3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneStore3F_Attendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckIsDepartmentStoreRegular VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, VeilstoneStore3F_AttendantPersonalized
 * Message VeilstoneStore3F_Text_MayIHelpYou
 * InitGlobalTextMenu 1, 1, 0, VAR_RESULT
 * AddMenuEntryImm MenuEntries_Text_WhatIsRecommended, 1
 * AddMenuEntryImm MenuEntries_Text_NothingThanks, 0
 * ShowMenu
 * GoToIfEq VAR_RESULT, 1, VeilstoneStore3F_AttendantFalseSwipe
 * GoTo VeilstoneStore3F_AttendantPleaseEnjoyYourself
 * ```
 */
internal object VeilstoneStore3F_Attendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore3F_Attendant")
}

internal object VeilstoneStore3F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore3f.VeilstoneStore3F_Text_FriendTradedMeMachoke)
}

internal object VeilstoneStore3F_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore3f.VeilstoneStore3F_Text_WroteSecretsInMyMail)
}

internal object VeilstoneStore3F_Breeder : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore3f.VeilstoneStore3F_Text_WantToBuyAllMerchandise)
}

/**
 * Not ported yet. Decomp `VeilstoneStore3F_TopVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_VEILSTONE_3F_UP
 * End
 * ```
 */
internal object VeilstoneStore3F_TopVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore3F_TopVendor")
}

/**
 * Not ported yet. Decomp `VeilstoneStore3F_BottomVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_VEILSTONE_3F_DOWN
 * End
 * ```
 */
internal object VeilstoneStore3F_BottomVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore3F_BottomVendor")
}

internal object VeilstoneStore3F_Directory : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneStore3f.VeilstoneStore3F_Text_Directory)
}

/** Script ids on `MAP_HEADER_VEILSTONE_STORE_3F`, keyed `region:bank:map:id`. */
internal val VeilstoneStore3fScripts: Map<String, Script> =
    mapOf(
        "3:0:139:1" to VeilstoneStore3F_Attendant,
        "3:0:139:2" to VeilstoneStore3F_Twin,
        "3:0:139:3" to VeilstoneStore3F_Guitarist,
        "3:0:139:4" to VeilstoneStore3F_Breeder,
        "3:0:139:5" to VeilstoneStore3F_TopVendor,
        "3:0:139:6" to VeilstoneStore3F_BottomVendor,
        "3:0:139:7" to VeilstoneStore3F_Directory,
    )
