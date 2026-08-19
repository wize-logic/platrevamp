package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonMansionMaidsRoom
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonMansionMaidsRoom_MaidMiddle`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_POKEMON_MANSION_MAIDS_ROOM_SOOTHE_BELL, PokemonMansionMaidsRoom_TrainerThatPokemonLove
 * Message PokemonMansionMaidsRoom_Text_PutThisOnPokemon
 * SetVar VAR_0x8004, ITEM_SOOTHE_BELL
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, PokemonMansionMaidsRoom_BagIsFull
 * SetFlag FLAG_RECEIVED_POKEMON_MANSION_MAIDS_ROOM_SOOTHE_BELL
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object PokemonMansionMaidsRoom_MaidMiddle : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansionMaidsRoom_MaidMiddle")
}

internal object PokemonMansionMaidsRoom_MaidEast : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PokemonMansionMaidsRoom.ImNotLoafing)
}

/**
 * Not ported yet. Decomp `PokemonMansionMaidsRoom_Bed`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message PokemonMansionMaidsRoom_Text_WantToRest
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, PokemonMansionMaidsRoom_Rest
 * GoTo PokemonMansionMaidsRoom_BedEnd
 * End
 * ```
 */
internal object PokemonMansionMaidsRoom_Bed : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansionMaidsRoom_Bed")
}

/** Script ids on `MAP_HEADER_POKEMON_MANSION_MAIDS_ROOM`, keyed `region:bank:map:id`. */
internal val PokemonMansionMaidsRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:113:1" to PokemonMansionMaidsRoom_MaidMiddle,
        "3:1:113:2" to PokemonMansionMaidsRoom_MaidEast,
        "3:1:113:3" to PokemonMansionMaidsRoom_Bed,
    )
