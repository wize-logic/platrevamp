package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreCityEastHouse_Scientist`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfGe VAR_SUNYSHORE_CITY_EAST_HOUSE_SCIENTIST_STATE, 1, SunyshoreCityEastHouse_TryCheckNatures
 * SetVar VAR_SUNYSHORE_CITY_EAST_HOUSE_SCIENTIST_STATE, 1
 * Message SunyshoreCityEastHouse_Text_MayISeeNatures
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SunyshoreCityEastHouse_Scientist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityEastHouse_Scientist")
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val SunyshoreCityEastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:163:1" to SunyshoreCityEastHouse_Scientist,
    )
