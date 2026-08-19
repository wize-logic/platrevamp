package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VerityLakefrontHouse_Dummy1`:
 * ```
 * BufferPlayerName 0
 * NPCMessage VerityLakefrontHouse1_Text_Dummy0
 * End
 * ```
 */
internal object VerityLakefrontHouse_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VerityLakefrontHouse_Dummy1")
}

/** Script ids on `MAP_HEADER_UNUSED_VERITY_LAKEFRONT_HOUSE`, keyed `region:bank:map:id`. */
internal val UnusedVerityLakefrontHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:79:1" to VerityLakefrontHouse_Dummy1,
    )
