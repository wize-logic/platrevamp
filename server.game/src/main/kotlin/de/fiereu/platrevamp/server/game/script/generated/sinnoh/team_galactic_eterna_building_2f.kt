package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TeamGalacticEternaBuilding2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object TeamGalacticEternaBuilding2F_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          TeamGalacticEternaBuilding2f.TeamGalacticEternaBuilding2F_Text_WorkingToFindEnergySources)
}

internal object TeamGalacticEternaBuilding2F_GruntF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          TeamGalacticEternaBuilding2f.TeamGalacticEternaBuilding2F_Text_ResearchOnFormsOfEnergy)
}

internal object TeamGalacticEternaBuilding2F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TeamGalacticEternaBuilding2f.TeamGalacticEternaBuilding2F_Text_MakeProgressTogether)
}

/** Script ids on `MAP_HEADER_TEAM_GALACTIC_ETERNA_BUILDING_2F`, keyed `region:bank:map:id`. */
internal val TeamGalacticEternaBuilding2fScripts: Map<String, Script> =
    mapOf(
        "3:0:73:1" to TeamGalacticEternaBuilding2F_GruntM,
        "3:0:73:2" to TeamGalacticEternaBuilding2F_GruntF,
        "3:0:73:3" to TeamGalacticEternaBuilding2F_BgSign,
    )
