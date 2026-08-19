package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.AmitySquare
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `AmitySquare_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_AMITY_SQUARE
 * SetFlag FLAG_HIDE_AMITY_SQUARE_FOLLOWER_MON
 * CalcAmitySquareBerryAndAccessoryManOptionID VAR_AMITY_SQUARE_GIFT_ID
 * GetRandom VAR_MAP_LOCAL_0x02, 5
 * GoToIfEq VAR_MAP_LOCAL_0x02, 0, AmitySquare_SetGiftManPosition0
 * GoToIfEq VAR_MAP_LOCAL_0x02, 1, AmitySquare_SetGiftManPosition1
 * GoToIfEq VAR_MAP_LOCAL_0x02, 2, AmitySquare_SetGiftManPosition2
 * GoToIfEq VAR_MAP_LOCAL_0x02, 3, AmitySquare_SetGiftManPosition3
 * End
 * ```
 */
internal object AmitySquare_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_OnTransition")
}

/**
 * Not ported yet. Decomp `AmitySquare_CoordEvent_WestGate`:
 * ```
 * LockAll
 * SetVar VAR_0x8001, 1
 * ApplyMovement LOCALID_PLAYER, AmitySquare_Movement_PlayerWalkOnSpotWest
 * WaitMovement
 * GoTo AmitySquare_CheckHasNationalDex
 * End
 * ```
 */
internal object AmitySquare_CoordEvent_WestGate : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_CoordEvent_WestGate")
}

/**
 * Not ported yet. Decomp `AmitySquare_CoordEvent_ExitAmitySquare`:
 * ```
 * LockAll
 * FadeScreenOut
 * WaitFadeScreen
 * ClearHasPartner
 * GoTo AmitySquare_RemoveFollower
 * End
 * ```
 */
internal object AmitySquare_CoordEvent_ExitAmitySquare : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_CoordEvent_ExitAmitySquare")
}

/**
 * Not ported yet. Decomp `AmitySquare_CoordEvent_EastGate`:
 * ```
 * LockAll
 * SetVar VAR_0x8001, 2
 * ApplyMovement LOCALID_PLAYER, AmitySquare_Movement_PlayerWalkOnSpotEast
 * WaitMovement
 * GoTo AmitySquare_CheckHasNationalDex
 * End
 * ```
 */
internal object AmitySquare_CoordEvent_EastGate : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_CoordEvent_EastGate")
}

/**
 * Not ported yet. Decomp `AmitySquare_FollowerMon`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPartyMonNickname 0, VAR_FOLLOWER_MON_PARTY_ID
 * GetAmitySquareStepCount VAR_RESULT
 * GoToIfGe VAR_RESULT, 200, AmitySquare_FollowerMon_PickUp
 * GoTo AmitySquare_FollowerMon_Message
 * End
 * ```
 */
internal object AmitySquare_FollowerMon : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_FollowerMon")
}

/**
 * Not ported yet. Decomp `AmitySquare_WestReceptionist`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x0A, 0
 * GoTo AmitySquare_Receptionist
 * End
 * ```
 */
internal object AmitySquare_WestReceptionist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_WestReceptionist")
}

/**
 * Not ported yet. Decomp `AmitySquare_EastReceptionist`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x0A, 1
 * GoTo AmitySquare_Receptionist
 * End
 * ```
 */
internal object AmitySquare_EastReceptionist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_EastReceptionist")
}

internal object AmitySquare_DrifloonMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(AmitySquare.TheseRuinsAreFromALongLongTimeAgo)
}

/**
 * Not ported yet. Decomp `AmitySquare_Drifloon`:
 * ```
 * PokemonCryAndMessage SPECIES_DRIFLOON, AmitySquare_Text_DrifloonFoon
 * End
 * ```
 */
internal object AmitySquare_Drifloon : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Drifloon")
}

internal object AmitySquare_HappinyWoman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(AmitySquare.IComeHereWithMyHappinyEverySingleDay)
}

