package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CanalaveCity
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Darkrai's Harbor Inn door and the counterpart's Dawn/Lucas sprite are holes (a warp edit, an
 * object-event gfx var). Rival placements follow the story var.
 */
internal object CanalaveCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_CYNTHIA)
    when (ctx.getVar(SinnohVars.VAR_CANALAVE_CITY_STATE)) {
      1, 2 -> ctx.repositionNpc(RIVAL_BRIDGE, RIVAL_GYM_X, RIVAL_GYM_Y)
      4 -> ctx.repositionNpc(RIVAL_BRIDGE, RIVAL_LIBRARY_WAIT_X, RIVAL_LIBRARY_WAIT_Y)
      5 -> {
        ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_PROF_ROWAN)
        ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_COUNTERPART)
        ctx.setVar(SinnohVars.VAR_CANALAVE_CITY_STATE, 6)
      }
    }
  }
}

internal object CanalaveCity_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * The fifth rival battle, on the canal bridge. He is shown at x=38 on the player's row and runs
 * east onto them.
 *
 * Which of the three `TRAINER_RIVAL_CANALAVE_CITY_*` teams he fights with is the starter the player
 * took, read back out of `VAR_PLAYER_STARTER`.
 */
internal object CanalaveCity_CoordEvent_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    val row = ctx.playerY
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_BRIDGE)
    ctx.showNpcAt(RIVAL_BRIDGE, RIVAL_BRIDGE_COLUMN, row)
    ctx.moveNpc(RIVAL_BRIDGE, *List(4) { MovementStep.FAST_RIGHT }.toTypedArray())
    ctx.moveNpc(RIVAL_BRIDGE, MovementStep.DELAY_8, MovementStep.DELAY_8)
    ctx.moveNpc(RIVAL_BRIDGE, *List(4) { MovementStep.FAST_RIGHT }.toTypedArray())
    ctx.sayNpc(RIVAL_BRIDGE, CanalaveCity.CheckIfYoureReady)
    val trainer =
        RIVAL_TRAINER[ctx.getVar(SinnohVars.VAR_PLAYER_STARTER)] ?: RIVAL_TRAINER.getValue(PIPLUP)
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_BRIDGE)
      return
    }
    ctx.sayNpc(RIVAL_BRIDGE, CanalaveCity.TrainAtIronIsland)
    ctx.moveNpc(RIVAL_BRIDGE, *List(9) { MovementStep.FAST_LEFT }.toTypedArray())
    ctx.removeNpc(RIVAL_BRIDGE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_BRIDGE)
    ctx.setVar(SinnohVars.VAR_CANALAVE_CITY_STATE, 1)
  }
}

internal object CanalaveCity_RivalBridge : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CanalaveCity.TrainAtIronIsland)
}

internal object CanalaveCity_OnFrame_RivalOutsideGym : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sayNpc(RIVAL_BRIDGE, CanalaveCity.ComeToLibrary)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT),
        RIVAL_BRIDGE to
            listOf(MovementStep.FAST_DOWN) +
                List(5) { MovementStep.FAST_LEFT } +
                List(10) { MovementStep.FAST_UP },
    )
    ctx.removeNpc(RIVAL_BRIDGE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_BRIDGE)
    ctx.setVar(SinnohVars.VAR_CANALAVE_CITY_STATE, 3)
    ctx.setVar(SinnohVars.VAR_CANALAVE_LIBRARY_STATE, 1)
  }
}

