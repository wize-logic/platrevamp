package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FootstepHouse_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_DOCTOR_FOOTSTEPS_HOUSE
 * End
 * ```
 */
internal object FootstepHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FootstepHouse_OnTransition")
}

/**
 * Not ported yet. Decomp `FootstepHouse_DrFootstep`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFirstNonEggInParty LOCAL_VAR_PARTY_SLOT
 * BufferPartyMonSpecies 0, LOCAL_VAR_PARTY_SLOT
 * BufferPlayerName 1
 * BufferPartyMonNickname 2, LOCAL_VAR_PARTY_SLOT
 * GetPartyMonFootprintType LOCAL_VAR_HAS_PRINT, LOCAL_VAR_FOOTPRINT_TYPE, LOCAL_VAR_PARTY_SLOT
 * GoToIfSet FLAG_TALKED_TO_DR_FOOTSTEP, FootstepHouse_CheckFeelingsAgain
 * SetFlag FLAG_TALKED_TO_DR_FOOTSTEP
 * Message FootstepHouse_Text_PokemonEasyToRead
 * CloseMessage
 * GoTo FootstepHouse_FadeScreen
 * ```
 */
internal object FootstepHouse_DrFootstep : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FootstepHouse_DrFootstep")
}

/** Script ids on `MAP_HEADER_FOOTSTEP_HOUSE`, keyed `region:bank:map:id`. */
internal val FootstepHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:119:1" to FootstepHouse_OnTransition,
        "3:1:119:2" to FootstepHouse_DrFootstep,
    )
