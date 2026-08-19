package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SolaceonTownPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonTownPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_SOLACEON_NURSE
 * End
 * ```
 */
internal object SolaceonTownPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownPokecenter1F_Nurse")
}

internal object SolaceonTownPokecenter1F_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SolaceonTownPokecenter1f.SolaceonTownPokecenter1F_Text_PokemonGrowAtDifferentRates)
}

internal object SolaceonTownPokecenter1F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SolaceonTownPokecenter1f.SolaceonTownPokecenter1F_Text_QuiteFarToVeilstoneCity)
}

internal object SolaceonTownPokecenter1F_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SolaceonTownPokecenter1f.SolaceonTownPokecenter1F_Text_HMDefogIsInTheRuins)
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val SolaceonTownPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:1:179:1" to SolaceonTownPokecenter1F_Nurse,
        "3:1:179:2" to SolaceonTownPokecenter1F_OldMan,
        "3:1:179:3" to SolaceonTownPokecenter1F_Lass,
        "3:1:179:4" to SolaceonTownPokecenter1F_RuinManiac,
    )
