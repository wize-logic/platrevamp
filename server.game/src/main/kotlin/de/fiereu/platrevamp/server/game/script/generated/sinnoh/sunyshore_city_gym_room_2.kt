package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreGymRoom2_Init`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x00, 0
 * InitPersistedMapFeaturesForSunyshoreGym 1
 * End
 * ```
 */
internal object SunyshoreGymRoom2_Init : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreGymRoom2_Init")
}

/**
 * Not ported yet. Decomp `SunyshoreGymRoom2_BottomButton`:
 * ```
 * PressSunyshoreGymButton SUNYSHORE_GYM_BUTTON_NORMAL
 * End
 * ```
 */
internal object SunyshoreGymRoom2_BottomButton : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreGymRoom2_BottomButton")
}

/**
 * Not ported yet. Decomp `SunyshoreGymRoom2_TopButtons`:
 * ```
 * PressSunyshoreGymButton SUNYSHORE_GYM_BUTTON_REVERSE
 * End
 * ```
 */
internal object SunyshoreGymRoom2_TopButtons : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreGymRoom2_TopButtons")
}

/**
 * Not ported yet. Decomp `SunyshoreGymRoom2_Dummy4`:
 * ```
 * End
 * ```
 */
internal object SunyshoreGymRoom2_Dummy4 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreGymRoom2_Dummy4")
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_2`, keyed `region:bank:map:id`. */
internal val SunyshoreCityGymRoom2Scripts: Map<String, Script> =
    mapOf(
        "3:0:155:1" to SunyshoreGymRoom2_Init,
        "3:0:155:2" to SunyshoreGymRoom2_BottomButton,
        "3:0:155:3" to SunyshoreGymRoom2_TopButtons,
        "3:0:155:4" to SunyshoreGymRoom2_Dummy4,
    )
