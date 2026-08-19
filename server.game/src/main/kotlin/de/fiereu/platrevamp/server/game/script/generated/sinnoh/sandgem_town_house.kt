package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SandgemTownHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SandgemTownHouse_BreederM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SandgemTownHouse.GrowStrongerFromBattling)
}

internal object SandgemTownHouse_BreederF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SandgemTownHouse.GoodTrainerTakesCare)
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN_HOUSE`, keyed `region:bank:map:id`. */
internal val SandgemTownHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:169:1" to SandgemTownHouse_BreederM,
        "3:1:169:2" to SandgemTownHouse_BreederF,
    )
