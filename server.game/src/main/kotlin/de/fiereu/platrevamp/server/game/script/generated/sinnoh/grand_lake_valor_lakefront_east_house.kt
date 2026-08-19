package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GrandLakeValorLakefrontEastHouse_Beauty`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_GRAND_LAKE_VALOR_LAKEFRONT_EAST_HOUSE_WHITE_FLUTE, GrandLakeValorLakefrontEastHouse_BlowToAttractPokemon
 * Message GrandLakeValorLakefrontEastHouse_Text_ThanksForHelping
 * SetVar VAR_0x8004, ITEM_WHITE_FLUTE
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, GrandLakeValorLakefrontEastHouse_BagIsFull
 * SetFlag FLAG_RECEIVED_GRAND_LAKE_VALOR_LAKEFRONT_EAST_HOUSE_WHITE_FLUTE
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object GrandLakeValorLakefrontEastHouse_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port GrandLakeValorLakefrontEastHouse_Beauty")
}

/** Script ids on `MAP_HEADER_GRAND_LAKE_VALOR_LAKEFRONT_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val GrandLakeValorLakefrontEastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:82:1" to GrandLakeValorLakefrontEastHouse_Beauty,
    )
