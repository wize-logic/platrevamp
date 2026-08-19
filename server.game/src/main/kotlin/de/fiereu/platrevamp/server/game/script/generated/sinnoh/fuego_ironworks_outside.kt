package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FuegoIronworksOutside_Signboard`:
 * ```
 * ShowLandmarkSign FuegoIronworksOutside_Text_SignFuegoIronworks
 * End
 * ```
 */
internal object FuegoIronworksOutside_Signboard : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FuegoIronworksOutside_Signboard")
}

/** Script ids on `MAP_HEADER_FUEGO_IRONWORKS_OUTSIDE`, keyed `region:bank:map:id`. */
internal val FuegoIronworksOutsideScripts: Map<String, Script> =
    mapOf(
        "3:0:204:1" to FuegoIronworksOutside_Signboard,
    )
