package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object HearthomeCityDpGymTrainerRoom2_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_DP_GYM_TRAINER_ROOM_2`, keyed `region:bank:map:id`. */
internal val HearthomeCityDpGymTrainerRoom2Scripts: Map<String, Script> =
    mapOf(
        "3:0:94:1" to HearthomeCityDpGymTrainerRoom2_Empty_Dummy1,
    )
