package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.ValorLakefront
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Which of the two Lake Valor warps a tile answers to is SetWarpEventPos, and a MapDef's warps are
 * read-only here. The lake stays on whichever warps the map already has.
 */
internal object ValorLakefront_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_VALOR_LAKEFRONT_GRUNT_M)) {
      ctx.repositionNpc(GRUNT, GRUNT_NORTH_X, GRUNT_NORTH_Y)
    }
  }
}

internal object ValorLakefront_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object ValorLakefront_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_VALOR_LAKEFRONT_GRUNT_M)) {
      ctx.say(ValorLakefront.WhyAmIRunning)
      ctx.say(ValorLakefront.YouWereEavesdropping)
      when (ctx.facingDirection) {
        Direction.DOWN ->
            ctx.moveSelfAndNpcs(
                listOf(MovementStep.FACE_RIGHT, MovementStep.FACE_UP),
                GRUNT to listOf(MovementStep.FAST_RIGHT) + List(11) { MovementStep.FAST_UP },
            )
        else ->
            ctx.moveSelfAndNpcs(
                listOf(MovementStep.FACE_UP),
                GRUNT to List(10) { MovementStep.FAST_UP },
            )
      }
      ctx.removeNpc(GRUNT)
      ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_GRUNT_M)
      ctx.showNpcAt(GRUNT, GRUNT_NORTH_X, GRUNT_NORTH_Y)
      ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_VALOR_LAKEFRONT_GRUNT_M)
      return
    }

    val facing = ctx.facingDirection
    ctx.say(ValorLakefront.MyPokemonWillKOYou)
    if (ctx.trainerBattle(GRUNT_TRAINER) != BattleResult.VICTORY) return
    ctx.say(ValorLakefront.ICantBattleAnymore)
    if (facing == Direction.DOWN) {
      ctx.moveSelfAndNpcs(
          listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT, MovementStep.DELAY_8, MovementStep.FACE_UP),
          GRUNT to listOf(MovementStep.WALK_RIGHT) + List(9) { MovementStep.WALK_UP },
      )
    } else {
      ctx.moveSelfAndNpcs(
          listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
          GRUNT to listOf(MovementStep.WALK_UP) + List(9) { MovementStep.WALK_UP },
      )
    }
    ctx.removeNpc(GRUNT)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_GRUNT_M)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GRAND_LAKE_ROUTE_213_LOBBY_LOOKER)
    ctx.clearFlag(SinnohFlags.FLAG_BLOCK_PASTORIA_CITY_CROAGUNK_EVENT)
    runCynthia(ctx, facing)
  }
}

internal object ValorLakefront_CameramanSouth : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ValorLakefront.LegendaryInThisLake)
}

internal object ValorLakefront_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.hasItem(Items.SUITE_KEY)) {
      ctx.say(ValorLakefront.DroppedSuiteKey)
      return
    }
    ctx.say(ValorLakefront.ThatsMySuiteKey)
    ctx.takeItem(Items.SUITE_KEY)
    ctx.moveNpc(BEAUTY, MovementStep.FACE_UP, MovementStep.WALK_UP)
    ctx.removeNpc(BEAUTY)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_GRAND_LAKE_VALOR_LAKEFRONT_EAST_HOUSE_BEAUTY)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_BEAUTY)
  }
}

internal object ValorLakefront_CameramanNorth : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ValorLakefront.PokemonWontComeOut)
}

internal object ValorLakefront_SignboardSevenStarsRestaurant : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(ValorLakefront.SignSevenStarsRestaurant)
}

internal object ValorLakefront_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ValorLakefront.SunyshoreHadBlackout2)
}

internal object ValorLakefront_CoordEvent_BlockSunyshore : Script {
  override suspend fun run(ctx: ScriptContext) {
    val south = ctx.playerY - COLLECTOR_ROW
    ctx.moveNpc(COLLECTOR, MovementStep.WALK_RIGHT, *List(south) { MovementStep.WALK_DOWN }.toTypedArray())
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_LEFT),
        COLLECTOR to listOf(MovementStep.WALK_LEFT),
    )
    ctx.sayNpc(COLLECTOR, ValorLakefront.SunyshoreHadBlackout)
    ctx.moveNpc(COLLECTOR, *List(south) { MovementStep.WALK_UP }.toTypedArray(), MovementStep.FACE_DOWN)
  }
}

