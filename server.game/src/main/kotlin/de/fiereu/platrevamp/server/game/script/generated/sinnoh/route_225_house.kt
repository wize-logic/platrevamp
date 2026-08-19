package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route225House_Worker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ROUTE_225_HOUSE_FRESH_WATER, Route225House_WellspringOfLife
 * Message Route225House_Text_LetPokemonDrinkThis
 * SetVar VAR_0x8004, ITEM_FRESH_WATER
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route225House_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_ROUTE_225_HOUSE_FRESH_WATER
 * GoTo Route225House_WellspringOfLife
 * ```
 */
internal object Route225House_Worker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route225House_Worker")
}

/** Script ids on `MAP_HEADER_ROUTE_225_HOUSE`, keyed `region:bank:map:id`. */
internal val Route225HouseScripts: Map<String, Script> =
    mapOf(
        "3:1:242:1" to Route225House_Worker,
    )
