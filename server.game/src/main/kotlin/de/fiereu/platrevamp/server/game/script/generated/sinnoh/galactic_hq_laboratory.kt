package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHqLaboratory
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object GalacticHQLaboratory_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHqLaboratory.GalacticHQLaboratory_Text_ExperimentWentTooFar)
}

internal object GalacticHQLaboratory_ScientistF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHqLaboratory.GalacticHQLaboratory_Text_IFeelTooSickened)
}

internal object GalacticHQLaboratory_Machine : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHqLaboratory.GalacticHQLaboratory_Text_SomethingInGreenFluid)
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_LABORATORY`, keyed `region:bank:map:id`. */
internal val GalacticHqLaboratoryScripts: Map<String, Script> =
    mapOf(
        "3:1:241:1" to GalacticHQLaboratory_ScientistM,
        "3:1:241:2" to GalacticHQLaboratory_ScientistF,
        "3:1:241:3" to GalacticHQLaboratory_Machine,
    )