/** Script ids on `MAP_HEADER_VALOR_LAKEFRONT`, keyed `region:bank:map:id`. */
internal val ValorLakefrontScripts: Map<String, Script> =
    mapOf(
        "3:1:80:1" to ValorLakefront_OnTransition,
        "3:1:80:2" to ValorLakefront_OnLoad,
        "3:1:80:3" to ValorLakefront_GruntM,
        "3:1:80:4" to ValorLakefront_CameramanSouth,
        "3:1:80:5" to ValorLakefront_Beauty,
        "3:1:80:6" to ValorLakefront_CameramanNorth,
        "3:1:80:7" to ValorLakefront_SignboardSevenStarsRestaurant,
        "3:1:80:8" to ValorLakefront_Collector,
        "3:1:80:9" to ValorLakefront_CoordEvent_BlockSunyshore,
    )

private const val CYNTHIA = 0
private const val GRUNT = 5
private const val BEAUTY = 8
private const val COLLECTOR = 9
private const val RIVAL = 10
private const val GRUNT_NORTH_X = 723
private const val GRUNT_NORTH_Y = 769
private const val COLLECTOR_ROW = 788
private const val GRUNT_TRAINER = 847

private suspend fun runCynthia(ctx: ScriptContext, facing: Direction) {
  val (cynthiaX, cynthiaY) =
      when (facing) {
        Direction.UP -> 723 to 761
        Direction.DOWN -> 723 to 759
        Direction.LEFT -> 724 to 760
        else -> 722 to 760
      }
  val (rivalX, rivalY) =
      when (facing) {
        Direction.UP -> 724 to 780
        Direction.DOWN -> 724 to 778
        else -> 723 to 779
      }
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_CYNTHIA)
  ctx.showNpcAt(CYNTHIA, cynthiaX, cynthiaY)
  ctx.moveNpc(
      CYNTHIA,
      *(List(4) { MovementStep.WALK_DOWN } +
              listOf(MovementStep.FACE_UP, MovementStep.DELAY_8, MovementStep.DELAY_8) +
              List(4) { MovementStep.WALK_DOWN })
          .toTypedArray())
  ctx.sayNpc(CYNTHIA, ValorLakefront.IHadToTalk)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_RIVAL)
  ctx.showNpcAt(RIVAL, rivalX, rivalY)
  val rivalFace = if (facing == Direction.LEFT) MovementStep.WALK_IN_PLACE_FAST_RIGHT else MovementStep.WALK_IN_PLACE_FAST_LEFT
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, if (facing == Direction.LEFT) MovementStep.FACE_LEFT else MovementStep.FACE_RIGHT),
      RIVAL to List(10) { MovementStep.FAST_UP } + rivalFace,
  )
  ctx.sayNpc(RIVAL, ValorLakefront.WheredThatGoonGo)
  ctx.moveNpc(RIVAL, MovementStep.FACE_UP)
  ctx.sayNpc(RIVAL, ValorLakefront.IsThisYourSister)
  ctx.moveNpc(RIVAL, if (facing == Direction.LEFT) MovementStep.WALK_IN_PLACE_FAST_RIGHT else MovementStep.WALK_IN_PLACE_FAST_LEFT)
  ctx.sayNpc(RIVAL, ValorLakefront.SeeYouAround)
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_UP),
      CYNTHIA to listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
      RIVAL to List(8) { MovementStep.FAST_UP },
  )
  ctx.removeNpc(RIVAL)
  ctx.setFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_RIVAL)
  ctx.sayNpc(CYNTHIA, ValorLakefront.HesYourFriend)
  ctx.moveNpc(CYNTHIA, MovementStep.FACE_DOWN)
  if (ctx.askYesNoNpc(CYNTHIA, ValorLakefront.HaveYouSeenPsyduck)) {
    ctx.sayNpc(CYNTHIA, ValorLakefront.YeahThatsRight)
  } else {
    ctx.sayNpc(CYNTHIA, ValorLakefront.YouHaventSeen)
  }
  ctx.sayNpc(CYNTHIA, ValorLakefront.UseMedicineOnPsyduck)
  if (!ctx.giveItem(Items.SECRETPOTION)) return
  ctx.sayNpc(CYNTHIA, ValorLakefront.SeeYouLater)
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
      CYNTHIA to List(9) { MovementStep.WALK_UP },
  )
  ctx.removeNpc(CYNTHIA)
  ctx.setFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_CYNTHIA)
  ctx.setVar(SinnohVars.VAR_DUMMY_0x4083, 2)
  ctx.setFlag(SinnohFlags.FLAG_DUMMY_0x00B7)
  ctx.setFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_RIVAL)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_GYM_CRASHER_WAKE)
  ctx.setVar(SinnohVars.VAR_PASTORIA_CITY_STATE, 6)
}
