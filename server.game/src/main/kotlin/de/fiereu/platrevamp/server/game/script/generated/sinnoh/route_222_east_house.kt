package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route222EastHouse_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_POKEMON_SIZE_JUDGE
 * End
 * ```
 */
internal object Route222EastHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222EastHouse_OnTransition")
}

/**
 * Not ported yet. Decomp `Route222EastHouse_Fisherman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckPartyHasSpecies VAR_RESULT, SPECIES_REMORAID
 * GoToIfEq VAR_RESULT, FALSE, Route222EastHouse_NoRemoraid
 * Message Route222EastHouse_Text_DreamtLargeRemoraidWasNoDream
 * CloseMessage
 * FadeScreenOut
 * WaitFadeScreen
 * SelectMoveTutorPokemon
 * GetSelectedPartySlot VAR_0x8002
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * GoToIfEq VAR_0x8002, PARTY_SLOT_NONE, Route222EastHouse_ShowNoPokemon
 * GetPartyMonSpecies VAR_0x8002, VAR_0x8001
 * GoToIfNe VAR_0x8001, SPECIES_REMORAID, Route222EastHouse_ShowedOtherSpecies
 * CalcSizeContestResult VAR_RESULT, VAR_0x8002
 * GoToIfEq VAR_RESULT, SIZE_CONTEST_SMALLER, Route222EastHouse_SmallerThanRecord
 * GoToIfEq VAR_RESULT, SIZE_CONTEST_SAME_SIZE, Route222EastHouse_TiedRecord
 * BufferPartyPokemonSize 0, 1, VAR_0x8002
 * Message Route222EastHouse_Text_BetterThanInMyDream
 * SetVar VAR_0x8004, ITEM_NET_BALL
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route222EastHouse_BagFull
 * Common_GiveItemQuantity
 * UpdateSizeContestRecord VAR_0x8002
 * Message Route222EastHouse_Text_WillDreamOfBiggerRemoraid
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route222EastHouse_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222EastHouse_Fisherman")
}

/** Script ids on `MAP_HEADER_ROUTE_222_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val Route222EastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:141:1" to Route222EastHouse_OnTransition,
        "3:1:141:2" to Route222EastHouse_Fisherman,
    )
