package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SnowpointCityEastHouse_ExpertM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_HEARD_TRENDY_SAYING_SNOWPOINT_CITY_EAST_HOUSE, SnowpointCityEastHouse_UseTrendySayings
 * CheckAllToughWordsUnlocked VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, SnowpointCityEastHouse_AreYouUsingTrendySayings
 * Message SnowpointCityEastHouse_Text_HearTrendySaying
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, SnowpointCityEastHouse_ComeOnNow
 * TryBufferAndUnlockRandomToughWord VAR_RESULT, 0
 * GoToIfEq VAR_RESULT, -1, SnowpointCityEastHouse_AreYouUsingTrendySayings
 * SetFlag FLAG_DAILY_HEARD_TRENDY_SAYING_SNOWPOINT_CITY_EAST_HOUSE
 * Message SnowpointCityEastHouse_Text_TrendyThingIsThis
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SnowpointCityEastHouse_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SnowpointCityEastHouse_ExpertM")
}

/**
 * Not ported yet. Decomp `SnowpointCityEastHouse_Hiker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message SnowpointCityEastHouse_Text_WantMeToTeachMove
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, SnowpointCityEastHouse_TryTeachMove
 * GoToIfEq VAR_RESULT, MENU_NO, SnowpointCityEastHouse_BeSeeingYou
 * End
 * ```
 */
internal object SnowpointCityEastHouse_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SnowpointCityEastHouse_Hiker")
}

/** Script ids on `MAP_HEADER_SNOWPOINT_CITY_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val SnowpointCityEastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:171:1" to SnowpointCityEastHouse_ExpertM,
        "3:0:171:2" to SnowpointCityEastHouse_Hiker,
    )
