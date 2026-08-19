package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedJubilifeCitySouthHouse3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCitySouthHouse3F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedJubilifeCitySouthHouse3f.JubilifeCitySouthHouse3F_ItsLikeTheyreMyOwn)
}

/** Script ids on `MAP_HEADER_UNUSED_JUBILIFE_CITY_SOUTH_HOUSE_3F`, keyed `region:bank:map:id`. */
internal val UnusedJubilifeCitySouthHouse3fScripts: Map<String, Script> =
    mapOf(
        "3:0:21:1" to JubilifeCitySouthHouse3F_PokefanM,
    )
