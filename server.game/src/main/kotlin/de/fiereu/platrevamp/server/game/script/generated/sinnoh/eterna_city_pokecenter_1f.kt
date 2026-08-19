package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_ETERNA_NURSE
 * End
 * ```
 */
internal object EternaCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityPokecenter1F_Nurse")
}

internal object EternaCityPokecenter1F_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityPokecenter1f.EternaCityPokecenter1F_Text_FaintMeansNoPowerToBattle)
}

/**
 * Not ported yet. Decomp `EternaCityPokecenter1F_SchoolKidM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_TEAM_GALACTIC_LEFT_ETERNA_BUILDING, EternaCityPokecenter1F_IGotMyPokemonBack
 * Message EternaCityPokecenter1F_Text_TeamGalacticTookMyPokemon
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object EternaCityPokecenter1F_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityPokecenter1F_SchoolKidM")
}

/**
 * Not ported yet. Decomp `EternaCityPokecenter1F_Buneary`:
 * ```
 * PokemonCryAndMessage SPECIES_BUNEARY, EternaCityPokecenter1F_Text_BunearyBunbun
 * End
 * ```
 */
internal object EternaCityPokecenter1F_Buneary : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityPokecenter1F_Buneary")
}

/**
 * Not ported yet. Decomp `EternaCityPokecenter1F_PokemonBreederF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_MAP_LOCAL_0x02, 1, EternaCityPokecenter1F_PokemonWillOpenUp
 * CheckPoketchAppRegistered POKETCH_APPID_FRIENDSHIPCHECKER, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, EternaCityPokecenter1F_GivePoketchAppFriendshipChecker
 * GetFirstNonEggInParty VAR_0x8000
 * BufferPartyMonSpecies 0, VAR_0x8000
 * Message EternaCityPokecenter1F_Text_OhYourPokemon
 * GetPartyMonFriendship VAR_RESULT, VAR_0x8000
 * GoToIfGe VAR_RESULT, 120, EternaCityPokecenter1F_ItSeemsToLikeYou
 * GoToIfGe VAR_RESULT, 70, EternaCityPokecenter1F_ItsBecomingComfortable
 * GoTo EternaCityPokecenter1F_NeedsToGetUsedToYou
 * End
 * ```
 */
internal object EternaCityPokecenter1F_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityPokecenter1F_PokemonBreederF")
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val EternaCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:69:1" to EternaCityPokecenter1F_Nurse,
        "3:0:69:2" to EternaCityPokecenter1F_BattleGirl,
        "3:0:69:3" to EternaCityPokecenter1F_SchoolKidM,
        "3:0:69:4" to EternaCityPokecenter1F_Buneary,
        "3:0:69:5" to EternaCityPokecenter1F_PokemonBreederF,
    )
