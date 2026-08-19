package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SpearPillar
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Counterpart Dawn/Lucas graphics are an object-event gfx var this server does not write. Hall of
 * Origin wants the National Dex, the Azure Flute and a distribution event; a player who has none of
 * them never opens it.
 */
internal object SpearPillar_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_SPEAR_PILLAR)
    val state = ctx.getVar(SinnohVars.VAR_SPEAR_PILLAR_STATE)
    if (state in 0..3) ctx.setFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_RIVAL)
  }
}

internal object SpearPillar_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * The two Galactic grunts at the foot of the pillar. The decomp's `StartTrainerBattle` names both
 * at once (the player's two leads against two trainers) and refuses a party with only one live
 * Pokémon. Both are one trainer against one party here, fought one after the other, so one live
 * Pokémon is enough and `CheckHasTwoAliveMons` is not asked.
 */
internal object SpearPillar_CoordEvent_Grunts : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpcs(
        GRUNT_F to listOf(MovementStep.FACE_RIGHT),
        GRUNT_M to listOf(MovementStep.FACE_LEFT),
    )
    ctx.say(SpearPillar.TakeYouDown)
    if (ctx.trainerBattle(GRUNT_TRAINER_1) != BattleResult.VICTORY) return
    if (ctx.trainerBattle(GRUNT_TRAINER_2) != BattleResult.VICTORY) return
    ctx.setVar(SinnohVars.VAR_SPEAR_PILLAR_STATE, 1)
    ctx.say(SpearPillar.WeLetYouPass)
  }
}

/**
 * Cyrus opens the Distortion World. The camera pan, the Dialga/Palkia scene and
 * the fade are refused (`SCRIPTS.md`); the words and the warp are ours. The
 * decomp then waits on `ScrCmd_20D` before the flags below and the warp to Spear
 * Pillar Distorted.
 */
internal object SpearPillar_Cyrus : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.FACE_UP)
    ctx.say(SpearPillar.EverythingIsReady)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_GRUNTS)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_MARS_JUPITER)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_CYRUS)
    ctx.setVar(SinnohVars.VAR_SPEAR_PILLAR_STATE, 3)
    ctx.setFlag(SinnohFlags.FLAG_UNLOCKED_VS_SEEKER_LVL_3)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_DISTORTED_TEAM_GALACTIC)
    ctx.setFlag(SinnohFlags.FLAG_SPEAR_PILLAR_IS_DISTORTED)
    ctx.setVar(SinnohVars.VAR_SPEAR_PILLAR_DISTORTED_STATE, 1)
    ctx.setSpeciesSeen(DIALGA)
    ctx.setSpeciesSeen(PALKIA)
    ctx.warp(
        DistortionWorld.REGION,
        DistortionWorld.SPEAR_PILLAR_DISTORTED_BANK,
        DistortionWorld.SPEAR_PILLAR_DISTORTED_MAP,
        SPEAR_PILLAR_DISTORTED_ENTRY_X,
        SPEAR_PILLAR_DISTORTED_ENTRY_Y,
        DistortionWorld.NORTH,
    )
  }
}

/**
 * Mars and Jupiter, with the rival running in to help. The decomp's `StartTagBattle` puts the rival
 * beside the player against both commanders at once. Both commanders are fought one after the
 * other here, with nobody helping: the words either side are the decomp's and
 * `VAR_SPEAR_PILLAR_STATE` still becomes 2. The decomp then `GoTo`s Cyrus; that scene is
 * [SpearPillar_Cyrus].
 */
internal object SpearPillar_CoordEvent_MarsJupiter : Script {
  override suspend fun run(ctx: ScriptContext) {
    walkMarsJupiterToPlayer(ctx)
    ctx.say(SpearPillar.GoThroughMeFirst)
    ctx.say(SpearPillar.IllBeNext)
    rivalEnter(ctx)
    ctx.say(SpearPillar.DontPartyWithoutMe)
    ctx.say(SpearPillar.Huh)
    ctx.say(SpearPillar.ImHereForRevenge)
    ctx.say(SpearPillar.LetsBattleTwoOnTwo)
    if (ctx.trainerBattle(MARS_TRAINER) != BattleResult.VICTORY) return
    if (ctx.trainerBattle(JUPITER_TRAINER) != BattleResult.VICTORY) return
    playerRivalFaceEachOther(ctx)
    ctx.say(SpearPillar.IllHelpYou)
    ctx.healParty()
    ctx.say(SpearPillar.FullyHealedPokemon)
    ctx.say(SpearPillar.ItsYourShowNow)
    ctx.moveSelf(MovementStep.FACE_DOWN)
    ctx.moveNpc(RIVAL, *List(8) { MovementStep.FAST_DOWN }.toTypedArray())
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_SPEAR_PILLAR_STATE, 2)
  }
}

