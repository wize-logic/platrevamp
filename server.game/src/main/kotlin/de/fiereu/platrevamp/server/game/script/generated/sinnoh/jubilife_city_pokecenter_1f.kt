package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_JUBILIFE_NURSE
 * End
 * ```
 */
internal object JubilifeCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityPokecenter1F_Nurse")
}

internal object JubilifeCityPokecenter1F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCityPokecenter1f.JubilifeCityPokecenter1F_Text_StrengthsAndWeaknesses)
}

internal object JubilifeCityPokecenter1F_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCityPokecenter1f.JubilifeCityPokecenter1F_Text_ChatAndTradeInUnionRoom)
}

internal object JubilifeCityPokecenter1F_TrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCityPokecenter1f.JubilifeCityPokecenter1F_Text_CanStillCatchWithSixPokemon)
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val JubilifeCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:6:1" to JubilifeCityPokecenter1F_Nurse,
        "3:0:6:2" to JubilifeCityPokecenter1F_Twin,
        "3:0:6:3" to JubilifeCityPokecenter1F_SchoolKidM,
        "3:0:6:4" to JubilifeCityPokecenter1F_TrainerF,
    )
