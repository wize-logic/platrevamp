package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCityNortheastHouse2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object HearthomeCityNortheastHouse2F_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCityNortheastHouse2f
              .HearthomeCityNortheastHouse2F_Text_AllMyGrandchildrenWantPokemon)
}

internal object HearthomeCityNortheastHouse2F_OldWoman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityNortheastHouse2f.HearthomeCityNortheastHouse2F_Text_ThereAreNoStairs)
}

internal object HearthomeCityNortheastHouse2F_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityNortheastHouse2f.HearthomeCityNortheastHouse2F_Text_SomeActKindly)
}

internal object HearthomeCityNortheastHouse2F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCityNortheastHouse2f.HearthomeCityNortheastHouse2F_Text_HearthomeIsKidFriendly)
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_NORTHEAST_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val HearthomeCityNortheastHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:0:113:1" to HearthomeCityNortheastHouse2F_OldMan,
        "3:0:113:2" to HearthomeCityNortheastHouse2F_OldWoman,
        "3:0:113:3" to HearthomeCityNortheastHouse2F_ExpertM,
        "3:0:113:4" to HearthomeCityNortheastHouse2F_ExpertF,
    )