internal object CanalaveCity_OnFrame_AfterExplosion : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_DOWN)
    ctx.sayNpc(PROF_ROWAN, CanalaveCity.ThatTremorUnnatural)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_SAILOR)
    ctx.showNpc(SAILOR)
    ctx.moveNpc(SAILOR, *List(5) { MovementStep.FAST_LEFT }.toTypedArray(), MovementStep.FAST_UP, MovementStep.FAST_UP)
    ctx.sayNpc(SAILOR, CanalaveCity.HugeExplosionAtLakeValor)
    ctx.moveNpc(SAILOR, *List(6) { MovementStep.FAST_DOWN }.toTypedArray())
    ctx.removeNpc(SAILOR)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_SAILOR)
    ctx.moveNpc(RIVAL_BRIDGE, MovementStep.FACE_UP)
    ctx.sayNpc(RIVAL_BRIDGE, CanalaveCity.BadFeelingAboutThis)
    ctx.moveNpc(
        RIVAL_BRIDGE,
        *(List(3) { MovementStep.FAST_DOWN } + List(9) { MovementStep.FAST_RIGHT }).toTypedArray())
    ctx.removeNpc(RIVAL_BRIDGE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_BRIDGE)
    ctx.moveNpc(PROF_ROWAN, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_UP)
    ctx.sayNpc(PROF_ROWAN, CanalaveCity.INeedYouAtLakeValor)
    ctx.moveNpc(COUNTERPART, MovementStep.FACE_LEFT)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) CanalaveCity.LucasIWonderWhatHappened else CanalaveCity.DawnYoullBeOKRight)
    ctx.setVar(SinnohVars.VAR_CANALAVE_CITY_STATE, 5)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_LAKE_VERITY_LOW_WATER_COUNTERPART)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_LAKE_VERITY_LOW_WATER_PROF_ROWAN)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_LAKE_ACUITY_LOW_WATER_RIVAL)
  }
}

internal object CanalaveCity_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CanalaveCity.WhatIsTakingPlace)
}

internal object CanalaveCity_Counterpart : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFemale) CanalaveCity.LucasGoingToLakeVerity
          else CanalaveCity.DawnGoingToLakeVerity)
}

internal object CanalaveCity_Collector : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED)) CanalaveCity.TremorWasNoQuake
          else CanalaveCity.YourClothesLookDamp)
}

internal object CanalaveCity_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          when {
            ctx.isFlagSet(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED) -> CanalaveCity.WhatWasThatTremor
            ctx.hasBadge(Badge.MINE) -> CanalaveCity.ImpatientBoyAtLibrary
            else -> CanalaveCity.WelcomeToCanalCity
          })
}

internal object CanalaveCity_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED)) CanalaveCity.ExplosionAtLakeValor
          else CanalaveCity.GoingToStudy)
}

internal object CanalaveCity_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED)) CanalaveCity.CouldntForetellTremor
          else CanalaveCity.PsyduckIsVeryClose)
}

internal object CanalaveCity_Psyduck : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED)) CanalaveCity.PsyduckCryGuaagwa
          else CanalaveCity.PsyduckCryGua)
}

internal object CanalaveCity_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED)) CanalaveCity.WhatCouldExplode
          else CanalaveCity.WorkOutAtIronIsland)
}

internal object CanalaveCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CanalaveCity.MapSign)
}

internal object CanalaveCity_GymSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CanalaveCity.SignPokemonGym)
}

internal object CanalaveCity_SignboardCanalaveLibrary : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CanalaveCity.SignCanalaveLibrary)
}

internal object CanalaveCity_SignboardSailorEldritchsHouse : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CanalaveCity.SignSailorEldritchsHouse)
}

internal object CanalaveCity_SignboardCanalaveDock : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CanalaveCity.SignCanalaveDock)
}

/** Darkrai's inn is a distribution event. A player who has none of it reads the faded sign. */
internal object CanalaveCity_SignboardHarborInn : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CanalaveCity.SignHarborInnFaded)
}

/**
 * The dock's destinations are InitGlobalTextMenu. There is no list menu, so the ship does not
 * leave; he still asks, then waits.
 */
internal object CanalaveCity_SailorEldritch : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(CanalaveCity.DoYouWannaSetSail)
    ctx.say(CanalaveCity.TellWheneverSetSail)
  }
}

internal object CanalaveCity_Door : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CanalaveCity.DoorIsTightlyShut)
}

internal object CanalaveCity_AskGoingToFullmoonIsland : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasItem(Items.LUNAR_WING)) {
      ctx.say(CanalaveCity.TakeLunarWingToSon)
      return
    }
    if (ctx.askYesNo(CanalaveCity.GoingToFullmoonIsland)) ctx.say(CanalaveCity.CountingOnYou)
    else ctx.say(CanalaveCity.IllBeWaiting)
  }
}

