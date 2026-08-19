package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TeamGalacticEternaBuilding1f
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** `End` and nothing else. */
internal object TeamGalacticEternaBuilding1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object TeamGalacticEternaBuilding1F_GruntM1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(TeamGalacticEternaBuilding1f.TeamGalacticEternaBuilding1F_Text_WelcomeToTeamGalactic)
}

internal object TeamGalacticEternaBuilding1F_GruntM2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(TeamGalacticEternaBuilding1f.TeamGalacticEternaBuilding1F_Text_SightsSetOnTheStars)
}

internal object TeamGalacticEternaBuilding1F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TeamGalacticEternaBuilding1f.TeamGalacticEternaBuilding1F_Text_PathLeadsToGlory)
}

internal object TeamGalacticEternaBuilding1F_Looker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          TeamGalacticEternaBuilding1f
              .TeamGalacticEternaBuilding1F_Text_InvestigationIntoTeamGalactic)
}

/**
 * The Looker in a Galactic uniform, whose whole joke is that he turns round on the spot and is a
 * different object each time: the disguised grunt and the coat are two map objects standing on the
 * same tile, swapped by the spin.
 */
internal object TeamGalacticEternaBuilding1F_OnFrame_Looker : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT),
        GRUNT_M_LOOKER to listOf(MovementStep.FACE_LEFT, MovementStep.WALK_LEFT),
    )
    ctx.sayNpc(
        GRUNT_M_LOOKER, TeamGalacticEternaBuilding1f.TeamGalacticEternaBuilding1F_Text_HelloItIsMe)

    ctx.moveNpc(GRUNT_M_LOOKER, MovementStep.FACE_UP, MovementStep.FACE_LEFT)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_TEAM_GALACTIC_ETERNA_BUILDING_1F_LOOKER)
    ctx.showNpcAt(LOOKER, SPIN_X, SPIN_Y)
    ctx.removeNpc(GRUNT_M_LOOKER)
    ctx.setFlag(SinnohFlags.FLAG_DUMMY_0x0071)
    ctx.setVar(SinnohVars.VAR_TEAM_GALACTIC_ETERNA_BUILDING_1F_STATE, 1)

    ctx.sayNpc(
        LOOKER, TeamGalacticEternaBuilding1f.TeamGalacticEternaBuilding1F_Text_FirstRateTrainer)
    ctx.moveNpc(LOOKER, MovementStep.FACE_UP, MovementStep.FACE_LEFT)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_TEAM_GALACTIC_ETERNA_BUILDING_1F_GRUNT_M_LOOKER)
    ctx.showNpcAt(GRUNT_M_LOOKER, SPIN_X, SPIN_Y)
    ctx.removeNpc(LOOKER)
  }
}

/**
 * The wall Rotom's room is behind, which needs the Secret Key from a distribution event this server
 * has never run. `CheckDistributionEvent` is therefore always false and the wall stays up.
 */
internal object TeamGalacticEternaBuilding1F_WallBlockingRotomsRoom : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_TEAM_GALACTIC_ETERNA_BUILDING_1F`, keyed `region:bank:map:id`. */
internal val TeamGalacticEternaBuilding1fScripts: Map<String, Script> =
    mapOf(
        "3:0:72:1" to TeamGalacticEternaBuilding1F_GruntM1,
        "3:0:72:2" to TeamGalacticEternaBuilding1F_GruntM2,
        "3:0:72:3" to TeamGalacticEternaBuilding1F_BgSign,
        "3:0:72:4" to TeamGalacticEternaBuilding1F_Looker,
        "3:0:72:5" to TeamGalacticEternaBuilding1F_OnFrame_Looker,
        "3:0:72:6" to TeamGalacticEternaBuilding1F_WallBlockingRotomsRoom,
        "3:0:72:7" to TeamGalacticEternaBuilding1F_OnTransition,
    )

/** `LOCALID_GRUNT_M_LOOKER` and `LOCALID_LOOKER`, which share a tile and take turns on it. */
private const val GRUNT_M_LOOKER = 4

private const val LOOKER = 5

private const val SPIN_X = 12

private const val SPIN_Y = 15
