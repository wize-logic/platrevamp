package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.Route213
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * After the Fen Badge and talking to Pastoria's grunt, he waits near Pastoria; after the first talk
 * he stands further east. The rain SE on Looker's entrance is weather this server does not keep.
 */
internal object Route213_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_ROUTE_213_GRUNT_M_LEFT)) return
    if (!ctx.hasBadge(Badge.FEN)) return
    if (!ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_PASTORIA_CITY_GRUNT_M)) return
    if (!ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_ROUTE_213_GRUNT_M)) {
      ctx.repositionNpc(GRUNT, GRUNT_NEAR_PASTORIA_X, GRUNT_NEAR_PASTORIA_Y)
    }
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_213_GRUNT_M)
  }
}

internal object Route213_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_ROUTE_213_GRUNT_M)) {
      ctx.say(Route213.WeNeededEnergy)
      ctx.say(Route213.YouWereEavesdropping)
      if (ctx.facingDirection == Direction.LEFT) {
        ctx.moveSelfAndNpcs(
            listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
            GRUNT to listOf(MovementStep.FAST_DOWN, MovementStep.FAST_DOWN) + List(9) { MovementStep.FAST_RIGHT },
        )
      } else {
        ctx.moveSelfAndNpcs(
            listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
            GRUNT to List(10) { MovementStep.FAST_RIGHT },
        )
      }
      ctx.removeNpc(GRUNT)
      ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_ROUTE_213_GRUNT_M)
      ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_213_GRUNT_M)
      ctx.showNpcAt(GRUNT, GRUNT_EAST_X, GRUNT_EAST_Y)
      return
    }

    val facing = ctx.facingDirection
    ctx.say(Route213.BombPacksAWallop)
    ctx.say(Route213.YoureAPersistentPest)
    if (facing == Direction.LEFT) {
      ctx.moveSelfAndNpcs(
          listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
          GRUNT to listOf(MovementStep.FAST_UP) + List(10) { MovementStep.FAST_RIGHT },
      )
    } else {
      ctx.moveSelfAndNpcs(
          listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
          GRUNT to
              List(4) { MovementStep.FAST_RIGHT } +
                  listOf(MovementStep.FAST_UP) +
                  List(6) { MovementStep.FAST_RIGHT },
      )
    }
    ctx.removeNpc(GRUNT)
    ctx.setFlag(SinnohFlags.FLAG_ROUTE_213_GRUNT_M_LEFT)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_213_GRUNT_M)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_213_LOOKER)
    ctx.showNpcAt(LOOKER, LOOKER_X, LOOKER_Y)
    ctx.moveSelfAndNpcs(lookerWatch(facing), LOOKER to lookerEnter(facing))
    ctx.sayNpc(LOOKER, Route213.ThatIsTeamGalactic)
    ctx.moveNpc(LOOKER, MovementStep.FACE_DOWN)
    ctx.sayNpc(LOOKER, Route213.HowDidIMissIt)
    ctx.sayNpc(LOOKER, Route213.ThisWillNotDo)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
        LOOKER to lookerLeave(facing),
    )
    ctx.removeNpc(LOOKER)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_213_LOOKER)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_GRAND_LAKE_ROUTE_213_LOBBY_LOOKER)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_GRUNT_M)
  }
}

internal object Route213_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route213.TheresAFancyHotel)
}

internal object Route213_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route213.RatherPoolThanSea)
}

internal object Route213_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route213.SomethingOnBigCliff)
}

internal object Route213_ArrowSignpostPastoriaCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route213.SignPastoriaCity)
}

internal object Route213_SignboardHotelGrandLake : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route213.SignHotelGrandLake)
}

internal object Route213_SignboardDrFootstepsHouse : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route213.SignDrFootstepsHouse)
}

/** Script ids on `MAP_HEADER_ROUTE_213`, keyed `region:bank:map:id`. */
internal val Route213Scripts: Map<String, Script> =
    mapOf(
        "3:1:117:1" to Route213_OnTransition,
        "3:1:117:2" to Route213_GruntM,
        "3:1:117:3" to Route213_Fisherman,
        "3:1:117:4" to Route213_Beauty,
        "3:1:117:5" to Route213_Collector,
        "3:1:117:6" to Route213_ArrowSignpostPastoriaCity,
        "3:1:117:7" to Route213_SignboardHotelGrandLake,
        "3:1:117:8" to Route213_SignboardDrFootstepsHouse,
    )

private const val GRUNT = 30
private const val LOOKER = 33
private const val GRUNT_NEAR_PASTORIA_X = 654
private const val GRUNT_NEAR_PASTORIA_Y = 812
private const val GRUNT_EAST_X = 683
private const val GRUNT_EAST_Y = 833
private const val LOOKER_X = 671
private const val LOOKER_Y = 835

private fun lookerEnter(facing: Direction): List<MovementStep> =
    when (facing) {
      Direction.LEFT -> List(10) { MovementStep.FAST_RIGHT } + List(2) { MovementStep.FAST_UP } + List(2) { MovementStep.FAST_RIGHT }
      Direction.RIGHT -> List(10) { MovementStep.FAST_RIGHT } + List(2) { MovementStep.FAST_UP } + listOf(MovementStep.WALK_IN_PLACE_FAST_RIGHT)
      Direction.DOWN -> List(10) { MovementStep.FAST_RIGHT } + List(3) { MovementStep.FAST_UP } + listOf(MovementStep.FAST_RIGHT)
      else -> List(10) { MovementStep.FAST_RIGHT } + listOf(MovementStep.FAST_UP, MovementStep.FAST_RIGHT)
    }

private fun lookerLeave(facing: Direction): List<MovementStep> =
    when (facing) {
      Direction.DOWN ->
          listOf(MovementStep.FAST_DOWN) +
              List(4) { MovementStep.FAST_RIGHT } +
              listOf(MovementStep.FAST_UP) +
              List(6) { MovementStep.FAST_RIGHT }
      Direction.UP -> List(2) { MovementStep.FAST_UP } + List(10) { MovementStep.FAST_RIGHT }
      else -> listOf(MovementStep.FAST_UP) + List(10) { MovementStep.FAST_RIGHT }
    }

private fun lookerWatch(facing: Direction): List<MovementStep> =
    listOf(MovementStep.DELAY_16, MovementStep.DELAY_16, MovementStep.FACE_LEFT)
