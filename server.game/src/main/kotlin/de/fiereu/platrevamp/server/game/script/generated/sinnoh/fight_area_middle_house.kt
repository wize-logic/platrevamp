package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FightAreaMiddleHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object FightAreaMiddleHouse_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightAreaMiddleHouse.SeePeakMtCoronet)
}

internal object FightAreaMiddleHouse_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FightAreaMiddleHouse.FanaticalAboutBattling)
}

internal object FightAreaMiddleHouse_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FightAreaMiddleHouse.CheckOutGlobalTerminal)
}

/** Script ids on `MAP_HEADER_FIGHT_AREA_MIDDLE_HOUSE`, keyed `region:bank:map:id`. */
internal val FightAreaMiddleHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:194:1" to FightAreaMiddleHouse_PokefanM,
        "3:0:194:2" to FightAreaMiddleHouse_SchoolKidM,
        "3:0:194:3" to FightAreaMiddleHouse_Youngster,
    )
