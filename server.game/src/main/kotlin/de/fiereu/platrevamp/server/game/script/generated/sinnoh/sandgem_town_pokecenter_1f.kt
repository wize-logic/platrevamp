package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SandgemTownPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SandgemTownPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_SANDGEM_NURSE
 * End
 * ```
 */
internal object SandgemTownPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SandgemTownPokecenter1F_Nurse")
}

internal object SandgemTownPokecenter1F_BreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SandgemTownPokecenter1f.SandgemTownPokecenter1F_Text_LadyAtCounterHealsPokemon)
}

internal object SandgemTownPokecenter1F_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SandgemTownPokecenter1f.SandgemTownPokecenter1F_Text_PCOverThere)
}

internal object SandgemTownPokecenter1F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SandgemTownPokecenter1f.SandgemTownPokecenter1F_Text_TopFloorIsCommunicationClub)
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val SandgemTownPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:1:164:1" to SandgemTownPokecenter1F_Nurse,
        "3:1:164:2" to SandgemTownPokecenter1F_BreederM,
        "3:1:164:3" to SandgemTownPokecenter1F_ExpertM,
        "3:1:164:4" to SandgemTownPokecenter1F_Lass,
    )
