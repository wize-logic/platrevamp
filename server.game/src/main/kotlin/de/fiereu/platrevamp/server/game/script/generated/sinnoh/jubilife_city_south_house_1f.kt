package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCitySouthHouse1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCitySouthHouse1F_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthHouse1f.JubilifeCitySouthHouse1F_DeeplyMysteriousCreatures)
}

internal object JubilifeCitySouthHouse1F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthHouse1f.JubilifeCitySouthHouse1F_TalkToEveryoneYouSee)
}

/**
 * Not ported yet. Decomp `JubilifeCitySouthHouse1F_Pachirisu`:
 * ```
 * PokemonCryAndMessage SPECIES_PACHIRISU, JubilifeCitySouthHouse1F_PachirisuCry
 * End
 * ```
 */
internal object JubilifeCitySouthHouse1F_Pachirisu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCitySouthHouse1F_Pachirisu")
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_SOUTH_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val JubilifeCitySouthHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:0:19:1" to JubilifeCitySouthHouse1F_AceTrainerM,
        "3:0:19:2" to JubilifeCitySouthHouse1F_Lass,
        "3:0:19:3" to JubilifeCitySouthHouse1F_Pachirisu,
    )
