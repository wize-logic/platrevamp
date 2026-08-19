package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `OreburghCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_OREBURGH_NURSE
 * End
 * ```
 */
internal object OreburghCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityPokecenter1F_Nurse")
}

internal object OreburghCityPokecenter1F_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityPokecenter1f.OreburghCityPokecenter1F_Text_IGotAPalPadDownstairs)
}

internal object OreburghCityPokecenter1F_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityPokecenter1f.OreburghCityPokecenter1F_Text_SwitchOnThePC)
}

/**
 * Not ported yet. Decomp `OreburghCityPokecenter1F_Psychic`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_CHOSE_UNION_ROOM_APPEARANCE, OreburghCityPokecenter1F_WhatKindOfTrainerDoYouLike
 * Message OreburghCityPokecenter1F_Text_TellMeFavoriteKindOfTrainer
 * GoTo OreburghCityPokecenter1F_BeWhichKindOfTrainer
 * ```
 */
internal object OreburghCityPokecenter1F_Psychic : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityPokecenter1F_Psychic")
}

/**
 * Not ported yet. Decomp `OreburghCityPokecenter1F_Gentleman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_GAME_COMPLETED, OreburghCityPokecenter1F_WhatOrWhoIsTeamGalactic
 * Message OreburghCityPokecenter1F_Text_TeamGalacticIsAMystery
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object OreburghCityPokecenter1F_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityPokecenter1F_Gentleman")
}

internal object OreburghCityPokecenter1F_KidWithNDSWest : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          OreburghCityPokecenter1f.OreburghCityPokecenter1F_Text_CaptureBattleVideoUsingVsRecorder)
}

internal object OreburghCityPokecenter1F_KidWithNDSEast : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityPokecenter1f.OreburghCityPokecenter1F_Text_CoolYouHaveAVsRecorder)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val OreburghCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:48:1" to OreburghCityPokecenter1F_Nurse,
        "3:0:48:2" to OreburghCityPokecenter1F_NinjaBoy,
        "3:0:48:3" to OreburghCityPokecenter1F_AceTrainerF,
        "3:0:48:4" to OreburghCityPokecenter1F_Psychic,
        "3:0:48:5" to OreburghCityPokecenter1F_Gentleman,
        "3:0:48:6" to OreburghCityPokecenter1F_KidWithNDSWest,
        "3:0:48:7" to OreburghCityPokecenter1F_KidWithNDSEast,
    )
