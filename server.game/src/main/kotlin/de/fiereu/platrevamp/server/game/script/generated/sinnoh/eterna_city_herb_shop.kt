package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityHerbShop
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityHerbShop_Vendor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message EternaCityHerbShop_Text_Welcome
 * CloseMessageWithoutErasing
 * PokeMartSpecialties MART_SPECIALTIES_ID_ETERNA_HOUSE
 * ReleaseAll
 * End
 * ```
 */
internal object EternaCityHerbShop_Vendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityHerbShop_Vendor")
}

internal object EternaCityHerbShop_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCityHerbShop.YourPokemonWontLikeThem)
}

internal object EternaCityHerbShop_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCityHerbShop.InventNonBitterMedicine)
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_HERB_SHOP`, keyed `region:bank:map:id`. */
internal val EternaCityHerbShopScripts: Map<String, Script> =
    mapOf(
        "3:0:81:1" to EternaCityHerbShop_Vendor,
        "3:0:81:2" to EternaCityHerbShop_ExpertF,
        "3:0:81:3" to EternaCityHerbShop_ExpertM,
    )
