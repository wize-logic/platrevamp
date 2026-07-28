package de.fiereu.platrevamp.server.game.script.generated.hoenn

import de.fiereu.platrevamp.dialog.generated.hoenn.SlateportCity_House
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SlateportCity_House_EventScript_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SlateportCity_House.NatureToDoWithStatGains)
}

internal object SlateportCity_House_EventScript_Girl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SlateportCity_House.MustBeGoingToBattleTent)
}

internal val SlateportCity_HouseScripts: Map<String, Script> =
    mapOf(
        "SlateportCity_House_EventScript_PokefanM" to SlateportCity_House_EventScript_PokefanM,
        "SlateportCity_House_EventScript_Girl" to SlateportCity_House_EventScript_Girl,
    )
