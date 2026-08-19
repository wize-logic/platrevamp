package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FloaromaMeadowHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object FloaromaMeadowHouse_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FloaromaMeadowHouse.FlowersInTheFieldsAreSpecial)
}

internal object FloaromaMeadowHouse_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FloaromaMeadowHouse.RustlingTreeOftenRarePokemon)
}

/** Script ids on `MAP_HEADER_FLOAROMA_MEADOW_HOUSE`, keyed `region:bank:map:id`. */
internal val FloaromaMeadowHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:1:1" to FloaromaMeadowHouse_Hiker,
        "3:1:1:2" to FloaromaMeadowHouse_NinjaBoy,
    )
