package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCitySouthwestHouse2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCitySouthwestHouse2F_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthwestHouse2f.JubilifeCitySouthwestHouse2F_Text_WeComeFromFarawayLand)
}

internal object JubilifeCitySouthwestHouse2F_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthwestHouse2f.JubilifeCitySouthwestHouse2F_Text_ILikeLookAtPokemon)
}

internal object JubilifeCitySouthwestHouse2F_Collector : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthwestHouse2f.JubilifeCitySouthwestHouse2F_Text_TradePAroundTheWorld)
}

internal object JubilifeCitySouthwestHouse2F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthwestHouse2f.JubilifeCitySouthwestHouse2F_Text_WorldsBigOrSmall)
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_SOUTHWEST_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val JubilifeCitySouthwestHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:2:5:1" to JubilifeCitySouthwestHouse2F_AceTrainerM,
        "3:2:5:2" to JubilifeCitySouthwestHouse2F_Beauty,
        "3:2:5:3" to JubilifeCitySouthwestHouse2F_Collector,
        "3:2:5:4" to JubilifeCitySouthwestHouse2F_Lass,
    )
