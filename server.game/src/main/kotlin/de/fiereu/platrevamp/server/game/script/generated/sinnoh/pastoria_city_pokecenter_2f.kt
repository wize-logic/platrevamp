package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityPokecenter2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PastoriaCityPokecenter2F_Artist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityPokecenter2f.PastoriaCityPokecenter2F_Text_PleasureFromDrawing)
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val PastoriaCityPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:124:1" to PastoriaCityPokecenter2F_Artist,
    )
