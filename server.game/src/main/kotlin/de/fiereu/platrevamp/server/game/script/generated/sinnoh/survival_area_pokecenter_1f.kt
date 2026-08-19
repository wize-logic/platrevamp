package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SurvivalAreaPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SurvivalAreaPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_SURVIVAL_AREA_NURSE
 * End
 * ```
 */
internal object SurvivalAreaPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalAreaPokecenter1F_Nurse")
}

/**
 * Not ported yet. Decomp `SurvivalAreaPokecenter1F_AceTrainerM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_VISITED_BATTLEGROUND, SurvivalAreaPokecenter1F_ChallengeWithoutOwnPokemon
 * Message SurvivalAreaPokecenter1F_Text_BuildingNextDoor
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SurvivalAreaPokecenter1F_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalAreaPokecenter1F_AceTrainerM")
}

internal object SurvivalAreaPokecenter1F_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SurvivalAreaPokecenter1f.SurvivalAreaPokecenter1F_Text_CoordinationIsVital)
}

internal object SurvivalAreaPokecenter1F_Psychic : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SurvivalAreaPokecenter1f.SurvivalAreaPokecenter1F_Text_ShapedByEgg)
}

/** Script ids on `MAP_HEADER_SURVIVAL_AREA_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val SurvivalAreaPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:1:196:1" to SurvivalAreaPokecenter1F_Nurse,
        "3:1:196:2" to SurvivalAreaPokecenter1F_AceTrainerM,
        "3:1:196:3" to SurvivalAreaPokecenter1F_ExpertM,
        "3:1:196:4" to SurvivalAreaPokecenter1F_Psychic,
    )
