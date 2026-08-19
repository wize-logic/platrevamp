package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GrandLakeRoute213NortheastHouse_RichBoy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckPoketchAppRegistered POKETCH_APPID_COINTOSS, VAR_RESULT
 * GoToIfNe VAR_RESULT, FALSE, GrandLakeRoute213NortheastHouse_CoinTossForDecisions
 * Message GrandLakeRoute213NortheastHouse_Text_ReservationsWereFull
 * SetVar VAR_0x8004, POKETCH_APPID_COINTOSS
 * Common_GivePoketchApp
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object GrandLakeRoute213NortheastHouse_RichBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port GrandLakeRoute213NortheastHouse_RichBoy")
}

/**
 * Not ported yet. Decomp `GrandLakeRoute213NortheastHouse_Lady`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckPoketchAppRegistered POKETCH_APPID_COINTOSS, VAR_RESULT
 * GoToIfNe VAR_RESULT, FALSE, GrandLakeRoute213NortheastHouse_WantedJustUsTwo
 * GoTo GrandLakeRoute213NortheastHouse_HereBecauseCoinToss
 * ```
 */
internal object GrandLakeRoute213NortheastHouse_Lady : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GrandLakeRoute213NortheastHouse_Lady")
}

/** Script ids on `MAP_HEADER_GRAND_LAKE_ROUTE_213_NORTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val GrandLakeRoute213NortheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:123:1" to GrandLakeRoute213NortheastHouse_RichBoy,
        "3:1:123:2" to GrandLakeRoute213NortheastHouse_Lady,
    )
