package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueSouthPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonLeagueSouthPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_LEAGUE_SOUTH_NURSE
 * End
 * ```
 */
internal object PokemonLeagueSouthPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonLeagueSouthPokecenter1F_Nurse")
}

/**
 * Not ported yet. Decomp `PokemonLeagueSouthPokecenter1F_VendorCommon_Unused`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object PokemonLeagueSouthPokecenter1F_VendorCommon_Unused : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PokemonLeagueSouthPokecenter1F_VendorCommon_Unused")
}

/**
 * Not ported yet. Decomp `PokemonLeagueSouthPokecenter1F_VendorSpecial_Unused`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_POKEMON_LEAGUE
 * End
 * ```
 */
internal object PokemonLeagueSouthPokecenter1F_VendorSpecial_Unused : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PokemonLeagueSouthPokecenter1F_VendorSpecial_Unused")
}

/**
 * Not ported yet. Decomp `PokemonLeagueSouthPokecenter1F_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_OUTSIDE_VICTORY_ROAD
 * End
 * ```
 */
internal object PokemonLeagueSouthPokecenter1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PokemonLeagueSouthPokecenter1F_OnTransition")
}

internal object PokemonLeagueSouthPokecenter1F_Pokefan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          PokemonLeagueSouthPokecenter1f.PokemonLeagueSouthPokecenter1F_Text_ReachThePokemonLeague)
}

internal object PokemonLeagueSouthPokecenter1F_AceTrainer : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          PokemonLeagueSouthPokecenter1f.PokemonLeagueSouthPokecenter1F_Text_VictoryRoadConfusesMe)
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_SOUTH_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val PokemonLeagueSouthPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:173:1" to PokemonLeagueSouthPokecenter1F_Nurse,
        "3:0:173:2" to PokemonLeagueSouthPokecenter1F_VendorCommon_Unused,
        "3:0:173:3" to PokemonLeagueSouthPokecenter1F_VendorSpecial_Unused,
        "3:0:173:4" to PokemonLeagueSouthPokecenter1F_OnTransition,
        "3:0:173:5" to PokemonLeagueSouthPokecenter1F_Pokefan,
        "3:0:173:6" to PokemonLeagueSouthPokecenter1F_AceTrainer,
    )
