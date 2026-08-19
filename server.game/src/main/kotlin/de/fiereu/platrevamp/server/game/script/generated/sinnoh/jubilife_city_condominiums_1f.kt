package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCityCondominiums1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCityCondominiums1F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCityCondominiums1f.JubilifeCityCondominiums1F_Text_IsntMyPoketchQuiteFetching)
}

/**
 * Not ported yet. Decomp `JubilifeCityCondominiums1F_Pikachu`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, JubilifeCityCondominiums1F_Text_PikachuCry
 * End
 * ```
 */
internal object JubilifeCityCondominiums1F_Pikachu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityCondominiums1F_Pikachu")
}

/**
 * Not ported yet. Decomp `JubilifeCityCondominiums1F_Pachirisu`:
 * ```
 * PokemonCryAndMessage SPECIES_PACHIRISU, JubilifeCityCondominiums1F_Text_PachirisuCry
 * End
 * ```
 */
internal object JubilifeCityCondominiums1F_Pachirisu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityCondominiums1F_Pachirisu")
}

/**
 * Not ported yet. Decomp `JubilifeCityCondominiums1F_Beauty`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_JUBILIFE_CITY_CONDOMINIUMS_1F_QUICK_CLAW, JubilifeCityCondominiums1F_ObtainedQuickClaw
 * BufferItemName 0, ITEM_QUICK_CLAW
 * Message JubilifeCityCondominiums1F_Text_MakePokemonHoldThis
 * SetVar VAR_0x8004, ITEM_QUICK_CLAW
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, JubilifeCityCondominiums1F_BagIsFull
 * SetFlag FLAG_RECEIVED_JUBILIFE_CITY_CONDOMINIUMS_1F_QUICK_CLAW
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeCityCondominiums1F_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityCondominiums1F_Beauty")
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_CONDOMINIUMS_1F`, keyed `region:bank:map:id`. */
internal val JubilifeCityCondominiums1fScripts: Map<String, Script> =
    mapOf(
        "3:0:24:1" to JubilifeCityCondominiums1F_ExpertF,
        "3:0:24:2" to JubilifeCityCondominiums1F_Pikachu,
        "3:0:24:3" to JubilifeCityCondominiums1F_Pachirisu,
        "3:0:24:4" to JubilifeCityCondominiums1F_Beauty,
    )
