package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FightAreaPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object FightAreaPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightAreaPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_FIGHT_AREA_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val FightAreaPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:190:1" to FightAreaPokecenter2F_Dummy1,
    )
