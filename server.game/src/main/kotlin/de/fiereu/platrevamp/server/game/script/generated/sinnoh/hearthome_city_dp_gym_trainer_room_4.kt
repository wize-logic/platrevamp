package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object HearthomeCityDpGymTrainerRoom4_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_DP_GYM_TRAINER_ROOM_4`, keyed `region:bank:map:id`. */
internal val HearthomeCityDpGymTrainerRoom4Scripts: Map<String, Script> =
    mapOf(
        "3:0:97:1" to HearthomeCityDpGymTrainerRoom4_Empty_Dummy1,
    )
