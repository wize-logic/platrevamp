package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route217WestHouse_Hiker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ROUTE_217_WEST_HOUSE_ICICLE_PLATE, Route217WestHouse_IFoundIciclePlate
 * CheckItem ITEM_HM08, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, Route217WestHouse_TryGiveIciclePlate
 * Message Route217WestHouse_Text_IDroppedHM
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route217WestHouse_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route217WestHouse_Hiker")
}

/** Script ids on `MAP_HEADER_ROUTE_217_WEST_HOUSE`, keyed `region:bank:map:id`. */
internal val Route217WestHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:130:1" to Route217WestHouse_Hiker,
    )
