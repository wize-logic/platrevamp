package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCitySoutheastHouse1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object HearthomeCitySoutheastHouse1F_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCitySoutheastHouse1f.HearthomeCitySoutheastHouse1F_Text_ThereAreTheContests)
}

internal object HearthomeCitySoutheastHouse1F_Lady : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCitySoutheastHouse1f.HearthomeCitySoutheastHouse1F_Text_CaptivateTheWholeWorld)
}

internal object HearthomeCitySoutheastHouse1F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          HearthomeCitySoutheastHouse1f.HearthomeCitySoutheastHouse1F_Text_MyShroomishFindsBerries)
}

/**
 * Not ported yet. Decomp `HearthomeCitySoutheastHouse1F_Shroomish`:
 * ```
 * PokemonCryAndMessage SPECIES_SHROOMISH, HearthomeCitySoutheastHouse1F_Text_ShroomishCryPofwaaah
 * End
 * ```
 */
internal object HearthomeCitySoutheastHouse1F_Shroomish : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCitySoutheastHouse1F_Shroomish")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_SOUTHEAST_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val HearthomeCitySoutheastHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:0:103:1" to HearthomeCitySoutheastHouse1F_MiddleAgedMan,
        "3:0:103:2" to HearthomeCitySoutheastHouse1F_Lady,
        "3:0:103:3" to HearthomeCitySoutheastHouse1F_Twin,
        "3:0:103:4" to HearthomeCitySoutheastHouse1F_Shroomish,
    )
