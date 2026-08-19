package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCityPokecenterB1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object VeilstoneCityPokecenterB1F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneCityPokecenterB1f.VeilstoneCityPokecenterB1F_Text_IEnjoyNintendoWFC)
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val VeilstoneCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:224:1" to VeilstoneCityPokecenterB1F_ExpertF,
    )
