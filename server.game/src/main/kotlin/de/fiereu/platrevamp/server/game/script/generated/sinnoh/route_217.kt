package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route217
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object Route217_IceRock : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route217.BoulderEncrustedWithIce)
}

internal object Route217_ArrowSignpostLakeAcuity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route217.SignLakeAcuity)
}

internal object Route217_SnowpointNPCF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route217.ImUsingDowsingMachine)
}

/** Maylene on her way to Snowpoint. She is shown at her map tile and walks onto the player's column. */
internal object Route217_CoordEvent_Maylene : Script {
  override suspend fun run(ctx: ScriptContext) {
    val onWest = ctx.playerX == MAYLENE_WEST_COLUMN
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_217_MAYLENE)
    ctx.showNpc(MAYLENE)
    ctx.moveNpc(
        MAYLENE,
        *(List(4) { MovementStep.WALK_UP } +
                List(if (onWest) 3 else 2) { MovementStep.WALK_LEFT } +
                listOf(MovementStep.WALK_UP))
            .toTypedArray())
    ctx.sayNpc(MAYLENE, Route217.OhPlayer)
    ctx.moveSelf(MovementStep.FACE_DOWN)
    ctx.moveNpc(MAYLENE, MovementStep.WALK_UP)
    ctx.sayNpc(MAYLENE, Route217.GoingToSnowpointCity)
    val leave =
        if (onWest) {
          listOf(MovementStep.WALK_RIGHT) +
              List(3) { MovementStep.WALK_UP } +
              List(2) { MovementStep.WALK_RIGHT } +
              List(9) { MovementStep.WALK_UP }
        } else {
          listOf(MovementStep.WALK_LEFT) +
              List(3) { MovementStep.WALK_UP } +
              List(3) { MovementStep.WALK_RIGHT } +
              List(9) { MovementStep.WALK_UP }
        }
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_UP),
        MAYLENE to leave,
    )
    ctx.removeNpc(MAYLENE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_217_MAYLENE)
    ctx.setVar(SinnohVars.VAR_ROUTE_217_STATE, 1)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GYM_MAYLENE)
  }
}

/** Script ids on `MAP_HEADER_ROUTE_217`, keyed `region:bank:map:id`. */
internal val Route217Scripts: Map<String, Script> =
    mapOf(
        "3:1:129:1" to Route217_IceRock,
        "3:1:129:2" to Route217_ArrowSignpostLakeAcuity,
        "3:1:129:3" to Route217_SnowpointNPCF,
        "3:1:129:4" to Route217_CoordEvent_Maylene,
    )

private const val MAYLENE = 15
private const val MAYLENE_WEST_COLUMN = 302
