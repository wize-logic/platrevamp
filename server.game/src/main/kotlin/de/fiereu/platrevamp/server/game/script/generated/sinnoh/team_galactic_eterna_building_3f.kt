package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TeamGalacticEternaBuilding3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object TeamGalacticEternaBuilding3F_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          TeamGalacticEternaBuilding3f
              .TeamGalacticEternaBuilding3F_Text_OrdinaryPeopleCantUnderstand)
}

internal object TeamGalacticEternaBuilding3F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TeamGalacticEternaBuilding3f.TeamGalacticEternaBuilding3F_Text_FollowThisPath)
}

/** Script ids on `MAP_HEADER_TEAM_GALACTIC_ETERNA_BUILDING_3F`, keyed `region:bank:map:id`. */
internal val TeamGalacticEternaBuilding3fScripts: Map<String, Script> =
    mapOf(
        "3:0:74:1" to TeamGalacticEternaBuilding3F_GruntM,
        "3:0:74:2" to TeamGalacticEternaBuilding3F_BgSign,
    )
