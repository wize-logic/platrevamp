package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_VEILSTONE_NURSE
 * End
 * ```
 */
internal object VeilstoneCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCityPokecenter1F_Nurse")
}

/**
 * Not ported yet. Decomp `VeilstoneCityPokecenter1F_Socialite`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferTMHMMoveName 0, ITEM_HM03
 * Message VeilstoneCityPokecenter1F_Text_IfYouUseFly
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object VeilstoneCityPokecenter1F_Socialite : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCityPokecenter1F_Socialite")
}

internal object VeilstoneCityPokecenter1F_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneCityPokecenter1f.VeilstoneCityPokecenter1F_Text_MayleneIsCute)
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val VeilstoneCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:134:1" to VeilstoneCityPokecenter1F_Nurse,
        "3:0:134:2" to VeilstoneCityPokecenter1F_Socialite,
        "3:0:134:3" to VeilstoneCityPokecenter1F_SchoolKidM,
    )
