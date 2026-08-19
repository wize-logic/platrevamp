package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CelesticTownPokecenter1F_BlackBelt`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckPoketchAppRegistered POKETCH_APPID_ANALOGWATCH, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, CelesticTownSoutheastHouse_AnalogOrDigital
 * Message CelesticTownSoutheastHouse_Text_TakeThisFromMe
 * SetVar VAR_0x8004, POKETCH_APPID_ANALOGWATCH
 * Common_GivePoketchApp
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object CelesticTownPokecenter1F_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownPokecenter1F_BlackBelt")
}

/**
 * Not ported yet. Decomp `CelesticTownPokecenter1F_Happiny`:
 * ```
 * PokemonCryAndMessage SPECIES_HAPPINY, CelesticTownSoutheastHouse_Text_HappinyCry
 * End
 * ```
 */
internal object CelesticTownPokecenter1F_Happiny : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownPokecenter1F_Happiny")
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN_SOUTHWEST_HOUSE`, keyed `region:bank:map:id`. */
internal val CelesticTownSouthwestHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:192:1" to CelesticTownPokecenter1F_BlackBelt,
        "3:1:192:2" to CelesticTownPokecenter1F_Happiny,
    )
