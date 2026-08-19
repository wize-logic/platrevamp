package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object OldChateauBackWestRoom_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_OLD_CHATEAU_BACK_WEST_ROOM`, keyed `region:bank:map:id`. */
internal val OldChateauBackWestRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:43:1" to OldChateauBackWestRoom_Empty_Dummy1,
    )
