package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.MtCoronet1fSouth
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** Cyrus in the mouth of Mt. Coronet, saying the thing the rest of his story turns on. */
internal object MtCoronet1FSouth_CoordEvent_Cyrus : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_16, MovementStep.FACE_UP),
        CYRUS to
            (List(5) { MovementStep.WALK_DOWN } +
                listOf(MovementStep.WALK_LEFT, MovementStep.FACE_DOWN)),
    )
    ctx.sayNpc(CYRUS, MtCoronet1fSouth.MtCoronet1FSouth_Text_MtCoronetIsWhereSinnohBegan)
    ctx.moveSelfAndNpcs(listOf(MovementStep.FACE_RIGHT), CYRUS to listOf(MovementStep.FACE_UP))
    ctx.sayNpc(CYRUS, MtCoronet1fSouth.MtCoronet1FSouth_Text_InANewlyCreatedWorld)
    ctx.moveNpc(CYRUS, MovementStep.FACE_LEFT)
    ctx.sayNpc(CYRUS, MtCoronet1fSouth.MtCoronet1FSouth_Text_ButWhatBecameOfThatWorld)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_UP, MovementStep.FACE_DOWN),
        CYRUS to List(6) { MovementStep.WALK_DOWN },
    )
    ctx.removeNpc(CYRUS)
    ctx.setVar(SinnohVars.VAR_MT_CORONET_1F_SOUTH_STATE, 1)
  }
}

/** Script ids on `MAP_HEADER_MT_CORONET_1F_SOUTH`, keyed `region:bank:map:id`. */
internal val MtCoronet1fSouthScripts: Map<String, Script> =
    mapOf(
        "3:0:207:1" to MtCoronet1FSouth_CoordEvent_Cyrus,
    )

/** `LOCALID_CYRUS`, the map's seventh object event; the four before him are rocks. */
private const val CYRUS = 6
