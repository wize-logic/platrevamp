package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeCityCondominiums4F_Beauty`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_UNUSED_JUBILIFE_CITY_CONDOMINIUMS_4F_FOCUS_BAND, JubilifeCityCondominiums4F_ObtainedFocusBand
 * Message JubilifeCityCondominiums4F_Text_ThisMightBePerfect
 * SetVar VAR_0x8004, ITEM_FOCUS_BAND
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, JubilifeCityCondominiums4F_BagIsFull
 * SetFlag FLAG_RECEIVED_UNUSED_JUBILIFE_CITY_CONDOMINIUMS_4F_FOCUS_BAND
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeCityCondominiums4F_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityCondominiums4F_Beauty")
}

/** Script ids on `MAP_HEADER_UNUSED_JUBILIFE_CITY_CONDOMINIUMS_4F`, keyed `region:bank:map:id`. */
internal val UnusedJubilifeCityCondominiums4fScripts: Map<String, Script> =
    mapOf(
        "3:0:27:1" to JubilifeCityCondominiums4F_Beauty,
    )
