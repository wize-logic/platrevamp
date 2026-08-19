package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FightAreaPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object FightAreaPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightAreaPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_FIGHT_AREA_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val FightAreaPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:228:1" to FightAreaPokecenterB1F_Dummy1,
    )
