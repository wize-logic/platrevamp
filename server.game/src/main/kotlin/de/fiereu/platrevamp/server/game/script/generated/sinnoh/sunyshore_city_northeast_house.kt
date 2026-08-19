package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreCityEastHouse_Julia`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_TOLD_STORY_SUNYSHORE_CITY_NORTHEAST_HOUSE, SunyshoreCityNortheastHouse_GoToTellAnotherStoryTomorrow
 * GoToIfSet FLAG_DAILY_VISIT_TOMORROW_SUNYSHORE_CITY_NORTHEAST_HOUSE, SunyshoreCityNortheastHouse_PleaseVisitTomorrow
 * GoToIfUnset FLAG_TALKED_TO_JULIA_SUNYSHORE_CITY_NORTHEAST_HOUSE, SunyshoreCityNortheastHouse_TellMeStories
 * GetFirstNonEggInParty VAR_0x8002
 * Call SunyshoreCityNortheastHouse_CheckHasTodaysRibbon
 * GoToIfEq VAR_RESULT, TRUE, SunyshoreCityNortheastHouse_GaveRibbonBefore
 * GoTo SunyshoreCityNortheastHouse_AskDailyStory
 * ```
 */
internal object SunyshoreCityEastHouse_Julia : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityEastHouse_Julia")
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_NORTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val SunyshoreCityNortheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:158:1" to SunyshoreCityEastHouse_Julia,
    )
