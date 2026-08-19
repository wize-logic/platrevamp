package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityPokecenter2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object EternaCityPokecenter2F_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityPokecenter2f.EternaCityPokecenter2F_Text_MultiBattlesAreUltimateAction)
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val EternaCityPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:70:1" to EternaCityPokecenter2F_SchoolKidM,
    )