internal object CanalaveCity_OnFrame_AfterDarkrai : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(
        SAILOR_ELDRITCH, MovementStep.FACE_DOWN, MovementStep.WALK_DOWN, MovementStep.WALK_DOWN)
    ctx.sayNpc(SAILOR_ELDRITCH, CanalaveCity.AsleepForLongTime)
    ctx.moveNpc(SAILOR_ELDRITCH, *List(8) { MovementStep.WALK_DOWN }.toTypedArray())
    ctx.removeNpc(SAILOR_ELDRITCH)
    ctx.showNpcAt(SAILOR_ELDRITCH, SAILOR_ELDRITCH_DOCK_X, SAILOR_ELDRITCH_DOCK_Y)
    ctx.setVar(SinnohVars.VAR_DARKRAI_EVENT_STATE, 4)
  }
}

internal object CanalaveCity_RivalLibrary : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.hasItem(Items.HM04) && !ctx.partyKnowsMove(MOVE_STRENGTH)) {
      ctx.say(CanalaveCity.DidntGetHMStrength)
      return
    }
    ctx.say(CanalaveCity.RivalTooSlowMoveIt)
    ctx.moveNpc(RIVAL_LIBRARY, MovementStep.FACE_UP, MovementStep.WALK_UP, MovementStep.SET_INVISIBLE)
    ctx.removeNpc(RIVAL_LIBRARY)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_LIBRARY)
  }
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY`, keyed `region:bank:map:id`. */
internal val CanalaveCityScripts: Map<String, Script> =
    mapOf(
        "3:0:33:1" to CanalaveCity_OnTransition,
        "3:0:33:2" to CanalaveCity_CoordEvent_Rival,
        "3:0:33:3" to CanalaveCity_RivalBridge,
        "3:0:33:4" to CanalaveCity_OnFrame_RivalOutsideGym,
        "3:0:33:5" to CanalaveCity_OnFrame_AfterExplosion,
        "3:0:33:6" to CanalaveCity_ProfRowan,
        "3:0:33:7" to CanalaveCity_Counterpart,
        "3:0:33:8" to CanalaveCity_Collector,
        "3:0:33:9" to CanalaveCity_PokemonBreederM,
        "3:0:33:10" to CanalaveCity_AceTrainerF,
        "3:0:33:11" to CanalaveCity_Lass,
        "3:0:33:12" to CanalaveCity_Psyduck,
        "3:0:33:13" to CanalaveCity_OldMan,
        "3:0:33:14" to CanalaveCity_MapSignpost,
        "3:0:33:15" to CanalaveCity_GymSignpost,
        "3:0:33:16" to CanalaveCity_SignboardCanalaveLibrary,
        "3:0:33:17" to CanalaveCity_SignboardSailorEldritchsHouse,
        "3:0:33:18" to CanalaveCity_SignboardCanalaveDock,
        "3:0:33:19" to CanalaveCity_SignboardHarborInn,
        "3:0:33:20" to CanalaveCity_SailorEldritch,
        "3:0:33:21" to CanalaveCity_Door,
        "3:0:33:22" to CanalaveCity_AskGoingToFullmoonIsland,
        "3:0:33:23" to CanalaveCity_OnFrame_AfterDarkrai,
        "3:0:33:24" to CanalaveCity_OnLoad,
        "3:0:33:25" to CanalaveCity_RivalLibrary,
    )

private const val RIVAL_BRIDGE = 11
private const val COUNTERPART = 12
private const val PROF_ROWAN = 13
private const val SAILOR = 14
private const val SAILOR_ELDRITCH = 16
private const val RIVAL_LIBRARY = 18
private const val RIVAL_BRIDGE_COLUMN = 38
private const val RIVAL_GYM_X = 39
private const val RIVAL_GYM_Y = 733
private const val RIVAL_LIBRARY_WAIT_X = 37
private const val RIVAL_LIBRARY_WAIT_Y = 721
private const val SAILOR_ELDRITCH_DOCK_X = 45
private const val SAILOR_ELDRITCH_DOCK_Y = 750
private const val TURTWIG = 387
private const val CHIMCHAR = 390
private const val PIPLUP = 393
private const val MOVE_STRENGTH = 70

private val RIVAL_TRAINER = mapOf(PIPLUP to 476, TURTWIG to 477, CHIMCHAR to 478)
