package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ResortAreaPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ResortAreaPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_RESORT_AREA_NURSE
 * End
 * ```
 */
internal object ResortAreaPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaPokecenter1F_Nurse")
}

internal object ResortAreaPokecenter1F_RichBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ResortAreaPokecenter1f.ResortAreaPokecenter1F_Text_DoAHeadstand)
}

internal object ResortAreaPokecenter1F_Idol : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ResortAreaPokecenter1f.ResortAreaPokecenter1F_Text_EveryoneKnowsPokemon)
}

/** Script ids on `MAP_HEADER_RESORT_AREA_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val ResortAreaPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:1:203:1" to ResortAreaPokecenter1F_Nurse,
        "3:1:203:2" to ResortAreaPokecenter1F_RichBoy,
        "3:1:203:3" to ResortAreaPokecenter1F_Idol,
    )
