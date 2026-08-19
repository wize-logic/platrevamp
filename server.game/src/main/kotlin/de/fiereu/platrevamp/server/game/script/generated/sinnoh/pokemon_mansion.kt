package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonMansion
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonMansion_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_POKEMON_MANSION
 * SetFlag FLAG_HIDE_POKEMON_MANSION_FIVE_MAID_KNOCKOUT_MAID
 * SetFlag FLAG_HIDE_POKEMON_MANSION_FIVE_MAID_KNOCKOUT_BOSS
 * GoToIfUnset FLAG_DAILY_SET_FIVE_MAID_KNOCKOUT_TURN_TARGET, PokemonMansion_InitFiveMaidKnockoutChallenge
 * End
 * ```
 */
internal object PokemonMansion_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansion_OnTransition")
}

/**
 * Not ported yet. Decomp `PokemonMansion_MaidOffice`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message PokemonMansion_Text_MrBacklotOffice
 * WaitButton
 * CloseMessage
 * ApplyMovement LOCALID_MAID_OFFICE, PokemonMansion_Movement_MaidOfficeFaceSouth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object PokemonMansion_MaidOffice : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansion_MaidOffice")
}

/**
 * Not ported yet. Decomp `PokemonMansion_MaidTrophyGarden`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message PokemonMansion_Text_ThisWayTrophyGarden
 * WaitButton
 * CloseMessage
 * ApplyMovement LOCALID_MAID_TROPHY_GARDEN, PokemonMansion_Movement_MaidTrophyGardenFaceSouth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object PokemonMansion_MaidTrophyGarden : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansion_MaidTrophyGarden")
}

/**
 * Not ported yet. Decomp `PokemonMansion_MaidWest`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfDefeated TRAINER_RICH_BOY_LIAM, PokemonMansion_VisitAgainTomorrow
 * GoToIfDefeated TRAINER_LADY_CELESTE, PokemonMansion_VisitAgainTomorrow
 * GetPlayerDir VAR_RESULT
 * GoToIfEq VAR_RESULT, DIR_NORTH, PokemonMansion_GetInPositionNorth
 * GoToIfEq VAR_RESULT, DIR_SOUTH, PokemonMansion_GetInPositionSouth
 * GoTo PokemonMansion_FiveMaidKnockoutChallenge
 * End
 * ```
 */
internal object PokemonMansion_MaidWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansion_MaidWest")
}

/**
 * Not ported yet. Decomp `PokemonMansion_MaidFarEast`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message PokemonMansion_Text_StrictlyOffLimits
 * WaitButton
 * CloseMessage
 * ApplyMovement LOCALID_MAID_FAR_EAST, PokemonMansion_Movement_MaidFarEastFaceWest
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object PokemonMansion_MaidFarEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansion_MaidFarEast")
}

internal object PokemonMansion_MaidEast : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PokemonMansion.BookTugsAttention)
}

/** Script ids on `MAP_HEADER_POKEMON_MANSION`, keyed `region:bank:map:id`. */
internal val PokemonMansionScripts: Map<String, Script> =
    mapOf(
        "3:1:112:1" to PokemonMansion_OnTransition,
        "3:1:112:2" to PokemonMansion_MaidOffice,
        "3:1:112:3" to PokemonMansion_MaidTrophyGarden,
        "3:1:112:4" to PokemonMansion_MaidWest,
        "3:1:112:5" to PokemonMansion_MaidFarEast,
        "3:1:112:6" to PokemonMansion_MaidEast,
    )
