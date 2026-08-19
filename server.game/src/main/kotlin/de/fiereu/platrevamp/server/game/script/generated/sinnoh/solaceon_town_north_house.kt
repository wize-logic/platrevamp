package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SolaceonTownNorthHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SolaceonTownNorthHouse_OldWoman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SolaceonTownNorthHouse.EggsFoundAtDayCare)
}

internal object SolaceonTownNorthHouse_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SolaceonTownNorthHouse.NotProvenPokemonLayEggs)
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN_NORTH_HOUSE`, keyed `region:bank:map:id`. */
internal val SolaceonTownNorthHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:184:1" to SolaceonTownNorthHouse_OldWoman,
        "3:1:184:2" to SolaceonTownNorthHouse_Lass,
    )
