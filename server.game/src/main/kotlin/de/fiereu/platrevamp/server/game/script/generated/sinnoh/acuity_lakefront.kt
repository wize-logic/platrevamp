package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.AcuityLakefront
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Which of the two Lake Acuity warps a tile answers to is SetWarpEventPos, and a MapDef's warps are
 * read-only here. The lake stays on whichever warps the map already has.
 */
internal object AcuityLakefront_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.ICICLE)) {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_SNOWPOINT_CITY_POKECENTER_1F_MAYLENE)
      ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GYM_MAYLENE)
    }
  }
}

internal object AcuityLakefront_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object AcuityLakefront_ArrowSignpostLakeAcuity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(AcuityLakefront.SignLakeAcuityAhead)
}

/**
 * The rival turns the player back until the Icicle Badge. The free-camera pan is
 * refused (`SCRIPTS.md`); the words and the story var still land.
 */
internal object AcuityLakefront_CoordEvent_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sayNpc(RIVAL, AcuityLakefront.CantClimbWithoutBadge)
    ctx.moveNpc(
        RIVAL,
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
        MovementStep.WALK_LEFT,
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
    )
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_ACUITY_LAKEFRONT_STATE, 1)
  }
}

/** Script ids on `MAP_HEADER_ACUITY_LAKEFRONT`, keyed `region:bank:map:id`. */
internal val AcuityLakefrontScripts: Map<String, Script> =
    mapOf(
        "3:1:84:1" to AcuityLakefront_OnTransition,
        "3:1:84:2" to AcuityLakefront_OnLoad,
        "3:1:84:3" to AcuityLakefront_ArrowSignpostLakeAcuity,
        "3:1:84:4" to AcuityLakefront_CoordEvent_Rival,
    )

private const val RIVAL = 2
