package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PastoriaCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_PASTORIA_NURSE
 * End
 * ```
 */
internal object PastoriaCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityPokecenter1F_Nurse")
}

internal object PastoriaCityPokecenter1F_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityPokecenter1f.PastoriaCityPokecenter1F_Text_GreatMarshIsVast)
}

internal object PastoriaCityPokecenter1F_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityPokecenter1f.PastoriaCityPokecenter1F_Text_GreatMarshWasSea)
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val PastoriaCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:123:1" to PastoriaCityPokecenter1F_Nurse,
        "3:0:123:2" to PastoriaCityPokecenter1F_BlackBelt,
        "3:0:123:3" to PastoriaCityPokecenter1F_SchoolKidF,
    )
