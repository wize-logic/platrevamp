package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SurvivalAreaSouthHouse_BlackBelt`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_SURVIVAL_AREA_SOUTH_HOUSE_TM42, SurvivalAreaSouthHouse_ExplainFacade
 * Message SurvivalAreaSouthHouse_Text_YouWantTM
 * SetVar VAR_0x8004, ITEM_TM42
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, SurvivalAreaSouthHouse_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_SURVIVAL_AREA_SOUTH_HOUSE_TM42
 * GoTo SurvivalAreaSouthHouse_ExplainFacade
 * ```
 */
internal object SurvivalAreaSouthHouse_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalAreaSouthHouse_BlackBelt")
}

/** Script ids on `MAP_HEADER_SURVIVAL_AREA_SOUTH_HOUSE`, keyed `region:bank:map:id`. */
internal val SurvivalAreaSouthHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:199:1" to SurvivalAreaSouthHouse_BlackBelt,
    )
