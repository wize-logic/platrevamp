package de.fiereu.platrevamp.server.game.script.generated.hoenn

import de.fiereu.platrevamp.dialog.generated.hoenn.OldaleTown_House1
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OldaleTown_House1_EventScript_Woman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OldaleTown_House1.LeftPokemonGoesOutFirst)
}

internal val OldaleTown_House1Scripts: Map<String, Script> =
    mapOf(
        "OldaleTown_House1_EventScript_Woman" to OldaleTown_House1_EventScript_Woman,
    )
