package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route228GateToRoute226
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route228GateToRoute226_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route228GateToRoute226.WhichIsBetter)
}

internal object Route228GateToRoute226_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route228GateToRoute226.StudyMoltingPokemon)
}

/** Script ids on `MAP_HEADER_ROUTE_228_GATE_TO_ROUTE_226`, keyed `region:bank:map:id`. */
internal val Route228GateToRoute226Scripts: Map<String, Script> =
    mapOf(
        "3:1:245:1" to Route228GateToRoute226_AceTrainerF,
        "3:1:245:2" to Route228GateToRoute226_SchoolKidF,
    )
