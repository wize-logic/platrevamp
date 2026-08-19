package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GrandLakeRoute213EastHouse_MiddleAgedMan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message GrandLakeRoute213EastHouse_Text_YoureATraveler
 * GetRandom VAR_RESULT, 4
 * GoToIfEq VAR_RESULT, 0, GrandLakeRoute213EastHouse_MtMoonKanto
 * GoToIfEq VAR_RESULT, 1, GrandLakeRoute213EastHouse_TinTowerJohto
 * GoToIfEq VAR_RESULT, 2, GrandLakeRoute213EastHouse_SpaceCenterHoenn
 * GoTo GrandLakeRoute213EastHouse_WhirlIslandsJohto
 * ```
 */
internal object GrandLakeRoute213EastHouse_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port GrandLakeRoute213EastHouse_MiddleAgedMan")
}

/** Script ids on `MAP_HEADER_GRAND_LAKE_ROUTE_213_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val GrandLakeRoute213EastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:121:1" to GrandLakeRoute213EastHouse_MiddleAgedMan,
    )
