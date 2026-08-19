package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SunyshoreCityWestHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SunyshoreCityWestHouse_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SunyshoreCityWestHouse.GoneUndergroundLately)
}

internal object SunyshoreCityWestHouse_Clown : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SunyshoreCityWestHouse.SpheresUndergroundLikeGems)
}

internal object SunyshoreCityWestHouse_Youngster1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCityWestHouse.BuriedSpheresGrow)
}

internal object SunyshoreCityWestHouse_Youngster2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCityWestHouse.GetFlagsFromFriends)
}

internal object SunyshoreCityWestHouse_Youngster3 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SunyshoreCityWestHouse.GoUndergroundHaveFun)
}

internal object SunyshoreCityWestHouse_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCityWestHouse.DefusedByTouch)
}

internal object SunyshoreCityWestHouse_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SunyshoreCityWestHouse.UndergroundManByronRelated)
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_WEST_HOUSE`, keyed `region:bank:map:id`. */
internal val SunyshoreCityWestHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:159:1" to SunyshoreCityWestHouse_BattleGirl,
        "3:0:159:2" to SunyshoreCityWestHouse_Clown,
        "3:0:159:3" to SunyshoreCityWestHouse_Youngster1,
        "3:0:159:4" to SunyshoreCityWestHouse_Youngster2,
        "3:0:159:5" to SunyshoreCityWestHouse_Youngster3,
        "3:0:159:6" to SunyshoreCityWestHouse_GymGuide,
        "3:0:159:7" to SunyshoreCityWestHouse_PokemonBreederF,
    )
