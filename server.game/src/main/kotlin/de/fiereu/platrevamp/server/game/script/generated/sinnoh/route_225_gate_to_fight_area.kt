package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route225GateToFightArea
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route225GateToFightArea_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route225GateToFightArea.NorthSurvivalArea)
}

internal object Route225GateToFightArea_RichBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route225GateToFightArea.InterestingPokemon)
}

/** Script ids on `MAP_HEADER_ROUTE_225_GATE_TO_FIGHT_AREA`, keyed `region:bank:map:id`. */
internal val Route225GateToFightAreaScripts: Map<String, Script> =
    mapOf(
        "3:0:193:1" to Route225GateToFightArea_AceTrainerM,
        "3:0:193:2" to Route225GateToFightArea_RichBoy,
    )
