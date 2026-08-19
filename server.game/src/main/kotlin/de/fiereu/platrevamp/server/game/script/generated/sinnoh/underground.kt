package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Underground_OnTransition`:
 * ```
 * Dummy14F
 * SetObjectEventPos LOCALID_GOODS_VENDOR_1, 72, 104
 * SetObjectEventPos LOCALID_GOODS_VENDOR_2, 424, 87
 * SetObjectEventPos LOCALID_GOODS_VENDOR_3, 200, 185
 * SetObjectEventPos LOCALID_GOODS_VENDOR_4, 335, 264
 * SetObjectEventPos LOCALID_GOODS_VENDOR_5, 175, 279
 * SetObjectEventPos LOCALID_GOODS_VENDOR_6, 424, 439
 * SetObjectEventPos LOCALID_GOODS_VENDOR_7, 87, 456
 * SetObjectEventPos LOCALID_GOODS_VENDOR_8, 311, 358
 * SetObjectEventPos LOCALID_TRAPS_VENDOR_1, 232, 87
 * SetObjectEventPos LOCALID_TRAPS_VENDOR_2, 328, 151
 * SetObjectEventPos LOCALID_TRAPS_VENDOR_3, 232, 215
 * SetObjectEventPos LOCALID_TRAPS_VENDOR_4, 232, 298
 * SetObjectEventPos LOCALID_TRAPS_VENDOR_5, 279, 328
 * SetObjectEventPos LOCALID_TRAPS_VENDOR_6, 279, 456
 * SetObjectEventPos LOCALID_TRAPS_VENDOR_7, 183, 392
 * SetObjectEventPos LOCALID_TRAPS_VENDOR_8, 279, 245
 * SetObjectEventPos LOCALID_TREASURES_VENDOR_1, 40, 471
 * SetObjectEventPos LOCALID_TREASURES_VENDOR_2, 471, 72
 * SetObjectEventPos LOCALID_TREASURES_VENDOR_3, 471, 471
 * SetObjectEventPos LOCALID_TREASURES_VENDOR_4, 40, 72
 * End
 * ```
 */
internal object Underground_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Underground_OnTransition")
}

/**
 * Not ported yet. Decomp `Underground_OnResume`:
 * ```
 * GoToIfEq VAR_HAS_SEEN_UNDERGROUND_ROARK_INTRO, 0, Underground_PutRoarkNextToPlayer
 * End
 * ```
 */
internal object Underground_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Underground_OnResume")
}

/**
 * Not ported yet. Decomp `Underground_TrapsVendor_Unused`:
 * ```
 * UndergroundNPCMessage UndergroundNPCs_Text_IllTradeYouSomething
 * GoTo Underground_TrapsVendorShopMenu_Unused
 * End
 * ```
 */
internal object Underground_TrapsVendor_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Underground_TrapsVendor_Unused")
}

/**
 * Not ported yet. Decomp `Underground_GoodsVendor_Unused`:
 * ```
 * UndergroundNPCMessage UndergroundNPCs_Text_IllTradeYouSomething
 * GoTo Underground_GoodsVendorShopMenu_Unused
 * End
 * ```
 */
internal object Underground_GoodsVendor_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Underground_GoodsVendor_Unused")
}

/**
 * Not ported yet. Decomp `Underground_TreasuresVendor_Unused`:
 * ```
 * UndergroundNPCMessage UndergroundNPCs_Text_IllTradeSpheresForTreasures
 * GoTo Underground_TreasuresVendorShopMenu_Unused
 * End
 * ```
 */
internal object Underground_TreasuresVendor_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Underground_TreasuresVendor_Unused")
}

/**
 * Not ported yet. Decomp `Underground_OnFrame_RoarkIntro`:
 * ```
 * ApplyMovement LOCALID_ROARK, Underground_Movement_RoarkNoticePlayer
 * WaitMovement
 * SetCommPlayerDir DIR_EAST
 * UndergroundNPCMessage UndergroundNPCs_Text_RoarkIntro
 * WaitABPress
 * CloseUndergroundNPCMessage
 * ApplyMovement LOCALID_ROARK, Underground_Movement_RoarkFaceForward
 * WaitMovement
 * PlaySE SEQ_SE_DP_PYUU2_sseq
 * ApplyMovement LOCALID_ROARK, Underground_Movement_RoarkExitUnderground
 * WaitMovement
 * RemoveObject LOCALID_ROARK
 * SetVar VAR_HAS_SEEN_UNDERGROUND_ROARK_INTRO, 1
 * SetFlag FLAG_HAS_SEEN_UNDERGROUND_ROARK_INTRO
 * End
 * ```
 */
internal object Underground_OnFrame_RoarkIntro : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Underground_OnFrame_RoarkIntro")
}

/** Script ids on `MAP_HEADER_UNDERGROUND`, keyed `region:bank:map:id`. */
internal val UndergroundScripts: Map<String, Script> =
    mapOf(
        "3:0:2:1" to Underground_OnTransition,
        "3:0:2:2" to Underground_OnResume,
        "3:0:2:3" to Underground_TrapsVendor_Unused,
        "3:0:2:4" to Underground_GoodsVendor_Unused,
        "3:0:2:5" to Underground_TreasuresVendor_Unused,
        "3:0:2:6" to Underground_OnFrame_RoarkIntro,
    )
