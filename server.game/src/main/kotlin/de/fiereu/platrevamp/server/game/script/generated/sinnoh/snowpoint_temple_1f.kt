package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SnowpointTemple1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object SnowpointTemple1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_SNOWPOINT_TEMPLE)
  }
}

internal object SnowpointTemple1F_Statue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SnowpointTemple1f.SnowpointTemple1F_Text_StatueOfAPokemon)
}

/** Script ids on `MAP_HEADER_SNOWPOINT_TEMPLE_1F`, keyed `region:bank:map:id`. */
internal val SnowpointTemple1fScripts: Map<String, Script> =
    mapOf(
        "3:1:22:1" to SnowpointTemple1F_OnTransition,
        "3:1:22:2" to SnowpointTemple1F_Statue,
    )
