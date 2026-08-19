package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneStore5f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object VeilstoneStore5F_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore5f.VeilstoneStore5F_Text_GrabADrinkAndUnwind)
}

internal object VeilstoneStore5F_MiddleAgedWoman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore5f.VeilstoneStore5F_Text_TheyConsiderMeARegular)
}

/**
 * Not ported yet. Decomp `VeilstoneStore5F_Collector1`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_VEILSTONE_STORE_5F_STICKY_BARB, VeilstoneStore5F_Collector1AfterItemGiven
 * Message VeilstoneStore5F_Text_GiftThisStickyBarb
 * SetVar LOCAL_VAR_ITEM_ID, ITEM_STICKY_BARB
 * SetVar LOCAL_VAR_COUNT, 1
 * GoToIfCannotFitItem LOCAL_VAR_ITEM_ID, LOCAL_VAR_COUNT, VAR_RESULT, VeilstoneStore5F_Collector1BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_VEILSTONE_STORE_5F_STICKY_BARB
 * GoTo VeilstoneStore5F_Collector1AfterItemGiven
 * End
 * ```
 */
internal object VeilstoneStore5F_Collector1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore5F_Collector1")
}

internal object VeilstoneStore5F_Collector2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStore5f.VeilstoneStore5F_Text_TwoBuffGuysSideBySide)
}

internal object VeilstoneStore5F_Directory : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneStore5f.VeilstoneStore5F_Text_Directory)
}

/**
 * Not ported yet. Decomp `VeilstoneStore5F_VendingMachine`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message VeilstoneStore5F_Text_WhichDrinkWouldYouLike
 * ShowMoney 20, 2
 * GoTo VeilstoneStore5F_VendingMachineMenu
 * ```
 */
internal object VeilstoneStore5F_VendingMachine : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStore5F_VendingMachine")
}

/** Script ids on `MAP_HEADER_VEILSTONE_STORE_5F`, keyed `region:bank:map:id`. */
internal val VeilstoneStore5fScripts: Map<String, Script> =
    mapOf(
        "3:0:141:1" to VeilstoneStore5F_BugCatcher,
        "3:0:141:2" to VeilstoneStore5F_MiddleAgedWoman,
        "3:0:141:3" to VeilstoneStore5F_Collector1,
        "3:0:141:4" to VeilstoneStore5F_Collector2,
        "3:0:141:5" to VeilstoneStore5F_Directory,
        "3:0:141:6" to VeilstoneStore5F_VendingMachine,
    )
