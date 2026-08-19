package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PoketchCo2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PoketchCo2F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PoketchCo2f.PoketchCo2F_Text_WellThinkLikeATrainer)
}

internal object PoketchCo2F_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PoketchCo2f.PoketchCo2F_Text_PoketchForShort)
}

/**
 * Not ported yet. Decomp `PoketchCo2F_Clefairy`:
 * ```
 * PokemonCryAndMessage SPECIES_CLEFAIRY, PoketchCo2F_Text_ClefairyCry
 * End
 * ```
 */
internal object PoketchCo2F_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PoketchCo2F_Clefairy")
}

/**
 * Not ported yet. Decomp `PoketchCo2F_Pachirisu`:
 * ```
 * PokemonCryAndMessage SPECIES_PACHIRISU, PoketchCo2F_Text_PachirisuCry
 * End
 * ```
 */
internal object PoketchCo2F_Pachirisu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PoketchCo2F_Pachirisu")
}

/** Script ids on `MAP_HEADER_POKETCH_CO_2F`, keyed `region:bank:map:id`. */
internal val PoketchCo2fScripts: Map<String, Script> =
    mapOf(
        "3:0:9:1" to PoketchCo2F_PokefanM,
        "3:0:9:2" to PoketchCo2F_OldMan,
        "3:0:9:3" to PoketchCo2F_Clefairy,
        "3:0:9:4" to PoketchCo2F_Pachirisu,
    )
