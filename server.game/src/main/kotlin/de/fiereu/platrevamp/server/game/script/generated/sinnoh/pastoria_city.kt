package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCity
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Croagunk's 10% cameo is a GetRandom this server does not roll, so the board takes the common arm
 * and never spawns him. The rest of the placements are the story last leaving them.
 */
internal object PastoriaCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setVar(SinnohVars.VAR_PASTORIA_CITY_CROAGUNK_SCENE_STATE, 0)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_212_BLOCKADE)
    when (ctx.getVar(SinnohVars.VAR_PASTORIA_CITY_STATE)) {
      5 -> ctx.repositionNpc(RIVAL, RIVAL_AFTER_EXPLOSION_X, RIVAL_AFTER_EXPLOSION_Y)
      4 -> {
        ctx.repositionNpc(RIVAL, RIVAL_AFTER_GYM_X, RIVAL_AFTER_GYM_Y)
        ctx.repositionNpc(CRASHER_WAKE, WAKE_AFTER_GYM_X, WAKE_AFTER_GYM_Y)
      }
    }
    if (ctx.isFlagSet(SinnohFlags.FLAG_PASTORIA_CITY_GRUNT_M_MOVED_EAST)) {
      ctx.repositionNpc(GRUNT, GRUNT_EAST_X, GRUNT_EAST_Y)
    }
  }
}

internal object PastoriaCity_Collector1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCity.ImInTheMiddle)
}

internal object PastoriaCity_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCity.IStudyRarePokemon)
}

internal object PastoriaCity_Picnicker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCity.SomeTrainersPreventEvolution)
}

internal object PastoriaCity_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCity.ImVisitingTheGreatMarsh)
}

internal object PastoriaCity_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.FEN)) PastoriaCity.GymLeaderWrestles
          else PastoriaCity.GymLeaderIsAwesome)
}

internal object PastoriaCity_AceTrainerM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCity.GreatMarshKeepsWeatherCool)
}

/** The cry is the client's; the line is the same one the decomp shows. */
internal object PastoriaCity_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCity.ClefairyCry)
}

internal object PastoriaCity_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_PASTORIA_CITY_GRUNT_M_MOVED_EAST)) {
      ctx.say(PastoriaCity.PackageHasntArrived)
      return
    }
    ctx.say(PastoriaCity.StopChasingMe)
    when (ctx.facingDirection) {
      Direction.LEFT ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.FACE_DOWN, MovementStep.FACE_RIGHT),
              GRUNT to listOf(MovementStep.FAST_DOWN) + List(2) { MovementStep.FAST_RIGHT },
          )
      else -> ctx.moveNpc(GRUNT, *List(2) { MovementStep.FAST_RIGHT }.toTypedArray())
    }
    ctx.removeNpc(GRUNT)
    ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_PASTORIA_CITY_GRUNT_M)
  }
}

/**
 * She would hand a starter-mask accessory. Accessories are not a bag this server keeps, and the
 * gift line names the mask, so the after-gift Poffin talk is what she says.
 */
internal object PastoriaCity_ParasolLady : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(PastoriaCity.ICookedPoffins)
    ctx.setFlag(SinnohFlags.FLAG_RECEIVED_PASTORIA_CITY_ACCESSORY_STARTER_MASK)
  }
}

internal object PastoriaCity_Collector2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCity.ICantUseSurf)
}

internal object PastoriaCity_AceTrainerM2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCity.HaveYouBeenToPokemonMansion)
}

internal object PastoriaCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(PastoriaCity.MapSign)
}

internal object PastoriaCity_GymSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(PastoriaCity.SignPokemonGym)
}

internal object PastoriaCity_SignboardGreatMarsh : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(PastoriaCity.SignGreatMarsh)
}

internal object PastoriaCity_SignboardSafariGame : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(PastoriaCity.SignSafariGame)
}

internal object PastoriaCity_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    val state = ctx.getVar(SinnohVars.VAR_PASTORIA_CITY_STATE)
    when {
      state >= 5 -> ctx.say(PastoriaCity.WhyArentYouGone2)
      state >= 4 && ctx.facingDirection != Direction.UP -> {
        ctx.say(PastoriaCity.WhyAreYouTalkingFromThere)
        ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN)
      }
      state >= 4 -> ctx.say(PastoriaCity.CroagunksWhereItsAt)
      else -> ctx.say(PastoriaCity.MrWakeWentToVeilstone)
    }
  }
}

