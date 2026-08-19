package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCitySoutheastHouse2F_AceTrainerF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_HEARTHOME_CITY_SOUTHEAST_HOUSE_2F_SHELL_BELL, HearthomeCitySoutheastHouse2F_ExplainShellBell
 * BufferItemName 0, ITEM_SHELL_BELL
 * Message HearthomeCitySoutheastHouse2F_Text_SomethingForYourPokemon
 * SetVar VAR_0x8004, ITEM_SHELL_BELL
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, HearthomeCitySoutheastHouse2F_BagIsFull
 * SetFlag FLAG_RECEIVED_HEARTHOME_CITY_SOUTHEAST_HOUSE_2F_SHELL_BELL
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCitySoutheastHouse2F_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCitySoutheastHouse2F_AceTrainerF")
}

/**
 * Not ported yet. Decomp `HearthomeCitySoutheastHouse2F_Clefairy`:
 * ```
 * PokemonCryAndMessage SPECIES_CLEFAIRY, HearthomeCitySoutheastHouse2F_Text_ClefairyCryPippi
 * End
 * ```
 */
internal object HearthomeCitySoutheastHouse2F_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCitySoutheastHouse2F_Clefairy")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_SOUTHEAST_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val HearthomeCitySoutheastHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:0:104:1" to HearthomeCitySoutheastHouse2F_AceTrainerF,
        "3:0:104:2" to HearthomeCitySoutheastHouse2F_Clefairy,
    )
