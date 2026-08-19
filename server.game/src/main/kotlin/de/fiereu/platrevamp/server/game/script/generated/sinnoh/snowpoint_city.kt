package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.dialog.generated.sinnoh.SnowpointCity
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object SnowpointCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_SNOWPOINT_CITY_STATE) >= 1) {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_SNOWPOINT_CITY_CANDICE)
    }
  }
}

/**
 * National Dex is a save this server does not keep. The guard takes the arm a player who has none
 * of it would take, which is the one that keeps the temple shut.
 */
internal object SnowpointCity_TempleGuard : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SnowpointCity.OnlyChosenMayEnterTemple2)
}

/**
 * National Dex is a save this server does not keep. The trigger always walks the player back south.
 */
internal object SnowpointCity_CoordEvent_TempleGuard : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(TEMPLE_GUARD, MovementStep.FACE_LEFT)
    ctx.sayNpc(TEMPLE_GUARD, SnowpointCity.OnlyChosenMayEnterTemple)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_DOWN),
        TEMPLE_GUARD to listOf(MovementStep.FACE_DOWN),
    )
  }
}

internal object SnowpointCity_Candice : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SnowpointCity.EnjoyYourExploring)
}

internal object SnowpointCity_AceTrainerSnowF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SnowpointCity.TownIsFreezingCold)
}

internal object SnowpointCity_SnowpointNPCF1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SnowpointCity.ScarfLooksWarm)
}

internal object SnowpointCity_SnowpointNPCF2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SnowpointCity.CandiceIsTeachingMe)
}

internal object SnowpointCity_SnowpointNPCM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.getVar(SinnohVars.VAR_SNOWPOINT_CITY_STATE) >= 1)
              SnowpointCity.PokemonDraggedCityHere
          else SnowpointCity.IWantToLookAroundTemple)
}

internal object SnowpointCity_Sailor : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SnowpointCity.NothingExceptionalHere)
}

internal object SnowpointCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SnowpointCity.MapSign)
}

internal object SnowpointCity_GymSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SnowpointCity.SignPokemonGym)
}

/**
 * The Battle Zone ship is postgame. The boat movie is the client's; the words, Cynthia, and the
 * warp still land.
 */
internal object SnowpointCity_SailorSSSpiral : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isGameCompleted()) {
      ctx.say(SnowpointCity.ILookForwardToAGreatTrainer)
      return
    }
    if (!ctx.askYesNo(SnowpointCity.SailToBattleZone)) {
      ctx.say(SnowpointCity.YouCantGoUsingSurf)
      return
    }
    if (!ctx.isFlagSet(SinnohFlags.FLAG_SAILED_TO_BATTLE_ZONE)) {
      ctx.clearFlag(SinnohFlags.FLAG_HIDE_SNOWPOINT_CITY_CYNTHIA)
      ctx.showNpc(CYNTHIA)
      ctx.moveNpc(
          CYNTHIA,
          *List(4) { MovementStep.WALK_LEFT }.toTypedArray(),
          MovementStep.WALK_DOWN,
          MovementStep.WALK_DOWN,
          *List(6) { MovementStep.WALK_LEFT }.toTypedArray(),
          MovementStep.WALK_DOWN,
          MovementStep.WALK_DOWN,
      )
      ctx.sayNpc(CYNTHIA, SnowpointCity.ImGladIWaited)
      ctx.moveSelf(MovementStep.FACE_UP)
      ctx.moveNpc(CYNTHIA, MovementStep.WALK_RIGHT)
      ctx.sayNpc(CYNTHIA, SnowpointCity.GoodThatOurWorldChanges)
      ctx.moveNpc(CYNTHIA, MovementStep.WALK_LEFT, MovementStep.FACE_DOWN)
      ctx.sayNpc(CYNTHIA, SnowpointCity.TravelToFarOffPlaces)
      ctx.moveNpc(
          CYNTHIA,
          MovementStep.WALK_UP,
          MovementStep.WALK_UP,
          *List(3) { MovementStep.WALK_RIGHT }.toTypedArray(),
          MovementStep.WALK_UP,
          MovementStep.WALK_UP,
          *List(7) { MovementStep.WALK_RIGHT }.toTypedArray(),
      )
      ctx.removeNpc(CYNTHIA)
      ctx.setFlag(SinnohFlags.FLAG_HIDE_SNOWPOINT_CITY_CYNTHIA)
      ctx.moveSelf(MovementStep.FACE_DOWN)
      ctx.setFlag(SinnohFlags.FLAG_SAILED_TO_BATTLE_ZONE)
    }
    ctx.say(SnowpointCity.LetsSetSail)
    ctx.moveNpc(SAILOR_SS_SPIRAL, MovementStep.FACE_DOWN, MovementStep.SET_INVISIBLE)
    ctx.moveSelf(MovementStep.WALK_DOWN, MovementStep.SET_INVISIBLE)
    ctx.warp(
        Region.SINNOH.wireValue.toInt(),
        FIGHT_AREA_BANK,
        FIGHT_AREA_MAP,
        FIGHT_AREA_X,
        FIGHT_AREA_Y,
        Direction.RIGHT,
    )
  }
}

/** Script ids on `MAP_HEADER_SNOWPOINT_CITY`, keyed `region:bank:map:id`. */
internal val SnowpointCityScripts: Map<String, Script> =
    mapOf(
        "3:0:165:1" to SnowpointCity_OnTransition,
        "3:0:165:2" to SnowpointCity_TempleGuard,
        "3:0:165:3" to SnowpointCity_CoordEvent_TempleGuard,
        "3:0:165:4" to SnowpointCity_Candice,
        "3:0:165:5" to SnowpointCity_AceTrainerSnowF,
        "3:0:165:6" to SnowpointCity_SnowpointNPCF1,
        "3:0:165:7" to SnowpointCity_SnowpointNPCF2,
        "3:0:165:8" to SnowpointCity_SnowpointNPCM,
        "3:0:165:9" to SnowpointCity_Sailor,
        "3:0:165:10" to SnowpointCity_MapSignpost,
        "3:0:165:11" to SnowpointCity_GymSignpost,
        "3:0:165:12" to SnowpointCity_SailorSSSpiral,
    )

private const val TEMPLE_GUARD = 6
private const val SAILOR_SS_SPIRAL = 8
private const val CYNTHIA = 10
private const val FIGHT_AREA_BANK = 0
private const val FIGHT_AREA_MAP = 188
private const val FIGHT_AREA_X = 623
private const val FIGHT_AREA_Y = 434
