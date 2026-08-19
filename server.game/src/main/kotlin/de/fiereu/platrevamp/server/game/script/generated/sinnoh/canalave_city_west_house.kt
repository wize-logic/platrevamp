package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCityWestHouse_Dummy1`:
 * ```
 * End
 * ```
 */
internal object CanalaveCityWestHouse_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityWestHouse_Dummy1")
}

/**
 * Not ported yet. Decomp `CanalaveCityWestHouse_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_STREET_CORNER_PERSONALITY_CHECKUP, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, CanalaveCityWestHouse_HideReporter
 * ClearFlag FLAG_HIDE_CANALAVE_CITY_WEST_HOUSE_REPORTER
 * End
 * ```
 */
internal object CanalaveCityWestHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityWestHouse_OnTransition")
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_WEST_HOUSE`, keyed `region:bank:map:id`. */
internal val CanalaveCityWestHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:235:1" to CanalaveCityWestHouse_Dummy1,
        "3:1:235:2" to CanalaveCityWestHouse_OnTransition,
    )
