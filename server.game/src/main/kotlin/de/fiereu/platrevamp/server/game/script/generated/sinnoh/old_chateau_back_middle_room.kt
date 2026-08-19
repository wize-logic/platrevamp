package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object OldChateauBackMiddleRoom_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_OLD_CHATEAU_BACK_MIDDLE_ROOM`, keyed `region:bank:map:id`. */
internal val OldChateauBackMiddleRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:45:1" to OldChateauBackMiddleRoom_Empty_Dummy1,
    )
