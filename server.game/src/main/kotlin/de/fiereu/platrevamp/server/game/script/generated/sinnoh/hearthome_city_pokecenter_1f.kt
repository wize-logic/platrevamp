package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_HEARTHOME_NURSE
 * End
 * ```
 */
internal object HearthomeCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityPokecenter1F_Nurse")
}

internal object HearthomeCityPokecenter1F_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityPokecenter1f.HearthomeCityPokecenter1F_Text_HaveYouCheckedGlobalTerminal)
}

internal object HearthomeCityPokecenter1F_Socialite : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityPokecenter1f.HearthomeCityPokecenter1F_Text_DoYouHaveAPoffinCase)
}

internal object HearthomeCityPokecenter1F_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityPokecenter1f.HearthomeCityPokecenter1F_Text_FantinaLikesContestsToo)
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val HearthomeCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:101:1" to HearthomeCityPokecenter1F_Nurse,
        "3:0:101:2" to HearthomeCityPokecenter1F_Youngster,
        "3:0:101:3" to HearthomeCityPokecenter1F_Socialite,
        "3:0:101:4" to HearthomeCityPokecenter1F_Guitarist,
    )
