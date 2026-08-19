package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route209GateToHearthomeCity
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object Route209GateToHearthomeCity_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route209GateToHearthomeCity.WreckedStonePillar)
}

/**
 * The third rival battle, waiting in the gate out of Hearthome after Fantina. He is standing at
 * (8, 7) and walks west onto whichever of the trigger's five rows the player is on.
 *
 * Which of the three `TRAINER_RIVAL_ROUTE_209_*` teams he fights with is the starter the player
 * took, read back out of `VAR_PLAYER_STARTER` the way `GetPlayerStarterSpecies` reads it.
 */
internal object Route209GateToHearthomeCity_CoordEvent_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(RIVAL, MovementStep.DELAY_8, MovementStep.DELAY_8)
    ctx.moveNpc(RIVAL, *walkToPlayer(ctx.playerY).toTypedArray())
    ctx.sayNpc(RIVAL, Route209GateToHearthomeCity.LetsGetTheShowStarted)
    val trainer =
        RIVAL_TRAINER[ctx.getVar(SinnohVars.VAR_PLAYER_STARTER)] ?: RIVAL_TRAINER.getValue(PIPLUP)
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) return

    ctx.sayNpc(RIVAL, Route209GateToHearthomeCity.MyStrategyDoesntWork)
    ctx.moveNpc(RIVAL, *leaveFrom(ctx.playerY).toTypedArray())
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_ROUTE_209_GATE_TO_HEARTHOME_CITY_STATE, 2)
  }
}

/** Script ids on `MAP_HEADER_ROUTE_209_GATE_TO_HEARTHOME_CITY`, keyed `region:bank:map:id`. */
internal val Route209GateToHearthomeCityScripts: Map<String, Script> =
    mapOf(
        "3:0:110:1" to Route209GateToHearthomeCity_BattleGirl,
        "3:0:110:2" to Route209GateToHearthomeCity_CoordEvent_Rival,
    )

/** `LOCALID_RIVAL`, the map's second object event, waiting at z=7. */
private const val RIVAL = 1

private const val RIVAL_ROW = 7

private const val TURTWIG = 387
private const val CHIMCHAR = 390
private const val PIPLUP = 393

/**
 * `TRAINER_RIVAL_ROUTE_209_*`, keyed by the player's starter: each entry is the team that holds the
 * one that beats it.
 */
private val RIVAL_TRAINER = mapOf(PIPLUP to 470, TURTWIG to 471, CHIMCHAR to 472)

private fun walkToPlayer(row: Int): List<MovementStep> {
  val north = RIVAL_ROW - row
  return buildList {
    repeat(2) { add(MovementStep.FAST_LEFT) }
    when {
      north > 0 -> {
        repeat(north) { add(MovementStep.FAST_UP) }
        add(MovementStep.WALK_IN_PLACE_FAST_LEFT)
      }
      north < 0 -> {
        repeat(-north) { add(MovementStep.FAST_DOWN) }
        add(MovementStep.WALK_IN_PLACE_FAST_LEFT)
      }
    }
  }
}

private fun leaveFrom(row: Int): List<MovementStep> {
  val north = RIVAL_ROW - row
  return buildList {
    repeat(2) { add(MovementStep.FAST_RIGHT) }
    when {
      north > 0 -> repeat(north) { add(MovementStep.FAST_DOWN) }
      north < 0 -> repeat(-north) { add(MovementStep.FAST_UP) }
    }
    repeat(2) { add(MovementStep.FAST_RIGHT) }
  }
}