internal object SpearPillar_Grunts : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SpearPillar.WeLetYouPass)
}

internal object SpearPillar_Jupiter : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SpearPillar.BeQuietAndWatch)
}

internal object SpearPillar_Mars : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SpearPillar.SurprisedYouMadeIt)
}

/** Script ids on `MAP_HEADER_SPEAR_PILLAR`, keyed `region:bank:map:id`. */
internal val SpearPillarScripts: Map<String, Script> =
    mapOf(
        "3:0:220:1" to SpearPillar_OnTransition,
        "3:0:220:2" to SpearPillar_OnLoad,
        "3:0:220:3" to SpearPillar_CoordEvent_Grunts,
        "3:0:220:4" to SpearPillar_Cyrus,
        "3:0:220:5" to SpearPillar_CoordEvent_MarsJupiter,
        "3:0:220:6" to SpearPillar_Grunts,
        "3:0:220:7" to SpearPillar_Jupiter,
        "3:0:220:8" to SpearPillar_Mars,
    )

private suspend fun walkMarsJupiterToPlayer(ctx: ScriptContext) {
  when (ctx.playerX) {
    PLAYER_WEST_X -> {
      ctx.moveSelf(MovementStep.FACE_LEFT)
      ctx.moveNpcs(
          JUPITER to listOf(MovementStep.FACE_RIGHT),
          MARS to listOf(MovementStep.WALK_LEFT),
      )
    }
    PLAYER_MID_X -> {
      ctx.moveSelf(MovementStep.FACE_RIGHT)
      ctx.moveNpcs(
          JUPITER to listOf(MovementStep.FACE_RIGHT),
          MARS to listOf(MovementStep.WALK_LEFT),
      )
    }
    else -> {
      ctx.moveSelf(MovementStep.FACE_RIGHT)
      ctx.moveNpcs(
          JUPITER to listOf(MovementStep.WALK_RIGHT),
          MARS to listOf(MovementStep.FACE_LEFT),
      )
    }
  }
}

private suspend fun rivalEnter(ctx: ScriptContext) {
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_RIVAL)
  val (x, facing) =
      when (ctx.playerX) {
        PLAYER_WEST_X -> RIVAL_ENTER_EAST_X to MovementStep.FACE_RIGHT
        PLAYER_MID_X -> RIVAL_ENTER_WEST_X to MovementStep.FACE_LEFT
        else -> RIVAL_ENTER_EAST_X to MovementStep.FACE_LEFT
      }
  ctx.showNpcAt(RIVAL, x, RIVAL_ENTER_Y)
  ctx.moveNpc(RIVAL, *(List(8) { MovementStep.FAST_UP } + facing).toTypedArray())
}

private suspend fun playerRivalFaceEachOther(ctx: ScriptContext) {
  if (ctx.playerX == PLAYER_WEST_X) {
    ctx.moveSelf(MovementStep.FACE_RIGHT)
    ctx.moveNpc(RIVAL, MovementStep.FACE_LEFT)
  } else {
    ctx.moveSelf(MovementStep.FACE_LEFT)
    ctx.moveNpc(RIVAL, MovementStep.FACE_RIGHT)
  }
}

/** `LOCALID_GRUNT_F`, `LOCALID_MARS`, `LOCALID_GRUNT_M`, `LOCALID_JUPITER`, `LOCALID_RIVAL`. */
private const val GRUNT_F = 0
private const val MARS = 2
private const val GRUNT_M = 3
private const val JUPITER = 4
private const val RIVAL = 5

/** `TRAINER_GALACTIC_GRUNT_SPEAR_PILLAR_1` / `_2` and the two commanders. */
private const val GRUNT_TRAINER_1 = 521
private const val GRUNT_TRAINER_2 = 527
private const val MARS_TRAINER = 528
private const val JUPITER_TRAINER = 407

private const val PLAYER_WEST_X = 30
private const val PLAYER_MID_X = 31
private const val RIVAL_ENTER_WEST_X = 30
private const val RIVAL_ENTER_EAST_X = 31
private const val RIVAL_ENTER_Y = 40
private const val SPEAR_PILLAR_DISTORTED_ENTRY_X = 30
private const val SPEAR_PILLAR_DISTORTED_ENTRY_Y = 30

/** `SPECIES_DIALGA` / `SPECIES_PALKIA`, which the rift scene writes as seen. */
private const val DIALGA = 483

private const val PALKIA = 484
