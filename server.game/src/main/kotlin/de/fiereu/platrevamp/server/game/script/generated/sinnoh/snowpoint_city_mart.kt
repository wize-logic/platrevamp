package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SnowpointCityMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SnowpointCityMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object SnowpointCityMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SnowpointCityMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `SnowpointCityMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_SNOWPOINT
 * End
 * ```
 */
internal object SnowpointCityMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SnowpointCityMart_SpecialtyVendor")
}

internal object SnowpointCityMart_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SnowpointCityMart.UsingTMsForEliteFour)
}

internal object SnowpointCityMart_SnowpointLady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SnowpointCityMart.KeepSomeIceHeals)
}

/** Script ids on `MAP_HEADER_SNOWPOINT_CITY_MART`, keyed `region:bank:map:id`. */
internal val SnowpointCityMartScripts: Map<String, Script> =
    mapOf(
        "3:0:166:1" to SnowpointCityMart_CommonVendor,
        "3:0:166:2" to SnowpointCityMart_SpecialtyVendor,
        "3:0:166:3" to SnowpointCityMart_Youngster,
        "3:0:166:4" to SnowpointCityMart_SnowpointLady,
    )
