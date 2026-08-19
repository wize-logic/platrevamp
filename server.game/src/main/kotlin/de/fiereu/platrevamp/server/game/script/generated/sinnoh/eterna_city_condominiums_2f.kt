package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityCondominiums2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityCondominiums2F_ExpertF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ETERNA_CITY_CONDOMINIUMS_2F_TM67, EternaCityCondominiums2F_LongHistory
 * Message EternaCityCondominiums2F_Text_HadTMLongTimeNow
 * SetVar VAR_0x8004, ITEM_TM67
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, EternaCityCondominiums2F_BagIsFull
 * SetFlag FLAG_RECEIVED_ETERNA_CITY_CONDOMINIUMS_2F_TM67
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object EternaCityCondominiums2F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityCondominiums2F_ExpertF")
}

internal object EternaCityCondominiums2F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityCondominiums2f.EternaCityCondominiums2F_Text_GardeniaGoesToEternaForest)
}

internal object EternaCityCondominiums2F_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityCondominiums2f.EternaCityCondominiums2F_Text_RecycleUsedDuringBattle)
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_CONDOMINIUMS_2F`, keyed `region:bank:map:id`. */
internal val EternaCityCondominiums2fScripts: Map<String, Script> =
    mapOf(
        "3:0:77:1" to EternaCityCondominiums2F_ExpertF,
        "3:0:77:2" to EternaCityCondominiums2F_Twin,
        "3:0:77:3" to EternaCityCondominiums2F_ExpertM,
    )