internal object AmitySquare_Happiny : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(AmitySquare.HappinyAppearsToBeDrowsy)
}

internal object AmitySquare_PikachuMan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(AmitySquare.OohIJustCantBelieveIt)
}

/**
 * Not ported yet. Decomp `AmitySquare_Pikachu`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, AmitySquare_Text_PikachuPikkaPika
 * End
 * ```
 */
internal object AmitySquare_Pikachu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Pikachu")
}

internal object AmitySquare_ClefairyGirl : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(AmitySquare.YouShouldTalkToYourPokemon)
}

/**
 * Not ported yet. Decomp `AmitySquare_Clefairy`:
 * ```
 * PokemonCryAndMessage SPECIES_CLEFAIRY, AmitySquare_Text_ThereIsSomethingShinyInClefairysHands
 * End
 * ```
 */
internal object AmitySquare_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Clefairy")
}

/**
 * Not ported yet. Decomp `AmitySquare_GiftMan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_RECEIVED_AMITY_SQUARE_MAN_GIFT, AmitySquare_GiftMan_ReceivedGift
 * Message AmitySquare_Text_HelloHowDoYouDoILoveThisPark
 * GetAmitySquareBerryOrAccessoryIDFromMan VAR_AMITY_SQUARE_GIFT_ID, LOCAL_VAR_ITEM_OR_ACCESSORY_ID
 * GoToIfAmitySquareManGiftIsNotAccessory VAR_AMITY_SQUARE_GIFT_ID, AmitySquare_GiftMan_ItemGift
 * GoTo AmitySquare_GiftMan_AccessoryGift
 * End
 * ```
 */
