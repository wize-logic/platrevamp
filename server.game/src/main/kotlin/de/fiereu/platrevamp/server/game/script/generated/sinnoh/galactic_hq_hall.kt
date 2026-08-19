package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHqHall
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Cyrus addresses the hall. The free-camera pan and the fade are refused
 * (`SCRIPTS.md`); the words and the story var still land.
 */
internal object GalacticHQHall_CoordEvent_Speech : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(LOOKER, MovementStep.FACE_RIGHT)
    ctx.sayNpc(LOOKER, GalacticHqHall.GalacticHQHall_Text_PsstOverHere)
    ctx.moveNpc(LOOKER, MovementStep.FACE_LEFT)
    if (ctx.playerY == PLAYER_SOUTH_Y) {
      ctx.moveSelf(MovementStep.WALK_DOWN, MovementStep.WALK_LEFT)
    } else {
      ctx.moveSelf(MovementStep.WALK_LEFT)
    }
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_HALL_CYRUS)
    ctx.showNpc(CYRUS)
    ctx.moveNpc(
        CYRUS,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_DOWN,
        *List(4) { MovementStep.WALK_LEFT }.toTypedArray(),
        MovementStep.WALK_DOWN,
    )
    ctx.sayNpc(CYRUS, GalacticHqHall.GalacticHQHall_Text_TheWorldMustChange)
    ctx.sayNpc(CYRUS, GalacticHqHall.GalacticHQHall_Text_WeWillChangeIt)
    ctx.sayNpc(CYRUS, GalacticHqHall.GalacticHQHall_Text_LetThereBeGlory)
    ctx.say(GalacticHqHall.GalacticHQHall_Text_GruntsWroooar)
    ctx.say(GalacticHqHall.GalacticHQHall_Text_CyrusIsTheGreatest)
    ctx.moveNpc(
        CYRUS,
        MovementStep.WALK_UP,
        *List(4) { MovementStep.WALK_RIGHT }.toTypedArray(),
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
    )
    ctx.removeNpc(CYRUS)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_HALL_CYRUS)
    for (id in GRUNTS) ctx.removeNpc(id)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP),
        LOOKER to listOf(MovementStep.FACE_DOWN),
    )
    ctx.sayNpc(LOOKER, GalacticHqHall.GalacticHQHall_Text_QuiteThePerformance)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_LEFT),
        LOOKER to
            listOf(
                MovementStep.FAST_LEFT,
                MovementStep.FACE_UP,
                MovementStep.DELAY_8,
                MovementStep.FACE_DOWN,
                MovementStep.FACE_LEFT,
                MovementStep.DELAY_8,
            ) + List(9) { MovementStep.FAST_LEFT },
    )
    ctx.removeNpc(LOOKER)
    ctx.setVar(SinnohVars.VAR_GALACTIC_HQ_HALL_STATE, 1)
  }
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_HALL`, keyed `region:bank:map:id`. */
internal val GalacticHqHallScripts: Map<String, Script> =
    mapOf(
        "3:2:57:1" to GalacticHQHall_CoordEvent_Speech,
    )

private const val CYRUS = 2
private const val LOOKER = 3
private const val PLAYER_SOUTH_Y = 12
private val GRUNTS =
    intArrayOf(
        0, 1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
        27, 28, 29, 30, 31, 32, 33, 34, 35,
    )
