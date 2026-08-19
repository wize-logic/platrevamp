package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonMansionOffice
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonMansionOffice_OnTransition`:
 * ```
 * GetHour VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, 0, PokemonMansionOffice_SetBlockStatue
 * GoToIfEq VAR_MAP_LOCAL_0x00, 1, PokemonMansionOffice_SetBlockStatue
 * GoToIfLe VAR_MAP_LOCAL_0x00, 5, PokemonMansionOffice_SetDontBlockStatue
 * GoTo PokemonMansionOffice_SetBlockStatue
 * ```
 */
internal object PokemonMansionOffice_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansionOffice_OnTransition")
}

/**
 * Not ported yet. Decomp `PokemonMansionOffice_MrBacklot`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_ADDED_TROPHY_GARDEN_MON, PokemonMansionOffice_ThereAreCutePokemon
 * GoToIfEq VAR_MAP_LOCAL_0x0B, 1, PokemonMansionOffice_ThereAreCutePokemon
 * GetNationalDexEnabled VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, PokemonMansionOffice_YouAreEnviousYes
 * GoTo PokemonMansionOffice_WelcomeToMansion
 * ```
 */
internal object PokemonMansionOffice_MrBacklot : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansionOffice_MrBacklot")
}

/**
 * Not ported yet. Decomp `PokemonMansionOffice_OldMan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetNationalDexEnabled VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, PokemonMansionOffice_OldManNationalDexEnabled
 * GoTo PokemonMansionOffice_OldManMessage
 * ```
 */
internal object PokemonMansionOffice_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansionOffice_OldMan")
}

/**
 * Not ported yet. Decomp `PokemonMansionOffice_Policeman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message PokemonMansionOffice_Text_LookDontTouchStatue
 * WaitButton
 * CloseMessage
 * ApplyMovement LOCALID_POLICEMAN, PokemonMansionOffice_Movement_PolicemanFaceSouth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object PokemonMansionOffice_Policeman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansionOffice_Policeman")
}

/**
 * Not ported yet. Decomp `PokemonMansionOffice_CoordEvent_BlockStatue`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_POLICEMAN, PokemonMansionOffice_Movement_PolicemanFaceWest
 * WaitMovement
 * Message PokemonMansionOffice_Text_SorryDontTouchStatue
 * CloseMessage
 * ApplyMovement LOCALID_PLAYER, PokemonMansionOffice_Movement_PlayerWalkBackFromStatue
 * ApplyMovement LOCALID_POLICEMAN, PokemonMansionOffice_Movement_PolicemanFaceSouth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object PokemonMansionOffice_CoordEvent_BlockStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PokemonMansionOffice_CoordEvent_BlockStatue")
}

internal object PokemonMansionOffice_Statue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(PokemonMansionOffice.ExpensivePokemonStatue)
}

/**
 * Not ported yet. Decomp `PokemonMansionOffice_Book`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message PokemonMansionOffice_Text_WouldYouReadBook
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, PokemonMansionOffice_ReadBook
 * GoToIfEq VAR_RESULT, MENU_NO, PokemonMansionOffice_PutBookBack
 * End
 * ```
 */
internal object PokemonMansionOffice_Book : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonMansionOffice_Book")
}

/** Script ids on `MAP_HEADER_POKEMON_MANSION_OFFICE`, keyed `region:bank:map:id`. */
internal val PokemonMansionOfficeScripts: Map<String, Script> =
    mapOf(
        "3:1:114:1" to PokemonMansionOffice_OnTransition,
        "3:1:114:2" to PokemonMansionOffice_MrBacklot,
        "3:1:114:3" to PokemonMansionOffice_OldMan,
        "3:1:114:4" to PokemonMansionOffice_Policeman,
        "3:1:114:5" to PokemonMansionOffice_CoordEvent_BlockStatue,
        "3:1:114:6" to PokemonMansionOffice_Statue,
        "3:1:114:7" to PokemonMansionOffice_Book,
    )
