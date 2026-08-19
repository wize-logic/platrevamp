package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ResortAreaHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ResortAreaHouse_Collector`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message ResortAreaHouse_Text_AllINeedIsTV
 * WaitButton
 * CloseMessage
 * ApplyMovement LOCALID_COLLECTOR, ResortAreaHouse_Movement_CollectorWalkOnSpotNorth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object ResortAreaHouse_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaHouse_Collector")
}

internal object ResortAreaHouse_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ResortAreaHouse.BestTrainersAtFrontier)
}

/**
 * Not ported yet. Decomp `ResortAreaHouse_NinjaBoy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerGender VAR_RESULT
 * GoToIfEq VAR_RESULT, GENDER_MALE, ResortAreaHouse_SeenEveryPokemonSinnohMale
 * GoToIfEq VAR_RESULT, GENDER_FEMALE, ResortAreaHouse_SeenEveryPokemonSinnohFemale
 * End
 * ```
 */
internal object ResortAreaHouse_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaHouse_NinjaBoy")
}

/** Script ids on `MAP_HEADER_RESORT_AREA_HOUSE`, keyed `region:bank:map:id`. */
internal val ResortAreaHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:209:1" to ResortAreaHouse_Collector,
        "3:1:209:2" to ResortAreaHouse_OldMan,
        "3:1:209:3" to ResortAreaHouse_NinjaBoy,
    )
