package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VerityCavern_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_VERITY_CAVERN
 * End
 * ```
 */
internal object VerityCavern_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VerityCavern_OnTransition")
}

/**
 * Not ported yet. Decomp `VerityCavern_Mesprit`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * DrawPokemonPreview SPECIES_MESPRIT, GENDER_MALE
 * WaitABPress
 * RemovePokemonPreview
 * PlayCry SPECIES_MESPRIT
 * Message VerityCavern_Text_MespritCry
 * CloseMessage
 * SetFlag FLAG_HIDE_VERITY_CAVERN_MESPRIT
 * RemoveObject LOCALID_MESPRIT
 * WaitTime 8, VAR_RESULT
 * ClearFlag FLAG_HIDE_VERITY_CAVERN_MESPRIT
 * AddObject LOCALID_MESPRIT
 * WaitTime 8, VAR_RESULT
 * SetFlag FLAG_HIDE_VERITY_CAVERN_MESPRIT
 * RemoveObject LOCALID_MESPRIT
 * WaitTime 8, VAR_RESULT
 * ClearFlag FLAG_HIDE_VERITY_CAVERN_MESPRIT
 * AddObject LOCALID_MESPRIT
 * WaitTime 8, VAR_RESULT
 * SetFlag FLAG_HIDE_VERITY_CAVERN_MESPRIT
 * RemoveObject LOCALID_MESPRIT
 * WaitTime 8, VAR_RESULT
 * ClearFlag FLAG_HIDE_VERITY_CAVERN_MESPRIT
 * AddObject LOCALID_MESPRIT
 * WaitTime 8, VAR_RESULT
 * SetFlag FLAG_HIDE_VERITY_CAVERN_MESPRIT
 * RemoveObject LOCALID_MESPRIT
 * ActivateRoamingPokemon ROAMING_SLOT_MESPRIT
 * Message VerityCavern_Text_MespritFlewOff
 * CloseMessage
 * GoToIfEq VAR_ROAMING_MESPRIT_STATE, ROAMER_STATE_RESET, VerityCavern_ResetRoamingMespritState
 * WaitTime 30, VAR_RESULT
 * GetPlayerDir VAR_RESULT
 * GoToIfEq VAR_RESULT, DIR_NORTH, VerityCavern_EnterProfRowanNorth
 * GoToIfEq VAR_RESULT, DIR_SOUTH, VerityCavern_EnterProfRowanSouth
 * GoToIfEq VAR_RESULT, DIR_WEST, VerityCavern_EnterProfRowanWest
 * GoToIfEq VAR_RESULT, DIR_EAST, VerityCavern_EnterProfRowanEast
 * End
 * ```
 */
internal object VerityCavern_Mesprit : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VerityCavern_Mesprit")
}

/** Script ids on `MAP_HEADER_VERITY_CAVERN`, keyed `region:bank:map:id`. */
internal val VerityCavernScripts: Map<String, Script> =
    mapOf(
        "3:1:57:1" to VerityCavern_OnTransition,
        "3:1:57:2" to VerityCavern_Mesprit,
    )
