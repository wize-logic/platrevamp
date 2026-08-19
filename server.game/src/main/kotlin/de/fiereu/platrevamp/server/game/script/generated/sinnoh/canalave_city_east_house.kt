package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCityEastHouse_MoveDeleter`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_MAP_LOCAL_0x01, CanalaveCityEastHouse_AskForgetSomeMoves
 * Message CanalaveCityEastHouse_Text_ImTheMoveDeleter
 * SetFlag FLAG_MAP_LOCAL_0x01
 * GoTo CanalaveCityEastHouse_AskForgetSomeMoves
 * ```
 */
internal object CanalaveCityEastHouse_MoveDeleter : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityEastHouse_MoveDeleter")
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val CanalaveCityEastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:42:1" to CanalaveCityEastHouse_MoveDeleter,
    )
