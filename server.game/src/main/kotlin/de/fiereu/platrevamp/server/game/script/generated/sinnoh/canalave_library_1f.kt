package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CanalaveLibrary1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveLibrary1F_Receptionist`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_LAKE_VALOR_EXPLODED, CanalaveLibrary1F_ThatWasntMeScreaming
 * Message CanalaveLibrary1F_Text_PleaseKeepQuiet
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object CanalaveLibrary1F_Receptionist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveLibrary1F_Receptionist")
}

/**
 * Not ported yet. Decomp `CanalaveLibrary1F_Lass`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfSet FLAG_LAKE_VALOR_EXPLODED, CanalaveLibrary1F_ImAllAgitated
 * Message CanalaveLibrary1F_Text_Ellipsis
 * FacePlayer
 * Message CanalaveLibrary1F_Text_DontDisturbMe
 * CloseMessage
 * ApplyMovement LOCALID_LASS, CanalaveLibrary1F_Movement_LassFaceNorth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object CanalaveLibrary1F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveLibrary1F_Lass")
}

internal object CanalaveLibrary1F_Bookshelves : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(CanalaveLibrary1f.CanalaveLibrary1F_Text_BookshelvesAreCrammed)
}

internal object CanalaveLibrary1F_Shelves : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(CanalaveLibrary1f.CanalaveLibrary1F_Text_ShelvesLinedWithBooks)
}

/**
 * Not ported yet. Decomp `CanalaveLibrary1F_Lucian`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message CanalaveLibrary1F_Text_BooksAreWonderful
 * GetRandom VAR_0x8000, 5
 * CallIfEq VAR_0x8000, 0, CanalaveLibrary1F_LettersWrittenLongAgo
 * CallIfEq VAR_0x8000, 1, CanalaveLibrary1F_AnalyticalTomeOnHumankind
 * CallIfEq VAR_0x8000, 2, CanalaveLibrary1F_ObservationsWildPokemon
 * CallIfEq VAR_0x8000, 3, CanalaveLibrary1F_ScieneFictionEssays
 * CallIfEq VAR_0x8000, 4, CanalaveLibrary1F_BookOfPhilosophy
 * GoTo CanalaveLibrary1F_SeeAtPokemonLeague
 * End
 * ```
 */
internal object CanalaveLibrary1F_Lucian : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveLibrary1F_Lucian")
}

/** Script ids on `MAP_HEADER_CANALAVE_LIBRARY_1F`, keyed `region:bank:map:id`. */
internal val CanalaveLibrary1fScripts: Map<String, Script> =
    mapOf(
        "3:0:38:1" to CanalaveLibrary1F_Receptionist,
        "3:0:38:2" to CanalaveLibrary1F_Lass,
        "3:0:38:3" to CanalaveLibrary1F_Bookshelves,
        "3:0:38:4" to CanalaveLibrary1F_Shelves,
        "3:0:38:5" to CanalaveLibrary1F_Lucian,
    )
