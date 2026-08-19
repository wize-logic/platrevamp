package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route218
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route218_ArrowSignpostCanalaveCity`:
 * ```
 * ShowArrowSign Route218_Text_SignCanalaveCity
 * End
 * ```
 */
internal object Route218_ArrowSignpostCanalaveCity : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route218_ArrowSignpostCanalaveCity")
}

/**
 * Not ported yet. Decomp `Route218_ArrowSignpostJubilifeCity`:
 * ```
 * ShowArrowSign Route218_Text_SignJubilifeCity
 * End
 * ```
 */
internal object Route218_ArrowSignpostJubilifeCity : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route218_ArrowSignpostJubilifeCity")
}

internal object Route218_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route218.ClefairyCuterNow)
}

internal object Route218_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route218.PikachuDazzle)
}

/**
 * Not ported yet. Decomp `Route218_ClefairySouth`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * WaitSE SE_CONFIRM_sseq_3
 * PlayCry SPECIES_CLEFAIRY
 * Message Route218_Text_ClefairyCryPippiih
 * WaitCry
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route218_ClefairySouth : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route218_ClefairySouth")
}

/**
 * Not ported yet. Decomp `Route218_ClefairyNorth`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * WaitSE SE_CONFIRM_sseq_3
 * PlayCry SPECIES_CLEFAIRY
 * Message Route218_Text_ClefairyCryPippippiih
 * WaitCry
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route218_ClefairyNorth : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route218_ClefairyNorth")
}

/**
 * Not ported yet. Decomp `Route218_Pikachu`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * WaitSE SE_CONFIRM_sseq_3
 * PlayCry SPECIES_PIKACHU
 * Message Route218_Text_PikachuCry
 * WaitCry
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route218_Pikachu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route218_Pikachu")
}

/** Script ids on `MAP_HEADER_ROUTE_218`, keyed `region:bank:map:id`. */
internal val Route218Scripts: Map<String, Script> =
    mapOf(
        "3:1:132:1" to Route218_ArrowSignpostCanalaveCity,
        "3:1:132:2" to Route218_ArrowSignpostJubilifeCity,
        "3:1:132:3" to Route218_Guitarist,
        "3:1:132:4" to Route218_Fisherman,
        "3:1:132:5" to Route218_ClefairySouth,
        "3:1:132:6" to Route218_ClefairyNorth,
        "3:1:132:7" to Route218_Pikachu,
    )
