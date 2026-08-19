package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ValleyWindworksBuilding
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object ValleyWindworksBuilding_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_VALLEY_WINDWORKS)
    if (ctx.getVar(SinnohVars.VAR_VALLEY_WINDWORKS_STATE) >= 2) {
      ctx.repositionNpc(LITTLE_GIRL, 21, 5)
      ctx.repositionNpc(SCIENTIST_PAPA, 18, 4)
    }
  }
}

/** The grunt inside the door, who runs off to fetch his commander the moment the player is in. */
internal object ValleyWindworksBuilding_OnFrame_FirstEntry : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GALACTIC_GRUNT_1, MovementStep.FACE_DOWN)
    ctx.sayNpc(GALACTIC_GRUNT_1, ValleyWindworksBuilding.GotToAlertCommander)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
        GALACTIC_GRUNT_1 to List(8) { MovementStep.FAST_UP },
    )
    ctx.removeNpc(GALACTIC_GRUNT_1)
    ctx.setVar(SinnohVars.VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE, 1)
  }
}

internal object ValleyWindworksBuilding_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ValleyWindworksBuilding.CommanderWillSmooshYou)
}

/**
 * Commander Mars at the back of the works, and the second badge's road opening behind her: beating
 * her clears Team Galactic off Route 205 and reunites the engineer with his daughter.
 */
internal object ValleyWindworksBuilding_CoordEvent_Mars : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(
        MARS,
        *(if (ctx.playerY == MARS_NORTH_ROW) listOf(MovementStep.FACE_LEFT, MovementStep.WALK_DOWN)
            else listOf(MovementStep.FACE_LEFT))
            .toTypedArray())
    ctx.say(ValleyWindworksBuilding.LetsHaveABattle)
    if (ctx.trainerBattle(MARS_TRAINER) != BattleResult.VICTORY) return

    ctx.say(ValleyWindworksBuilding.IMessedThatOneUp)
    ctx.moveNpc(CHARON, MovementStep.FACE_DOWN)
    ctx.say(ValleyWindworksBuilding.LoseToAChild)
    ctx.moveNpc(MARS, MovementStep.FACE_UP)
    ctx.say(ValleyWindworksBuilding.WillYouShutIt)
    ctx.moveNpc(MARS, MovementStep.FACE_LEFT)
    ctx.say(ValleyWindworksBuilding.LeaveForTheTimeBeing)

    ctx.removeNpc(MARS)
    ctx.removeNpc(CHARON)
    ctx.removeNpc(GRUNT_M)
    ctx.removeNpc(GALACTIC_GRUNT_2)
    ctx.removeNpc(GALACTIC_GRUNT_3)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_205_SOUTH_GRUNTS)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_205_SOUTH_YOUNGSTER)
    ctx.setVar(SinnohVars.VAR_VALLEY_WINDWORKS_STATE, 2)
    ctx.setFlag(SinnohFlags.FLAG_DAILY_WON_AGAINST_VALLEY_WINDWORKS_OUTSIDE_DRIFLOON)

    theEngineerAndHisDaughter(ctx)
  }
}

/** She has been on Route 205 waiting for him since the works were taken. */
private suspend fun theEngineerAndHisDaughter(ctx: ScriptContext) {
  ctx.moveNpc(SCIENTIST_PAPA, *List(3) { MovementStep.WALK_DOWN }.toTypedArray())
  ctx.sayNpc(SCIENTIST_PAPA, ValleyWindworksBuilding.FinallySeeMyDaughterAgain)

  ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_205_SOUTH_LITTLE_GIRL)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALLEY_WINDWORKS_BUILDING_LITTLE_GIRL)
  ctx.showNpc(LITTLE_GIRL)
  ctx.moveNpcs(
      LITTLE_GIRL to List(3) { MovementStep.WALK_RIGHT } + MovementStep.FACE_LEFT,
      SCIENTIST_PAPA to listOf(MovementStep.FACE_DOWN),
  )
  ctx.sayNpc(LITTLE_GIRL, ValleyWindworksBuilding.YuckPapaYoureStinky)
  ctx.moveNpc(SCIENTIST_PAPA, MovementStep.FACE_DOWN)
  ctx.sayNpc(SCIENTIST_PAPA, ValleyWindworksBuilding.SorryWorkingNonstop)
  ctx.sayNpc(SCIENTIST_PAPA, ValleyWindworksBuilding.BalloonPokemonWillVisitAgain)

  ctx.setVar(SinnohVars.VAR_VALLEY_WINDWORKS_LOOKER_STATE, 1)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALLEY_WINDWORKS_OUTSIDE_LOOKER)
  ctx.setVar(SinnohVars.VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE, 2)
  ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_VALLEY_WINDWORKS_BUILDING)
}

internal object ValleyWindworksBuilding_ScientistPapa : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.getVar(SinnohVars.VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE) >= WORKS_RUNNING)
              ValleyWindworksBuilding.ValleyWindworksUsesTurbines
          else ValleyWindworksBuilding.BalloonPokemonOnDayOfWeek)
}

internal object ValleyWindworksBuilding_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.getVar(SinnohVars.VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE) >= WORKS_RUNNING)
              ValleyWindworksBuilding.BlowBalloonPokemonAway
          else ValleyWindworksBuilding.BalloonPokemonWillVisitAgain)
}

/** Both terminals show the same screen, so both entries are the same script. */
internal object ValleyWindworksBuilding_PC : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          if (ctx.getVar(SinnohVars.VAR_EXITED_DISTORTION_WORLD_STATE) >= 2)
              ValleyWindworksBuilding.PCScreenFilledWithNumbers
          else ValleyWindworksBuilding.BringersAndTargetsTeamGalactic)
}

/** Script ids on `MAP_HEADER_VALLEY_WINDWORKS_BUILDING`, keyed `region:bank:map:id`. */
internal val ValleyWindworksBuildingScripts: Map<String, Script> =
    mapOf(
        "3:0:201:1" to ValleyWindworksBuilding_OnTransition,
        "3:0:201:2" to ValleyWindworksBuilding_OnFrame_FirstEntry,
        "3:0:201:3" to ValleyWindworksBuilding_GruntM,
        "3:0:201:4" to ValleyWindworksBuilding_CoordEvent_Mars,
        "3:0:201:5" to ValleyWindworksBuilding_ScientistPapa,
        "3:0:201:6" to ValleyWindworksBuilding_Twin,
        "3:0:201:7" to ValleyWindworksBuilding_PC,
        "3:0:201:8" to ValleyWindworksBuilding_PC,
    )

/** The map's object events, in the order its table lists them. */
private const val GALACTIC_GRUNT_1 = 0

private const val MARS = 1

private const val SCIENTIST_PAPA = 2

private const val GALACTIC_GRUNT_2 = 3

private const val GALACTIC_GRUNT_3 = 4

private const val LITTLE_GIRL = 5

private const val GRUNT_M = 6

private const val CHARON = 7

/** The trigger is two rows tall; from the north one she takes a step down first. */
private const val MARS_NORTH_ROW = 6

/** `VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE` once the turbines are turning again. */
private const val WORKS_RUNNING = 3

/** `TRAINER_COMMANDER_MARS_VALLEY_WINDWORKS`. */
private const val MARS_TRAINER = 295