/**
 * The fourth rival battle, waiting on the first step toward the gym after Looker points at Fly. He
 * is shown at (595, 819) and runs south then west onto the trigger at (589, 828).
 *
 * Which of the three `TRAINER_RIVAL_PASTORIA_CITY_*` teams he fights with is the starter the player
 * took, read back out of `VAR_PLAYER_STARTER` the way `GetPlayerStarterSpecies` reads it.
 */
internal object PastoriaCity_CoordEvent_RivalBattle : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_RIVAL)
    ctx.showNpcAt(RIVAL, RIVAL_BATTLE_ENTER_X, RIVAL_BATTLE_ENTER_Y)
    ctx.moveNpc(RIVAL, *List(9) { MovementStep.FAST_DOWN }.toTypedArray())
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_16, MovementStep.DELAY_16, MovementStep.FACE_RIGHT),
        RIVAL to List(4) { MovementStep.FAST_LEFT },
    )
    ctx.sayNpc(RIVAL, PastoriaCity.IllTestYou)
    ctx.moveNpc(RIVAL, MovementStep.WALK_LEFT)
    val trainer =
        RIVAL_TRAINER[ctx.getVar(SinnohVars.VAR_PLAYER_STARTER)] ?: RIVAL_TRAINER.getValue(PIPLUP)
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_RIVAL)
      return
    }
    ctx.sayNpc(RIVAL, PastoriaCity.YouDidGetTougher)
    ctx.moveNpc(
        RIVAL,
        *(List(5) { MovementStep.FAST_RIGHT } + List(9) { MovementStep.FAST_UP }).toTypedArray())
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_PASTORIA_CITY_STATE, 2)
  }
}

/**
 * Leaving the gym after the Fen Badge. The door animation is the client's. Rival and Wake then
 * stand at the Great Marsh gate rather than on the gym doorstep.
 */
internal object PastoriaCity_OnFrame_ExitGym : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_RIVAL)
    ctx.showNpcAt(RIVAL, RIVAL_BATTLE_ENTER_X, RIVAL_BATTLE_ENTER_Y)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_16, MovementStep.DELAY_16, MovementStep.FACE_RIGHT),
        RIVAL to List(9) { MovementStep.FAST_DOWN } + List(5) { MovementStep.FAST_LEFT },
    )
    ctx.sayNpc(RIVAL, PastoriaCity.YouGotTheGymBadge)
    ctx.moveSelf(MovementStep.FACE_UP, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.WALK_DOWN, MovementStep.FACE_UP)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_CRASHER_WAKE)
    ctx.showNpcAt(CRASHER_WAKE, WAKE_GYM_DOOR_X, WAKE_GYM_DOOR_Y)
    ctx.moveNpc(CRASHER_WAKE, MovementStep.WALK_DOWN)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_GYM_CRASHER_WAKE)
    ctx.moveNpc(CRASHER_WAKE, MovementStep.FACE_RIGHT, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_DOWN)
    ctx.sayNpc(CRASHER_WAKE, PastoriaCity.WhatsThisRacket)
    ctx.sayNpc(RIVAL, PastoriaCity.OhMaster)
    ctx.moveNpc(CRASHER_WAKE, MovementStep.FACE_RIGHT)
    ctx.sayNpc(CRASHER_WAKE, PastoriaCity.ListenKid)
    ctx.moveNpc(CRASHER_WAKE, MovementStep.FACE_DOWN)
    ctx.sayNpc(CRASHER_WAKE, PastoriaCity.YouDontNeedMe)
    ctx.sayNpc(RIVAL, PastoriaCity.TheresTroubleBrewing)
    ctx.moveNpc(CRASHER_WAKE, MovementStep.FACE_RIGHT)
    ctx.sayNpc(CRASHER_WAKE, PastoriaCity.NoOneMessesWithPastoria)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
        RIVAL to listOf(MovementStep.FAST_DOWN, MovementStep.WALK_IN_PLACE_FAST_RIGHT),
        CRASHER_WAKE to List(6) { MovementStep.FAST_RIGHT } + List(8) { MovementStep.FAST_UP },
    )
    ctx.sayNpc(RIVAL, PastoriaCity.HeyMasterWait)
    ctx.moveNpc(
        RIVAL,
        *(List(5) { MovementStep.FAST_RIGHT } + List(8) { MovementStep.FAST_UP }).toTypedArray())
    ctx.removeNpc(CRASHER_WAKE)
    ctx.removeNpc(RIVAL)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_CRASHER_WAKE)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_RIVAL)
    ctx.showNpcAt(CRASHER_WAKE, WAKE_AFTER_GYM_X, WAKE_AFTER_GYM_Y)
    ctx.showNpcAt(RIVAL, RIVAL_AFTER_GYM_X, RIVAL_AFTER_GYM_Y)
    ctx.setVar(SinnohVars.VAR_PASTORIA_CITY_STATE, 4)
  }
}

