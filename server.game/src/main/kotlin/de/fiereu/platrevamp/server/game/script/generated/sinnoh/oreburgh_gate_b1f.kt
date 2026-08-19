package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghGateB1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghGateB1F_CyclistF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghGateB1f.OreburghGateB1F_Text_DoYouSeeThoseBumps)
}

/** Script ids on `MAP_HEADER_OREBURGH_GATE_B1F`, keyed `region:bank:map:id`. */
internal val OreburghGateB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:3:1" to OreburghGateB1F_CyclistF,
    )
