package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FloaromaTownPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FloaromaTownPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_FLOAROMA_NURSE
 * End
 * ```
 */
internal object FloaromaTownPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FloaromaTownPokecenter1F_Nurse")
}

internal object FloaromaTownPokecenter1F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FloaromaTownPokecenter1f.FloaromaTownPokecenter1F_Text_WithPokemonSafeToTravelAlone)
}

internal object FloaromaTownPokecenter1F_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FloaromaTownPokecenter1f.FloaromaTownPokecenter1F_Text_MyPokemonsHPGotLow)
}

/**
 * Not ported yet. Decomp `FloaromaTownPokecenter1F_AceTrainerF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfGe VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE, 2, FloaromaTownPokecenter1F_LongWayToEternaCity
 * Message FloaromaTownPokecenter1F_Text_ProblemsWithElectricPower
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object FloaromaTownPokecenter1F_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FloaromaTownPokecenter1F_AceTrainerF")
}

/** Script ids on `MAP_HEADER_FLOAROMA_TOWN_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val FloaromaTownPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:1:172:1" to FloaromaTownPokecenter1F_Nurse,
        "3:1:172:2" to FloaromaTownPokecenter1F_PokefanM,
        "3:1:172:3" to FloaromaTownPokecenter1F_BattleGirl,
        "3:1:172:4" to FloaromaTownPokecenter1F_AceTrainerF,
    )
