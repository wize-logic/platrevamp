package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route203
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object Route203_Lass : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route203.FavoritePokemonAtTheTop)
}

internal object Route203_ArrowSignpostJubilifeCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route203.SignJubilifeCity)
}

internal object Route203_ArrowSignpostOreburghCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route203.SignOreburghCity)
}

internal object Route203_TrainerTipsSignpostEast : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route203.TrainerTipsEvolveCanBeStopped)
}

internal object Route203_TrainerTipsSignpostWest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route203.TrainerTipsMovesUsePowerPoints)
}

/**
 * The second rival battle, waiting on the first step out of Jubilife. He is standing four tiles
 * east of the trigger's north row and comes down to whichever of its four rows the player is on.
 *
 * Which of the three `TRAINER_RIVAL_ROUTE_203_*` teams he fights with is the starter the player
 * took, read back out of `VAR_PLAYER_STARTER` the way `GetPlayerStarterSpecies` reads it.
 */
internal object Route203_CoordEvent_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    val southward = ctx.playerY - RIVAL_ROW

    ctx.moveNpc(RIVAL, MovementStep.DELAY_16)
    ctx.moveNpc(
        RIVAL,
        *if (southward == 0) {
              List(4) { MovementStep.FAST_LEFT }
            } else {
              buildList {
                repeat(2) { add(MovementStep.FAST_LEFT) }
                repeat(southward) { add(MovementStep.FAST_DOWN) }
                repeat(2) { add(MovementStep.FAST_LEFT) }
              }
            }
            .toTypedArray())

    ctx.sayNpc(RIVAL, Route203.IGotTougher)
    val trainer =
        RIVAL_TRAINER[ctx.getVar(SinnohVars.VAR_PLAYER_STARTER)] ?: RIVAL_TRAINER.getValue(PIPLUP)
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) return

    ctx.sayNpc(RIVAL, Route203.WhatDoYouMeanILost)
    ctx.moveNpc(RIVAL, *List(10) { MovementStep.FAST_RIGHT }.toTypedArray())
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_ROUTE_203_RIVAL_STATE, 1)
  }
}

/** Script ids on `MAP_HEADER_ROUTE_203`, keyed `region:bank:map:id`. */
internal val Route203Scripts: Map<String, Script> =
    mapOf(
        "3:1:88:1" to Route203_Lass,
        "3:1:88:2" to Route203_ArrowSignpostJubilifeCity,
        "3:1:88:3" to Route203_ArrowSignpostOreburghCity,
        "3:1:88:4" to Route203_TrainerTipsSignpostEast,
        "3:1:88:5" to Route203_TrainerTipsSignpostWest,
        "3:1:88:6" to Route203_CoordEvent_Rival,
    )

/** `LOCALID_RIVAL`, the map's sixth object event, and the row he waits on. */
private const val RIVAL = 5

private const val RIVAL_ROW = 757

private const val TURTWIG = 387
private const val CHIMCHAR = 390
private const val PIPLUP = 393

/**
 * `TRAINER_RIVAL_ROUTE_203_*`, keyed by the player's starter: each entry is the team that holds the
 * one that beats it, plus the Starly he caught on the way here.
 */
private val RIVAL_TRAINER = mapOf(PIPLUP to 247, TURTWIG to 248, CHIMCHAR to 249)
