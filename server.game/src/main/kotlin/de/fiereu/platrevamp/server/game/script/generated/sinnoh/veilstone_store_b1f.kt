package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneStoreB1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object VeilstoneStoreB1F_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStoreB1f.VeilstoneStoreB1F_Text_BoughtAllRageCandyBars)
}

internal object VeilstoneStoreB1F_Socialite1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStoreB1f.VeilstoneStoreB1F_Text_HopelessAtCookingPoffins)
}

internal object VeilstoneStoreB1F_Socialite2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStoreB1f.VeilstoneStoreB1F_Text_FlavorsAffectCondition)
}

internal object VeilstoneStoreB1F_Attendant1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStoreB1f.VeilstoneStoreB1F_Text_Welcome)
}

internal object VeilstoneStoreB1F_Attendant2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStoreB1f.VeilstoneStoreB1F_Text_WeHaveBerriesOnSale)
}

internal object VeilstoneStoreB1F_RageCandyBarVendor : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneStoreB1f.VeilstoneStoreB1F_Text_AllSoldOut)
}

/**
 * Not ported yet. Decomp `VeilstoneStoreB1F_ProfRowan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfSet FLAG_TALKED_TO_VEILSTONE_STORE_B1F_PROF_ROWAN, VeilstoneStoreB1F_ProfRowanAfterSpokenTo
 * SetFlag FLAG_TALKED_TO_VEILSTONE_STORE_B1F_PROF_ROWAN
 * SetFlag FLAG_HIDE_VEILSTONE_STORE_B1F_PROF_ROWAN
 * Message VeilstoneStoreB1F_Text_RageCandyBarsAreTooPopular
 * FacePlayer
 * BufferPlayerName 0
 * Message VeilstoneStoreB1F_Text_DoesLifeContinueToThrillYou
 * GoTo VeilstoneStoreB1F_ProfRowanClose
 * End
 * ```
 */
internal object VeilstoneStoreB1F_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStoreB1F_ProfRowan")
}

/**
 * Not ported yet. Decomp `VeilstoneStoreB1F_LavaCookieVendor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * ShowMoney 20, 2
 * Message VeilstoneStoreB1F_Text_WouldYouLikeSomeLavaCookies
 * InitLocalTextMenu 31, 11, 0, VAR_RESULT
 * SetMenuXOriginToRight
 * AddMenuEntryImm VeilstoneStoreB1F_Text_MenuEntry_One, 0
 * AddMenuEntryImm VeilstoneStoreB1F_Text_MenuEntry_Ten, 1
 * AddMenuEntryImm VeilstoneStoreB1F_Text_MenuEntry_LavaCookiesNoThanks, 2
 * ShowMenu
 * SetVar VAR_0x8008, VAR_RESULT
 * GoToIfEq VAR_0x8008, 0, VeilstoneStoreB1F_LavaCookieVendorBuyOne
 * GoToIfEq VAR_0x8008, 1, VeilstoneStoreB1F_LavaCookieVendorBuyTen
 * GoTo VeilstoneStoreB1F_LavaCookieVendorComeAgain
 * End
 * ```
 */
internal object VeilstoneStoreB1F_LavaCookieVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStoreB1F_LavaCookieVendor")
}

/**
 * Not ported yet. Decomp `VeilstoneStoreB1F_PoffinVendor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * ShowMoney 20, 2
 * Message VeilstoneStoreB1F_Text_ISellPoffins
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, VeilstoneStoreB1F_PoffinVendorBuyPoffins
 * GoToIfEq VAR_RESULT, MENU_NO, VeilstoneStoreB1F_PoffinVendorPleaseComeAgain
 * End
 * ```
 */
internal object VeilstoneStoreB1F_PoffinVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStoreB1F_PoffinVendor")
}

/**
 * Not ported yet. Decomp `VeilstoneStoreB1F_Dummy10`:
 * ```
 * End
 * ```
 */
internal object VeilstoneStoreB1F_Dummy10 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStoreB1F_Dummy10")
}

/**
 * Not ported yet. Decomp `VeilstoneStoreB1F_BerryVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_VEILSTONE_B1F
 * End
 * ```
 */
internal object VeilstoneStoreB1F_BerryVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStoreB1F_BerryVendor")
}

internal object VeilstoneStoreB1F_Directory : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneStoreB1f.VeilstoneStoreB1F_Text_Directory)
}

/** Script ids on `MAP_HEADER_VEILSTONE_STORE_B1F`, keyed `region:bank:map:id`. */
internal val VeilstoneStoreB1fScripts: Map<String, Script> =
    mapOf(
        "3:2:54:1" to VeilstoneStoreB1F_Gentleman,
        "3:2:54:2" to VeilstoneStoreB1F_Socialite1,
        "3:2:54:3" to VeilstoneStoreB1F_Socialite2,
        "3:2:54:4" to VeilstoneStoreB1F_Attendant1,
        "3:2:54:5" to VeilstoneStoreB1F_Attendant2,
        "3:2:54:6" to VeilstoneStoreB1F_RageCandyBarVendor,
        "3:2:54:7" to VeilstoneStoreB1F_ProfRowan,
        "3:2:54:8" to VeilstoneStoreB1F_LavaCookieVendor,
        "3:2:54:9" to VeilstoneStoreB1F_PoffinVendor,
        "3:2:54:10" to VeilstoneStoreB1F_Dummy10,
        "3:2:54:11" to VeilstoneStoreB1F_BerryVendor,
        "3:2:54:12" to VeilstoneStoreB1F_Directory,
    )
