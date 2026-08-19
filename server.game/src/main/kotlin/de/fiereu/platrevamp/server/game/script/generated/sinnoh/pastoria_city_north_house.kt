package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityNorthHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PastoriaCityNorthHouse_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityNorthHouse.QuickTramTransportation)
}

/**
 * Not ported yet. Decomp `PastoriaCityNorthHouse_Psyduck`:
 * ```
 * PokemonCryAndMessage SPECIES_PSYDUCK, PastoriaCityNorthHouse_Text_PsyduckCry
 * End
 * ```
 */
internal object PastoriaCityNorthHouse_Psyduck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityNorthHouse_Psyduck")
}

internal object PastoriaCityNorthHouse_KidWithNDS : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCityNorthHouse.QuickTramsAreSlow)
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_NORTH_HOUSE`, keyed `region:bank:map:id`. */
internal val PastoriaCityNorthHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:130:1" to PastoriaCityNorthHouse_ScientistM,
        "3:0:130:2" to PastoriaCityNorthHouse_Psyduck,
        "3:0:130:3" to PastoriaCityNorthHouse_KidWithNDS,
    )
