package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCityPrizeExchange
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneCityPrizeExchange_Receptionist`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x01, 19
 * Message VeilstoneCityPrizeExchange_Text_ExchangeCoinsForPrizes
 * ShowCoins 21, 1
 * SetVar VAR_0x8005, 0
 * SetVar VAR_0x8006, 0
 * GoTo VeilstoneCityPrizeExchange_TryBuyPrize
 * End
 * ```
 */
internal object VeilstoneCityPrizeExchange_Receptionist : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port VeilstoneCityPrizeExchange_Receptionist")
}

/**
 * Not ported yet. Decomp `VeilstoneCityPrizeExchange_Guitarist`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_TALKED_TO_VEILSTONE_CITY_PRIZE_EXCHANGE_GUITARIST, VeilstoneCityPrizeExchange_AskTellHiddenPowerType
 * SetFlag FLAG_TALKED_TO_VEILSTONE_CITY_PRIZE_EXCHANGE_GUITARIST
 * Message VeilstoneCityPrizeExchange_Text_ICanTellHiddenPowerTypes
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, VeilstoneCityPrizeExchange_IfYouWantAskMe
 * GoTo VeilstoneCityPrizeExchange_TryTellHiddenPowerType
 * End
 * ```
 */
internal object VeilstoneCityPrizeExchange_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCityPrizeExchange_Guitarist")
}

internal object VeilstoneCityPrizeExchange_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCityPrizeExchange.IHaveNoCoins)
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_PRIZE_EXCHANGE`, keyed `region:bank:map:id`. */
internal val VeilstoneCityPrizeExchangeScripts: Map<String, Script> =
    mapOf(
        "3:0:144:1" to VeilstoneCityPrizeExchange_Receptionist,
        "3:0:144:2" to VeilstoneCityPrizeExchange_Guitarist,
        "3:0:144:3" to VeilstoneCityPrizeExchange_OldMan,
    )
