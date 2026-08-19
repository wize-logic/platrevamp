package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCityNortheastHouse1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object HearthomeCityNortheastHouse1F_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCityNortheastHouse1f.HearthomeCityNortheastHouse1F_Text_ThatMakesYouPapaAndMama)
}

internal object HearthomeCityNortheastHouse1F_BabyInPram : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(HearthomeCityNortheastHouse1f.HearthomeCityNortheastHouse1F_Text_KuufuFuu)
}

internal object HearthomeCityNortheastHouse1F_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCityNortheastHouse1f.HearthomeCityNortheastHouse1F_Text_BabiesAndPokemonGetAlong)
}

internal object HearthomeCityNortheastHouse1F_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCityNortheastHouse1f.HearthomeCityNortheastHouse1F_Text_ImGoingToBeATrainerToo)
}

internal object HearthomeCityNortheastHouse1F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCityNortheastHouse1f
              .HearthomeCityNortheastHouse1F_Text_IWantToBecomeACoordinator)
}

internal object HearthomeCityNortheastHouse1F_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityNortheastHouse1f.HearthomeCityNortheastHouse1F_Text_NoOneEvenNoticesMe)
}

internal object HearthomeCityNortheastHouse1F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCityNortheastHouse1f.HearthomeCityNortheastHouse1F_Text_WowYoureAPokemonTrainer)
}

internal object HearthomeCityNortheastHouse1F_Dummy8 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityNortheastHouse1f.HearthomeCityNortheastHouse1F_Text_Dummy7)
}

/**
 * Not ported yet. Decomp `HearthomeCityNortheastHouse1F_Pikachu`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, HearthomeCityNortheastHouse1F_Text_PikachuCryPikapii
 * End
 * ```
 */
internal object HearthomeCityNortheastHouse1F_Pikachu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityNortheastHouse1F_Pikachu")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_NORTHEAST_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val HearthomeCityNortheastHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:0:112:1" to HearthomeCityNortheastHouse1F_PokefanF,
        "3:0:112:2" to HearthomeCityNortheastHouse1F_BabyInPram,
        "3:0:112:3" to HearthomeCityNortheastHouse1F_BattleGirl,
        "3:0:112:4" to HearthomeCityNortheastHouse1F_NinjaBoy,
        "3:0:112:5" to HearthomeCityNortheastHouse1F_Twin,
        "3:0:112:6" to HearthomeCityNortheastHouse1F_SchoolKidM,
        "3:0:112:7" to HearthomeCityNortheastHouse1F_Lass,
        "3:0:112:8" to HearthomeCityNortheastHouse1F_Dummy8,
        "3:0:112:9" to HearthomeCityNortheastHouse1F_Pikachu,
    )
