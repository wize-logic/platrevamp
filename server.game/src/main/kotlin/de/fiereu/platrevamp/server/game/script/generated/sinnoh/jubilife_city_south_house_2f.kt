package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCitySouthHouse2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCitySouthHouse2F_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthHouse2f.JubilifeCitySouthHouse2F_EvolveWhenStrongerFromBattling)
}

internal object JubilifeCitySouthHouse2F_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthHouse2f.JubilifeCitySouthHouse2F_EvolutionMakesMoreFascinating)
}

internal object JubilifeCitySouthHouse2F_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthHouse2f.JubilifeCitySouthHouse2F_ConductResearchWithProfOak)
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_SOUTH_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val JubilifeCitySouthHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:0:20:1" to JubilifeCitySouthHouse2F_Youngster,
        "3:0:20:2" to JubilifeCitySouthHouse2F_PokefanF,
        "3:0:20:3" to JubilifeCitySouthHouse2F_PokemonBreederF,
    )
