package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronet4fRooms1And2_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_MT_CORONET_4F_ROOMS_1_AND_2`, keyed `region:bank:map:id`. */
internal val MtCoronet4fRooms1And2Scripts: Map<String, Script> =
    mapOf(
        "3:0:212:1" to MtCoronet4fRooms1And2_Empty_Dummy1,
    )