internal object AmitySquare_GiftMan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_GiftMan")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp1`:
 * ```
 * SetVar VAR_0x8003, 1
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp1")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp2`:
 * ```
 * SetVar VAR_0x8003, 2
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp2")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp3`:
 * ```
 * SetVar VAR_0x8003, 3
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp3")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp4`:
 * ```
 * SetVar VAR_0x8003, 4
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp4 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp4")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp5`:
 * ```
 * SetVar VAR_0x8003, 5
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp5 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp5")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp6`:
 * ```
 * SetVar VAR_0x8003, 6
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp6 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp6")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp7`:
 * ```
 * SetVar VAR_0x8003, 7
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp7 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp7")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp8`:
 * ```
 * SetVar VAR_0x8003, 8
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp8 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp8")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp9`:
 * ```
 * SetVar VAR_0x8003, 9
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp9 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp9")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp10`:
 * ```
 * SetVar VAR_0x8003, 10
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp10 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp10")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp11`:
 * ```
 * SetVar VAR_0x8003, 11
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp11 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp11")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp12`:
 * ```
 * SetVar VAR_0x8003, 12
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp12 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp12")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp13`:
 * ```
 * SetVar VAR_0x8003, 13
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp13 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp13")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp14`:
 * ```
 * SetVar VAR_0x8003, 14
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp14 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp14")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp15`:
 * ```
 * SetVar VAR_0x8003, 15
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp15 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp15")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp16`:
 * ```
 * SetVar VAR_0x8003, 16
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp16 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp16")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp17`:
 * ```
 * SetVar VAR_0x8003, 17
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp17 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp17")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp18`:
 * ```
 * SetVar VAR_0x8003, 18
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp18 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp18")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp19`:
 * ```
 * SetVar VAR_0x8003, 19
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp19 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp19")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp20`:
 * ```
 * SetVar VAR_0x8003, 20
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp20 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp20")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp21`:
 * ```
 * SetVar VAR_0x8003, 21
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp21 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp21")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp22`:
 * ```
 * SetVar VAR_0x8003, 22
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp22 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp22")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp23`:
 * ```
 * SetVar VAR_0x8003, 23
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp23 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp23")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp24`:
 * ```
 * SetVar VAR_0x8003, 24
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp24 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp24")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp25`:
 * ```
 * SetVar VAR_0x8003, 25
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp25 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp25")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp26`:
 * ```
 * SetVar VAR_0x8003, 26
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp26 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp26")
}

/**
 * Not ported yet. Decomp `AmitySquare_Warp27`:
 * ```
 * SetVar VAR_0x8003, 27
 * GoTo AmitySquare_DoWarp
 * End
 * ```
 */
internal object AmitySquare_Warp27 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Warp27")
}

/**
 * Not ported yet. Decomp `AmitySquare_Dummy45`:
 * ```
 * LockAll
 * SetVar VAR_AMITY_SQUARE_STATE, 0
 * ReleaseAll
 * End
 * ```
 */
internal object AmitySquare_Dummy45 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AmitySquare_Dummy45")
}

/** Script ids on `MAP_HEADER_AMITY_SQUARE`, keyed `region:bank:map:id`. */
internal val AmitySquareScripts: Map<String, Script> =
    mapOf(
        "3:0:253:1" to AmitySquare_OnTransition,
        "3:0:253:2" to AmitySquare_CoordEvent_WestGate,
        "3:0:253:3" to AmitySquare_CoordEvent_ExitAmitySquare,
        "3:0:253:4" to AmitySquare_CoordEvent_EastGate,
        "3:0:253:5" to AmitySquare_CoordEvent_ExitAmitySquare,
        "3:0:253:6" to AmitySquare_FollowerMon,
        "3:0:253:7" to AmitySquare_WestReceptionist,
        "3:0:253:8" to AmitySquare_EastReceptionist,
        "3:0:253:9" to AmitySquare_DrifloonMan,
        "3:0:253:10" to AmitySquare_Drifloon,
        "3:0:253:11" to AmitySquare_HappinyWoman,
        "3:0:253:12" to AmitySquare_Happiny,
        "3:0:253:13" to AmitySquare_PikachuMan,
        "3:0:253:14" to AmitySquare_Pikachu,
        "3:0:253:15" to AmitySquare_ClefairyGirl,
        "3:0:253:16" to AmitySquare_Clefairy,
        "3:0:253:17" to AmitySquare_GiftMan,
        "3:0:253:18" to AmitySquare_Warp1,
        "3:0:253:19" to AmitySquare_Warp2,
        "3:0:253:20" to AmitySquare_Warp3,
        "3:0:253:21" to AmitySquare_Warp4,
        "3:0:253:22" to AmitySquare_Warp5,
        "3:0:253:23" to AmitySquare_Warp6,
        "3:0:253:24" to AmitySquare_Warp7,
        "3:0:253:25" to AmitySquare_Warp8,
        "3:0:253:26" to AmitySquare_Warp9,
        "3:0:253:27" to AmitySquare_Warp10,
        "3:0:253:28" to AmitySquare_Warp11,
        "3:0:253:29" to AmitySquare_Warp12,
        "3:0:253:30" to AmitySquare_Warp13,
        "3:0:253:31" to AmitySquare_Warp14,
        "3:0:253:32" to AmitySquare_Warp15,
        "3:0:253:33" to AmitySquare_Warp16,
        "3:0:253:34" to AmitySquare_Warp17,
        "3:0:253:35" to AmitySquare_Warp18,
        "3:0:253:36" to AmitySquare_Warp19,
        "3:0:253:37" to AmitySquare_Warp20,
        "3:0:253:38" to AmitySquare_Warp21,
        "3:0:253:39" to AmitySquare_Warp22,
        "3:0:253:40" to AmitySquare_Warp23,
        "3:0:253:41" to AmitySquare_Warp24,
        "3:0:253:42" to AmitySquare_Warp25,
        "3:0:253:43" to AmitySquare_Warp26,
        "3:0:253:44" to AmitySquare_Warp27,
        "3:0:253:45" to AmitySquare_Dummy45,
    )
