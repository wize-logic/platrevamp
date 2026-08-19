package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CanalaveCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_CANALAVE_NURSE
 * End
 * ```
 */
internal object CanalaveCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityPokecenter1F_Nurse")
}

internal object CanalaveCityPokecenter1F_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(CanalaveCityPokecenter1f.CanalaveCityPokecenter1F_Text_BoatToIronIsland)
}

internal object CanalaveCityPokecenter1F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(CanalaveCityPokecenter1f.CanalaveCityPokecenter1F_Text_StrengthHMIronIsland)
}

internal object CanalaveCityPokecenter1F_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(CanalaveCityPokecenter1f.CanalaveCityPokecenter1F_Text_DifferentAbilities)
}

internal object CanalaveCityPokecenter1F_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(CanalaveCityPokecenter1f.CanalaveCityPokecenter1F_Text_CoolRumor)
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val CanalaveCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:36:1" to CanalaveCityPokecenter1F_Nurse,
        "3:0:36:2" to CanalaveCityPokecenter1F_PokemonBreederF,
        "3:0:36:3" to CanalaveCityPokecenter1F_Lass,
        "3:0:36:4" to CanalaveCityPokecenter1F_ScientistM,
        "3:0:36:5" to CanalaveCityPokecenter1F_BugCatcher,
    )
