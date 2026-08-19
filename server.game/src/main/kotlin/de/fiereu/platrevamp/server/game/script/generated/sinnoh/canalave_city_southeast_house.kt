package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CanalaveCitySoutheastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCitySoutheastHouse_AceTrainerF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_CANALAVE_CITY_SOUTHEAST_HOUSE_TM48, CanalaveCitySoutheastHouse_ExplainSkillSwap
 * Message CanalaveCitySoutheastHouse_Text_IFoundThis
 * SetVar VAR_0x8004, ITEM_TM48
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, CanalaveCitySoutheastHouse_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_CANALAVE_CITY_SOUTHEAST_HOUSE_TM48
 * GoTo CanalaveCitySoutheastHouse_ExplainSkillSwap
 * End
 * ```
 */
internal object CanalaveCitySoutheastHouse_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCitySoutheastHouse_AceTrainerF")
}

internal object CanalaveCitySoutheastHouse_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(CanalaveCitySoutheastHouse.OtherLandsPopulated)
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_SOUTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val CanalaveCitySoutheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:41:1" to CanalaveCitySoutheastHouse_AceTrainerF,
        "3:0:41:2" to CanalaveCitySoutheastHouse_Lass,
    )
