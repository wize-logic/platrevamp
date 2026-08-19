package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.CelesticTown
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object CelesticTown_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_UNLOCKED_VS_SEEKER_LVL_2)
  }
}

internal object CelesticTown_Elder : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_DELIVERED_OLD_CHARM)) {
      ctx.say(CelesticTown.ExamineRuins)
      return
    }
    ctx.setVar(SinnohVars.VAR_CELESTIC_TOWN_ELDER_STATE, 1)
    ctx.say(CelesticTown.OddSpaceman)
  }
}

internal object CelesticTown_CoordEvent_Elder : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_LEFT),
        ELDER to listOf(MovementStep.FACE_RIGHT),
    )
    ctx.setVar(SinnohVars.VAR_CELESTIC_TOWN_ELDER_STATE, 1)
    ctx.sayNpc(ELDER, CelesticTown.OddSpaceman)
  }
}

internal object CelesticTown_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(CelesticTown.WillYouMessWithMe)) {
      ctx.say(CelesticTown.VerySmart)
      return
    }
    ctx.say(CelesticTown.YouDareOpposeUs)
    if (ctx.trainerBattle(GRUNT_TRAINER) != BattleResult.VICTORY) return
    ctx.say(CelesticTown.TooMuchToHandle)
    val facing = ctx.facingDirection
    when (facing) {
      Direction.RIGHT ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.FACE_DOWN),
              GRUNT to
                  List(2) { MovementStep.FAST_DOWN } +
                      List(3) { MovementStep.FAST_LEFT } +
                      List(7) { MovementStep.FAST_DOWN },
          )
      Direction.UP ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.FACE_LEFT, MovementStep.DELAY_8, MovementStep.FACE_DOWN),
              GRUNT to List(3) { MovementStep.FAST_LEFT } + List(9) { MovementStep.FAST_DOWN },
          )
      else ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_DOWN),
              GRUNT to List(3) { MovementStep.FAST_LEFT } + List(9) { MovementStep.FAST_DOWN },
          )
    }
    ctx.removeNpc(GRUNT)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_GRUNT_M)
    ctx.removeNpc(ELDER)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_ELDER)
    ctx.showNpcAt(ELDER, ELDER_AFTER_GRUNT_X, ELDER_AFTER_GRUNT_Y)
    val elderWalk =
        when (facing) {
          Direction.RIGHT -> List(8) { MovementStep.WALK_UP } + List(4) { MovementStep.WALK_LEFT } + MovementStep.FACE_UP
          Direction.UP -> List(8) { MovementStep.WALK_UP } + List(2) { MovementStep.WALK_LEFT }
          else -> List(8) { MovementStep.WALK_UP } + List(2) { MovementStep.WALK_LEFT } + MovementStep.FACE_UP
        }
    ctx.moveSelfAndNpcs(
        if (facing == Direction.UP) listOf(MovementStep.DELAY_16, MovementStep.DELAY_16, MovementStep.FACE_RIGHT) else emptyList(),
        ELDER to elderWalk,
    )
    ctx.sayNpc(ELDER, CelesticTown.ThatOldCharm)
    ctx.sayNpc(ELDER, CelesticTown.PlayerHandedOverCharm)
    ctx.takeItem(Items.OLD_CHARM)
    ctx.setFlag(SinnohFlags.FLAG_DELIVERED_OLD_CHARM)
    ctx.sayNpc(ELDER, CelesticTown.LookAroundRuins)
  }
}

internal object CelesticTown_OnFrame_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT),
        CYNTHIA to List(2) { MovementStep.WALK_LEFT },
    )
    ctx.sayNpc(CYNTHIA, CelesticTown.WasEverythingAllRight)
    ctx.moveNpc(CYNTHIA, MovementStep.FACE_UP)
    ctx.sayNpc(CYNTHIA, CelesticTown.ThoughtGalacticWasHarmless)
    ctx.moveNpc(CYNTHIA, MovementStep.FACE_LEFT)
    ctx.setVar(SinnohVars.VAR_CELESTIC_TOWN_STATE, 2)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_218_BLOCKADE)
    ctx.sayNpc(CYNTHIA, CelesticTown.LibraryInCanalave)
  }
}

internal object CelesticTown_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CelesticTown.LibraryInCanalave)
}

internal object CelesticTown_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CelesticTown.StudyingLocalHistory)
}

internal object CelesticTown_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CelesticTown.NoPokemonMart)
}

internal object CelesticTown_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CelesticTown.APokemonCreatedSinnoh)
}

internal object CelesticTown_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CelesticTown.MapSign)
}

internal object CelesticTown_EtchingDialga : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CelesticTown.EtchingDialga)
}

internal object CelesticTown_EtchingPalkia : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CelesticTown.EtchingPalkia)
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN`, keyed `region:bank:map:id`. */
internal val CelesticTownScripts: Map<String, Script> =
    mapOf(
        "3:1:186:1" to CelesticTown_OnTransition,
        "3:1:186:2" to CelesticTown_Elder,
        "3:1:186:3" to CelesticTown_CoordEvent_Elder,
        "3:1:186:4" to CelesticTown_GruntM,
        "3:1:186:5" to CelesticTown_OnFrame_Cynthia,
        "3:1:186:6" to CelesticTown_Cynthia,
        "3:1:186:7" to CelesticTown_ExpertM,
        "3:1:186:8" to CelesticTown_AceTrainerF,
        "3:1:186:9" to CelesticTown_NinjaBoy,
        "3:1:186:10" to CelesticTown_MapSignpost,
        "3:1:186:11" to CelesticTown_EtchingDialga,
        "3:1:186:12" to CelesticTown_EtchingPalkia,
    )

private const val GRUNT = 2
private const val ELDER = 3
private const val CYNTHIA = 4
private const val ELDER_AFTER_GRUNT_X = 466
private const val ELDER_AFTER_GRUNT_Y = 531
private const val GRUNT_TRAINER = 416
