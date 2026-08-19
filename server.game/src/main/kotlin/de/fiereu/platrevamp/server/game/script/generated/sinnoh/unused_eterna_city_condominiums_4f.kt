package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityCondominiums4F_ExpertF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_UNUSED_ETERNA_CITY_CONDOMINIUMS_4F_TM04, EternaCityCondominiums4F_LongHistory
 * Message EternaCityCondominiums4F_Text_HadTMLongTimeNow
 * SetVar VAR_0x8004, ITEM_TM04
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, EternaCityCondominiums4F_BagIsFull
 * SetFlag FLAG_RECEIVED_UNUSED_ETERNA_CITY_CONDOMINIUMS_4F_TM04
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object EternaCityCondominiums4F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityCondominiums4F_ExpertF")
}

/** Script ids on `MAP_HEADER_UNUSED_ETERNA_CITY_CONDOMINIUMS_4F`, keyed `region:bank:map:id`. */
internal val UnusedEternaCityCondominiums4fScripts: Map<String, Script> =
    mapOf(
        "3:0:79:1" to EternaCityCondominiums4F_ExpertF,
    )
