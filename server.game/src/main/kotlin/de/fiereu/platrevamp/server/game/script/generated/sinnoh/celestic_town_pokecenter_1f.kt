package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CelesticTownPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CelesticTownPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_CELESTIC_NURSE
 * End
 * ```
 */
internal object CelesticTownPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownPokecenter1F_Nurse")
}

internal object CelesticTownPokecenter1F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(CelesticTownPokecenter1f.CelesticTownPokecenter1F_Text_SeeCavePainting)
}

internal object CelesticTownPokecenter1F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(CelesticTownPokecenter1f.CelesticTownPokecenter1F_Text_TownSinceSinnoh)
}

/**
 * Not ported yet. Decomp `CelesticTownPokecenter1F_PokefanM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_RECEIVED_CELESTIC_TOWN_POKECENTER_1F_GREAT_BALL, CelesticTownPokecenter1F_ItsAboutTrust
 * Message CelesticTownPokecenter1F_Text_InterestingPokemon
 * GetFirstNonEggInParty VAR_0x8000
 * GetPartyMonFriendship VAR_RESULT, VAR_0x8000
 * GoToIfGe VAR_RESULT, 150, CelesticTownPokecenter1F_GiveGreatBall
 * GoToIfGe VAR_RESULT, 50, CelesticTownPokecenter1F_ItsWarmingUp
 * GoTo CelesticTownPokecenter1F_ItsNotUsedToYou
 * ```
 */
internal object CelesticTownPokecenter1F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownPokecenter1F_PokefanM")
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val CelesticTownPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:1:187:1" to CelesticTownPokecenter1F_Nurse,
        "3:1:187:2" to CelesticTownPokecenter1F_ExpertF,
        "3:1:187:3" to CelesticTownPokecenter1F_Twin,
        "3:1:187:4" to CelesticTownPokecenter1F_PokefanM,
    )
