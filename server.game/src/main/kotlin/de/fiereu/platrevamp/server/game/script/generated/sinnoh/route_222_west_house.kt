package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route222WestHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route222WestHouse_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_PIKACHU_FAN_CLUB
 * End
 * ```
 */
internal object Route222WestHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222WestHouse_OnTransition")
}

/**
 * Not ported yet. Decomp `Route222WestHouse_Pikachu`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, Route222WestHouse_Text_PikachuCryPikachuu
 * End
 * ```
 */
internal object Route222WestHouse_Pikachu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222WestHouse_Pikachu")
}

/**
 * Not ported yet. Decomp `Route222WestHouse_Pikachu3_Unused`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, Route222WestHouse_Text_PikachuCryPikaah
 * End
 * ```
 */
internal object Route222WestHouse_Pikachu3_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222WestHouse_Pikachu3_Unused")
}

/**
 * Not ported yet. Decomp `Route222WestHouse_Pikachu4_Unused`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, Route222WestHouse_Text_PikachuCryPikaPika
 * End
 * ```
 */
internal object Route222WestHouse_Pikachu4_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222WestHouse_Pikachu4_Unused")
}

/**
 * Not ported yet. Decomp `Route222WestHouse_Pikachu5_Unused`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, Route222WestHouse_Text_PikachuCryPiPikachu
 * End
 * ```
 */
internal object Route222WestHouse_Pikachu5_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222WestHouse_Pikachu5_Unused")
}

/**
 * Not ported yet. Decomp `Route222WestHouse_Pikachu6_Unused`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, Route222WestHouse_Text_PikachuCryPiiKaahchu
 * End
 * ```
 */
internal object Route222WestHouse_Pikachu6_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222WestHouse_Pikachu6_Unused")
}

internal object Route222WestHouse_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route222WestHouse.OnlyPikachu)
}

/** Script ids on `MAP_HEADER_ROUTE_222_WEST_HOUSE`, keyed `region:bank:map:id`. */
internal val Route222WestHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:140:1" to Route222WestHouse_OnTransition,
        "3:1:140:2" to Route222WestHouse_Pikachu,
        "3:1:140:3" to Route222WestHouse_Pikachu3_Unused,
        "3:1:140:4" to Route222WestHouse_Pikachu4_Unused,
        "3:1:140:5" to Route222WestHouse_Pikachu5_Unused,
        "3:1:140:6" to Route222WestHouse_Pikachu6_Unused,
        "3:1:140:7" to Route222WestHouse_PokefanM,
    )
