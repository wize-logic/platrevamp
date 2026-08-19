package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ValleyWindworksOutside
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.server.game.script.Weekday
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The Drifloon on the doorstep, which is only there on a Friday after the building is cleared, and
 * only until it is beaten.
 *
 * The locked door is [de.fiereu.platrevamp.server.game.services.MapEventLayout]: without
 * [SinnohFlags.FLAG_UNLOCKED_VALLEY_WINDWORKS_DOOR] the warp sits at (243, 650) and the sign keeps
 * the tile; with it the sign moves off and the warp answers. [ValleyWindworksOutside_Door] sets
 * that flag. The Drifloon is Friday after the building is cleared, until it is beaten.
 */
internal object ValleyWindworksOutside_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE) == 2) {
      ctx.setVar(SinnohVars.VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE, 3)
    }
    val showDrifloon =
        ctx.getVar(SinnohVars.VAR_VALLEY_WINDWORKS_STATE) >= 2 &&
            !ctx.isFlagSet(SinnohFlags.FLAG_DAILY_WON_AGAINST_VALLEY_WINDWORKS_OUTSIDE_DRIFLOON) &&
            ctx.dayOfWeek() == Weekday.FRIDAY
    if (showDrifloon) {
      ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALLEY_WINDWORKS_OUTSIDE_DRIFLOON)
    } else {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_VALLEY_WINDWORKS_OUTSIDE_DRIFLOON)
    }
  }
}

/** `End` and nothing else. */
internal object ValleyWindworksOutside_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** The door swap is MapEventLayout; OnLoad does not run it. */
internal object ValleyWindworksOutside_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** The grunt on the doorstep, who fights and then locks himself inside. */
internal object ValleyWindworksOutside_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(ValleyWindworksOutside.BattleMeForIt)
    if (ctx.trainerBattle(GRUNT_TRAINER) != BattleResult.VICTORY) return
    ctx.say(ValleyWindworksOutside.GettingOwnedBySomeKid)
    ctx.moveNpc(GRUNT_M, MovementStep.FACE_UP, MovementStep.WALK_UP, MovementStep.SET_INVISIBLE)
    ctx.sign(ValleyWindworksOutside.Kerchunk)
    ctx.removeNpc(GRUNT_M)
  }
}

/** The locked door, and what the Works Key from Floaroma Meadow is for. */
internal object ValleyWindworksOutside_Door : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_OBTAINED_FLOAROMA_MEADOW_WORKS_KEY)) {
      ctx.sign(ValleyWindworksOutside.ItsLockedFromInside)
      return
    }
    if (!ctx.askYesNo(ValleyWindworksOutside.UseTheWorksKey)) return
    ctx.setFlag(SinnohFlags.FLAG_UNLOCKED_VALLEY_WINDWORKS_DOOR)
    ctx.sign(ValleyWindworksOutside.KerchunkTheDoorOpened)
  }
}

internal object ValleyWindworksOutside_SignboardValleyWindworks : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(ValleyWindworksOutside.SignValleyWindworks)
}

/**
 * The Friday Drifloon. `StartLegendaryBattle` is a wild battle that cannot be fled, which this
 * server runs as an ordinary scripted encounter.
 */
internal object ValleyWindworksOutside_Drifloon : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(ValleyWindworksOutside.DrifloonCry)
    if (ctx.battle(DRIFLOON, DRIFLOON_LEVEL) != BattleResult.VICTORY) return
    ctx.setFlag(SinnohFlags.FLAG_DAILY_WON_AGAINST_VALLEY_WINDWORKS_OUTSIDE_DRIFLOON)
  }
}

/**
 * The Looker outside the door once the building is clear: he goes in, comes out, and says where the
 * hideout is. The two minutes he spends inside are `WaitTime`, which is the client's beat.
 */
internal object ValleyWindworksOutside_OnFrame_Looker : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_LEFT),
        LOOKER to listOf(MovementStep.FACE_RIGHT, MovementStep.DELAY_16, MovementStep.WALK_RIGHT),
    )
    ctx.sayNpc(LOOKER, ValleyWindworksOutside.IShallInvestigateInside)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_LEFT),
        LOOKER to
            listOf(
                MovementStep.WALK_RIGHT,
                MovementStep.WALK_UP,
                MovementStep.WALK_UP,
                MovementStep.WALK_UP,
                MovementStep.SET_INVISIBLE,
            ),
    )
    ctx.moveNpc(
        LOOKER,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_DOWN,
        MovementStep.FACE_DOWN,
    )
    ctx.sayNpc(LOOKER, ValleyWindworksOutside.HideoutIsInEternaCity)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        LOOKER to List(8) { MovementStep.WALK_DOWN },
    )
    ctx.removeNpc(LOOKER)
    ctx.setVar(SinnohVars.VAR_VALLEY_WINDWORKS_LOOKER_STATE, 2)
  }
}

/** Script ids on `MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE`, keyed `region:bank:map:id`. */
internal val ValleyWindworksOutsideScripts: Map<String, Script> =
    mapOf(
        "3:0:200:1" to ValleyWindworksOutside_OnTransition,
        "3:0:200:2" to ValleyWindworksOutside_OnLoad,
        "3:0:200:3" to ValleyWindworksOutside_GruntM,
        "3:0:200:4" to ValleyWindworksOutside_Door,
        "3:0:200:5" to ValleyWindworksOutside_SignboardValleyWindworks,
        "3:0:200:6" to ValleyWindworksOutside_Drifloon,
        "3:0:200:7" to ValleyWindworksOutside_OnResume,
        "3:0:200:8" to ValleyWindworksOutside_OnFrame_Looker,
    )

/** The map's object events, in the order its table lists them. */
private const val GRUNT_M = 0

private const val LOOKER = 6

/** `TRAINER_GALACTIC_GRUNT_VALLEY_WINDWORKS_1`. */
private const val GRUNT_TRAINER = 843

private const val DRIFLOON = 425

private const val DRIFLOON_LEVEL = 15
