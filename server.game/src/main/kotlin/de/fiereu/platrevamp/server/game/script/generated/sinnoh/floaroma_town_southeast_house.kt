package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FloaromaTownSoutheastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object FloaromaTownSoutheastHouse_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FloaromaTownSoutheastHouse.SomePokemonAppearOnlyByHoney)
}

internal object FloaromaTownSoutheastHouse_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FloaromaTownSoutheastHouse.PokemonHaveAcuteSmell)
}

/** Script ids on `MAP_HEADER_FLOAROMA_TOWN_SOUTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val FloaromaTownSoutheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:175:1" to FloaromaTownSoutheastHouse_PokefanM,
        "3:1:175:2" to FloaromaTownSoutheastHouse_PokefanF,
    )
