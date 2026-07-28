package de.fiereu.platrevamp.server.game.script.generated.hoenn

import de.fiereu.platrevamp.dialog.generated.hoenn.SlateportCity_SternsShipyard_2F
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SlateportCity_SternsShipyard_2F_EventScript_Scientist1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SlateportCity_SternsShipyard_2F.ShipDesignMoreLikeBuilding)
}

internal object SlateportCity_SternsShipyard_2F_EventScript_Scientist2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SlateportCity_SternsShipyard_2F.FloatsBecauseBuoyancy)
}

internal val SlateportCity_SternsShipyard_2FScripts: Map<String, Script> =
    mapOf(
        "SlateportCity_SternsShipyard_2F_EventScript_Scientist1" to
            SlateportCity_SternsShipyard_2F_EventScript_Scientist1,
        "SlateportCity_SternsShipyard_2F_EventScript_Scientist2" to
            SlateportCity_SternsShipyard_2F_EventScript_Scientist2,
    )
