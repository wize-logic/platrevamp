package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityPokemonFanClub_Gentleman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_HEARTHOME_CITY_POKEMON_FAN_CLUB_POFFIN_CASE, HearthomeCityPokemonFanClub_WeAreNumberOneFanClub
 * Message HearthomeCityPokemonFanClub_Text_IAmTheChairman
 * SetVar VAR_0x8004, ITEM_POFFIN_CASE
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, HearthomeCityPokemonFanClub_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_HEARTHOME_CITY_POKEMON_FAN_CLUB_POFFIN_CASE
 * Message HearthomeCityPokemonFanClub_Text_FillItWithPoffins
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityPokemonFanClub_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityPokemonFanClub_Gentleman")
}

/**
 * Not ported yet. Decomp `HearthomeCityPokemonFanClub_Beauty`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFirstNonEggInParty VAR_0x8000
 * BufferPartyMonNickname 0, VAR_0x8000
 * Message HearthomeCityPokemonFanClub_Text_OhYourPokemon
 * GetPartyMonFriendship VAR_RESULT, VAR_0x8000
 * GoToIfGe VAR_RESULT, 255, HearthomeCityPokemonFanClub_Friendship255
 * GoToIfGe VAR_RESULT, 200, HearthomeCityPokemonFanClub_Friendship200To254
 * GoToIfGe VAR_RESULT, 150, HearthomeCityPokemonFanClub_Friendship150To199
 * GoToIfGe VAR_RESULT, 100, HearthomeCityPokemonFanClub_Friendship100To149
 * GoToIfGe VAR_RESULT, 50, HearthomeCityPokemonFanClub_Friendship50To99
 * GoToIfGe VAR_RESULT, 1, HearthomeCityPokemonFanClub_Friendship1To49
 * GoTo HearthomeCityPokemonFanClub_Friendship0
 * End
 * ```
 */
internal object HearthomeCityPokemonFanClub_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityPokemonFanClub_Beauty")
}

/**
 * Not ported yet. Decomp `HearthomeCityPokemonFanClub_Psyduck`:
 * ```
 * PokemonCryAndMessage SPECIES_PSYDUCK, HearthomeCityPokemonFanClub_Text_PsyduckCryGuaGwah
 * End
 * ```
 */
internal object HearthomeCityPokemonFanClub_Psyduck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityPokemonFanClub_Psyduck")
}

/**
 * Not ported yet. Decomp `HearthomeCityPokemonFanClub_Buneary`:
 * ```
 * PokemonCryAndMessage SPECIES_BUNEARY, HearthomeCityPokemonFanClub_Text_BunearyCryKukuuh
 * End
 * ```
 */
internal object HearthomeCityPokemonFanClub_Buneary : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityPokemonFanClub_Buneary")
}

/**
 * Not ported yet. Decomp `HearthomeCityPokemonFanClub_Clefairy`:
 * ```
 * PokemonCryAndMessage SPECIES_CLEFAIRY, HearthomeCityPokemonFanClub_Text_ClefairyCryPipPiiih
 * End
 * ```
 */
internal object HearthomeCityPokemonFanClub_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityPokemonFanClub_Clefairy")
}

/**
 * Not ported yet. Decomp `HearthomeCityPokemonFanClub_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_YOUR_POKEMON_CORNER, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, HearthomeCityPokemonFanClub_HideReporter
 * ClearFlag FLAG_HIDE_HEARTHOME_CITY_POKEMON_FAN_CLUB_REPORTER
 * End
 * ```
 */
internal object HearthomeCityPokemonFanClub_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityPokemonFanClub_OnTransition")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_POKEMON_FAN_CLUB`, keyed `region:bank:map:id`. */
internal val HearthomeCityPokemonFanClubScripts: Map<String, Script> =
    mapOf(
        "3:0:106:1" to HearthomeCityPokemonFanClub_Gentleman,
        "3:0:106:2" to HearthomeCityPokemonFanClub_Beauty,
        "3:0:106:3" to HearthomeCityPokemonFanClub_Psyduck,
        "3:0:106:4" to HearthomeCityPokemonFanClub_Buneary,
        "3:0:106:5" to HearthomeCityPokemonFanClub_Clefairy,
        "3:0:106:6" to HearthomeCityPokemonFanClub_OnTransition,
    )
