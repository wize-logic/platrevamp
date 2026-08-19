package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronet4fRoom3_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_MT_CORONET_4F_ROOM_3`, keyed `region:bank:map:id`. */
internal val MtCoronet4fRoom3Scripts: Map<String, Script> =
    mapOf(
        "3:0:213:1" to MtCoronet4fRoom3_Empty_Dummy1,
    )
