package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SunyshoreCityNorthwestHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SunyshoreCityNorthwestHouse_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SunyshoreCityNorthwestHouse.GalacticUpToNoGood)
}

internal object SunyshoreCityNorthwestHouse_OldWoman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCityNorthwestHouse.CyrusLivedHere)
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_NORTHWEST_HOUSE`, keyed `region:bank:map:id`. */
internal val SunyshoreCityNorthwestHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:160:1" to SunyshoreCityNorthwestHouse_OldMan,
        "3:0:160:2" to SunyshoreCityNorthwestHouse_OldWoman,
    )
