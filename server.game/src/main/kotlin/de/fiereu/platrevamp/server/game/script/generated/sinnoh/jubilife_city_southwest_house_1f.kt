package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCitySouthwestHouse1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCitySouthwestHouse1F_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthwestHouse1f.JubilifeCitySouthwestHouse1F_Text_GotPikachuThroughTrade)
}

/**
 * Not ported yet. Decomp `JubilifeCitySouthwestHouse1F_Pikachu`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, JubilifeCitySouthwestHouse1F_Text_PikachuCry
 * End
 * ```
 */
internal object JubilifeCitySouthwestHouse1F_Pikachu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCitySouthwestHouse1F_Pikachu")
}

internal object JubilifeCitySouthwestHouse1F_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCitySouthwestHouse1f.JubilifeCitySouthwestHouse1F_Text_IfEveryoneHadPokemon)
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_SOUTHWEST_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val JubilifeCitySouthwestHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:0:30:1" to JubilifeCitySouthwestHouse1F_Youngster,
        "3:0:30:2" to JubilifeCitySouthwestHouse1F_Pikachu,
        "3:0:30:3" to JubilifeCitySouthwestHouse1F_MiddleAgedMan,
    )