/** Talking to Wake at the marsh gate runs the same explosion as walking the coordinate trigger. */
internal object PastoriaCity_CrasherWake : Script {
  override suspend fun run(ctx: ScriptContext) = runExplosion(ctx, fromTalk = true)
}

internal object PastoriaCity_CoordEvent_Bomb : Script {
  override suspend fun run(ctx: ScriptContext) = runExplosion(ctx, fromTalk = false)
}

internal object PastoriaCity_CoordEvent_BlockGreatMarsh : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT),
        RIVAL to listOf(MovementStep.FACE_LEFT),
    )
    ctx.sayNpc(RIVAL, PastoriaCity.WhyArentYouGone)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_DOWN),
        RIVAL to listOf(MovementStep.WALK_LEFT, MovementStep.WALK_RIGHT, MovementStep.FACE_UP),
    )
  }
}

/**
 * The Croagunk cameo is a 10% GetRandom. There is no random primitive, so the board never rolls and
 * the scene never plays; OnTransition already cleared the var so the next arrival can try again
 * until the Fen Badge blocks it.
 */
internal object PastoriaCity_CoordEvent_FaceBoard : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_BLOCK_PASTORIA_CITY_CROAGUNK_EVENT)) return
    ctx.setVar(SinnohVars.VAR_PASTORIA_CITY_CROAGUNK_SCENE_STATE, 1)
  }
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY`, keyed `region:bank:map:id`. */
internal val PastoriaCityScripts: Map<String, Script> =
    mapOf(
        "3:0:120:1" to PastoriaCity_OnTransition,
        "3:0:120:2" to PastoriaCity_Collector1,
        "3:0:120:3" to PastoriaCity_ScientistM,
        "3:0:120:4" to PastoriaCity_Picnicker,
        "3:0:120:5" to PastoriaCity_Beauty,
        "3:0:120:6" to PastoriaCity_BlackBelt,
        "3:0:120:7" to PastoriaCity_AceTrainerM1,
        "3:0:120:8" to PastoriaCity_Clefairy,
        "3:0:120:9" to PastoriaCity_GruntM,
        "3:0:120:10" to PastoriaCity_ParasolLady,
        "3:0:120:11" to PastoriaCity_Collector2,
        "3:0:120:12" to PastoriaCity_AceTrainerM2,
        "3:0:120:13" to PastoriaCity_MapSignpost,
        "3:0:120:14" to PastoriaCity_GymSignpost,
        "3:0:120:15" to PastoriaCity_SignboardGreatMarsh,
        "3:0:120:16" to PastoriaCity_SignboardSafariGame,
        "3:0:120:17" to PastoriaCity_Rival,
        "3:0:120:18" to PastoriaCity_CoordEvent_RivalBattle,
        "3:0:120:19" to PastoriaCity_OnFrame_ExitGym,
        "3:0:120:20" to PastoriaCity_CrasherWake,
        "3:0:120:21" to PastoriaCity_CoordEvent_Bomb,
        "3:0:120:22" to PastoriaCity_CoordEvent_BlockGreatMarsh,
        "3:0:120:23" to PastoriaCity_CoordEvent_FaceBoard,
    )

private const val GRUNT = 21
private const val RIVAL = 26
private const val CRASHER_WAKE = 27

private const val RIVAL_BATTLE_ENTER_X = 595
private const val RIVAL_BATTLE_ENTER_Y = 819
private const val WAKE_GYM_DOOR_X = 589
private const val WAKE_GYM_DOOR_Y = 827
private const val RIVAL_AFTER_GYM_X = 608
private const val RIVAL_AFTER_GYM_Y = 814
private const val WAKE_AFTER_GYM_X = 611
private const val WAKE_AFTER_GYM_Y = 810
private const val RIVAL_AFTER_EXPLOSION_X = 611
private const val RIVAL_AFTER_EXPLOSION_Y = 810
private const val GRUNT_EAST_X = 637
private const val GRUNT_EAST_Y = 812
private const val GRUNT_EXIT_X = 610
private const val GRUNT_EXIT_Y = 808

private const val TURTWIG = 387
private const val CHIMCHAR = 390
private const val PIPLUP = 393

/** `TRAINER_RIVAL_PASTORIA_CITY_*`, keyed by the player's starter. */
private val RIVAL_TRAINER = mapOf(PIPLUP to 473, TURTWIG to 474, CHIMCHAR to 475)

private suspend fun runExplosion(ctx: ScriptContext, fromTalk: Boolean) {
  ctx.moveNpc(RIVAL, *List(3) { MovementStep.FAST_UP }.toTypedArray(), MovementStep.FAST_RIGHT)
  ctx.sayNpc(RIVAL, PastoriaCity.DontForgetImHere)
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.FACE_UP),
      CRASHER_WAKE to listOf(MovementStep.FACE_UP),
  )
  ctx.sayNpc(CRASHER_WAKE, PastoriaCity.WheresThisGalac)
  ctx.moveNpc(RIVAL, MovementStep.FACE_UP)
  ctx.sayNpc(CRASHER_WAKE, PastoriaCity.BigExplosion)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_GRUNT_M)
  ctx.showNpcAt(GRUNT, GRUNT_EXIT_X, GRUNT_EXIT_Y)

  if (fromTalk) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        CRASHER_WAKE to listOf(MovementStep.FACE_DOWN),
        RIVAL to listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        GRUNT to List(4) { MovementStep.FAST_DOWN },
    )
  } else {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FAST_DOWN, MovementStep.FAST_RIGHT, MovementStep.FACE_DOWN),
        CRASHER_WAKE to listOf(MovementStep.FACE_DOWN),
        RIVAL to listOf(MovementStep.FACE_DOWN),
        GRUNT to List(4) { MovementStep.FAST_DOWN },
    )
  }

  ctx.sayNpc(GRUNT, PastoriaCity.ThatWasRough)
  ctx.moveNpc(CRASHER_WAKE, MovementStep.FACE_DOWN)
  ctx.sayNpc(CRASHER_WAKE, PastoriaCity.WhatveYouDone)
  ctx.moveNpc(GRUNT, MovementStep.FACE_UP)
  ctx.sayNpc(GRUNT, PastoriaCity.IPushedTheButton)
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
      CRASHER_WAKE to listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
      RIVAL to listOf(MovementStep.FACE_RIGHT),
      GRUNT to List(12) { MovementStep.FAST_RIGHT },
  )
  ctx.removeNpc(GRUNT)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_GRUNT_M)
  ctx.showNpcAt(GRUNT, GRUNT_EAST_X, GRUNT_EAST_Y)
  ctx.sayNpc(CRASHER_WAKE, PastoriaCity.GreatMarshIsInvaluable)
  ctx.moveSelfAndNpcs(
      listOf(if (fromTalk && ctx.playerX == 612) MovementStep.FACE_LEFT else MovementStep.FACE_UP),
      CRASHER_WAKE to listOf(MovementStep.FACE_DOWN),
  )
  ctx.sayNpc(CRASHER_WAKE, PastoriaCity.DoNotFollowMe)
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
      CRASHER_WAKE to List(2) { MovementStep.WALK_UP },
  )
  ctx.removeNpc(CRASHER_WAKE)
  ctx.setFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_CRASHER_WAKE)
  when (ctx.playerX) {
    611 ->
        ctx.moveNpc(
            RIVAL, MovementStep.FAST_RIGHT, MovementStep.FAST_UP, MovementStep.FAST_RIGHT, MovementStep.FACE_UP)
    else -> ctx.moveNpc(RIVAL, MovementStep.FAST_RIGHT, MovementStep.FAST_RIGHT, MovementStep.FAST_UP)
  }
  ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GALACTIC_WAREHOUSE_LOOKER)
  ctx.setVar(SinnohVars.VAR_PASTORIA_CITY_STATE, 5)
  ctx.setFlag(SinnohFlags.FLAG_PASTORIA_CITY_GRUNT_M_MOVED_EAST)
  ctx.sayNpc(RIVAL, PastoriaCity.GoAfterThatGoon)
}
