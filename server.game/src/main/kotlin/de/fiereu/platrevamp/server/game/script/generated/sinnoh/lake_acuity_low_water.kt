package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.LakeAcuityLowWater
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object LakeAcuityLowWater_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_LAKE_ACUITY_LOW_WATER_RIVAL)) {
      ctx.say(LakeAcuityLowWater.ChallengeSunyshoreGym)
      return
    }
    ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_LAKE_ACUITY_LOW_WATER_RIVAL)
    ctx.say(LakeAcuityLowWater.NotSupposedToBeHere)
  }
}

/** Script ids on `MAP_HEADER_LAKE_ACUITY_LOW_WATER`, keyed `region:bank:map:id`. */
internal val LakeAcuityLowWaterScripts: Map<String, Script> =
    mapOf(
        "3:1:61:1" to LakeAcuityLowWater_Rival,
    )
