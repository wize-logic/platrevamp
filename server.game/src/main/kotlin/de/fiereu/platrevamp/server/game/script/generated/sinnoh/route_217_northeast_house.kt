package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route217NortheastHouse_PokemonBreederF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ROUTE_217_NORTHEAST_HOUSE_SPELL_TAG, Route217NortheastHouse_ExplainSpellTag
 * Message Route217NortheastHouse_Text_PersonRareSight
 * SetVar VAR_0x8004, ITEM_SPELL_TAG
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route217NortheastHouse_BagIsFull
 * SetFlag FLAG_RECEIVED_ROUTE_217_NORTHEAST_HOUSE_SPELL_TAG
 * SetFlag FLAG_HIDE_ROUTE_217_NORTHEAST_HOUSE_POKEMON_BREEDER_F
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route217NortheastHouse_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route217NortheastHouse_PokemonBreederF")
}

/** Script ids on `MAP_HEADER_ROUTE_217_NORTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val Route217NortheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:131:1" to Route217NortheastHouse_PokemonBreederF,
    )
