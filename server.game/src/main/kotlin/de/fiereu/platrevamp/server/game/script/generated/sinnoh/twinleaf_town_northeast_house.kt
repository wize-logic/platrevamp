package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TwinleafTownNortheastHouse_Guitarist`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfGe VAR_VISITED_LAKE_VERITY_WITH_RIVAL, 1, TwinleafTownNortheastHouse_AdventureLongTimeAgo
 * GoTo TwinleafTownNortheastHouse_YoureOffToHangWithRival
 * ```
 */
internal object TwinleafTownNortheastHouse_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TwinleafTownNortheastHouse_Guitarist")
}

/** Script ids on `MAP_HEADER_TWINLEAF_TOWN_NORTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val TwinleafTownNortheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:160:1" to TwinleafTownNortheastHouse_Guitarist,
    )
