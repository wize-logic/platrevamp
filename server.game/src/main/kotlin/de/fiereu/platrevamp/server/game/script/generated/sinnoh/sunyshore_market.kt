package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SunyshoreMarket
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreMarket_EffortRibbonWoman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFirstNonEggInParty VAR_0x8000
 * GetPartyMonRibbon VAR_RESULT, VAR_0x8000, RIBBON_HOENN_EFFORT
 * GoToIfEq VAR_RESULT, TRUE, SunyshoreMarket_PokemonAlreadyHasEffortRibbon
 * BufferPartyMonSpecies 0, VAR_0x8000
 * Message SunyshoreMarket_Text_OhYourPokemon
 * GetPartyMonEVTotal VAR_RESULT, VAR_0x8000
 * GoToIfLt VAR_RESULT, MAX_EVS_ALL_STATS, SunyshoreMarket_NotEnoughEVs
 * Message SunyshoreMarket_Text_ItWorkedStupendouslyHard
 * SetPartyMonRibbon VAR_0x8000, RIBBON_HOENN_EFFORT
 * PlayFanfare SEQ_FANFA1_sseq
 * BufferPlayerName 1
 * Message SunyshoreMarket_Text_PlayerReceivedEffortRibbon
 * WaitFanfare
 * BufferPartyMonSpecies 0, VAR_0x8000
 * Message SunyshoreMarket_Text_PlayerPutEffortRibbonOn
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SunyshoreMarket_EffortRibbonWoman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreMarket_EffortRibbonWoman")
}

internal object SunyshoreMarket_Sailor : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreMarket.BestKnownForSeals)
}

/**
 * Not ported yet. Decomp `SunyshoreMarket_SealShop`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckItem ITEM_SEAL_CASE, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, SunyshoreMarket_NoSealCase
 * Message SunyshoreMarket_Text_ALittleTimeIfYouWill
 * Common_VendorGreeting
 * CloseMessageWithoutErasing
 * Call SunyshoreMarket_OpenSealShopMenu
 * ReleaseAll
 * End
 * ```
 */
internal object SunyshoreMarket_SealShop : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreMarket_SealShop")
}

/**
 * Not ported yet. Decomp `SunyshoreMarket_PokefanM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message SunyshoreMarket_Text_SeeTheSealMerchant
 * GetDayOfWeek VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, DAY_OF_WEEK_SUNDAY, SunyshoreMarket_PokefanM_FirstWeekHalfMessage
 * GoToIfEq VAR_MAP_LOCAL_0x00, DAY_OF_WEEK_MONDAY, SunyshoreMarket_PokefanM_FirstWeekHalfMessage
 * GoToIfEq VAR_MAP_LOCAL_0x00, DAY_OF_WEEK_TUESDAY, SunyshoreMarket_PokefanM_FirstWeekHalfMessage
 * GoToIfEq VAR_MAP_LOCAL_0x00, DAY_OF_WEEK_WEDNESDAY, SunyshoreMarket_PokefanM_FirstWeekHalfMessage
 * GoTo SunyshoreMarket_PokefanM_SecondWeekHalfMessage
 * ```
 */
internal object SunyshoreMarket_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreMarket_PokefanM")
}

/**
 * Not ported yet. Decomp `SunyshoreMarket_Dummy5`:
 * ```
 * End
 * ```
 */
internal object SunyshoreMarket_Dummy5 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreMarket_Dummy5")
}

internal object SunyshoreMarket_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreMarket.HugeFanOfWiFiPlaza)
}

/** Script ids on `MAP_HEADER_SUNYSHORE_MARKET`, keyed `region:bank:map:id`. */
internal val SunyshoreMarketScripts: Map<String, Script> =
    mapOf(
        "3:0:157:1" to SunyshoreMarket_EffortRibbonWoman,
        "3:0:157:2" to SunyshoreMarket_Sailor,
        "3:0:157:3" to SunyshoreMarket_SealShop,
        "3:0:157:4" to SunyshoreMarket_PokefanM,
        "3:0:157:5" to SunyshoreMarket_Dummy5,
        "3:0:157:6" to SunyshoreMarket_BattleGirl,
    )
