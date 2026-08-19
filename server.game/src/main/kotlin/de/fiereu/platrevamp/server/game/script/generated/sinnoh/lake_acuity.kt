package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.LakeAcuity
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Jupiter leaves for Veilstone and the rival cannot stop her. The free-camera
 * pan is refused (`SCRIPTS.md`); the words and the story flags still land.
 */
internal object LakeAcuity_CoordEvent_JupiterRival : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(RIVAL, MovementStep.FACE_UP)
    ctx.sayNpc(RIVAL, LakeAcuity.YoureNotGettingAway)
    ctx.moveNpc(JUPITER, MovementStep.FACE_DOWN)
    ctx.sayNpc(JUPITER, LakeAcuity.BackToVeilstoneCity)
    val fromWest = ctx.playerX == PLAYER_WEST_X
    if (fromWest) {
      ctx.moveNpc(
          JUPITER,
          MovementStep.WALK_LEFT,
          MovementStep.WALK_LEFT,
          *List(6) { MovementStep.WALK_DOWN }.toTypedArray(),
          MovementStep.FACE_LEFT,
      )
      ctx.moveSelf(MovementStep.FACE_RIGHT)
    } else {
      ctx.moveNpc(
          JUPITER,
          MovementStep.WALK_LEFT,
          MovementStep.WALK_LEFT,
          *List(5) { MovementStep.WALK_DOWN }.toTypedArray(),
      )
    }
    ctx.sayNpc(JUPITER, LakeAcuity.DontWasteYourTime)
    if (fromWest) {
      ctx.moveNpc(JUPITER, MovementStep.FACE_DOWN)
    } else {
      ctx.moveNpc(JUPITER, MovementStep.WALK_LEFT, MovementStep.WALK_DOWN, MovementStep.FACE_DOWN)
    }
    ctx.removeNpc(JUPITER)
    if (fromWest) {
      ctx.moveSelf(*List(5) { MovementStep.WALK_UP }.toTypedArray(), MovementStep.WALK_RIGHT, MovementStep.WALK_RIGHT)
    } else {
      ctx.moveSelf(*List(5) { MovementStep.WALK_UP }.toTypedArray(), MovementStep.WALK_RIGHT)
    }
    ctx.moveNpc(RIVAL, MovementStep.FACE_LEFT)
    ctx.sayNpc(RIVAL, LakeAcuity.ICouldntDoAnything)
    ctx.moveNpc(RIVAL, MovementStep.FACE_UP)
    ctx.sayNpc(RIVAL, LakeAcuity.UxieWasSuffering)
    ctx.moveNpc(RIVAL, MovementStep.FACE_LEFT)
    ctx.sayNpc(RIVAL, LakeAcuity.IHaveToBeStronger)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        RIVAL to
            listOf(MovementStep.WALK_DOWN, MovementStep.WALK_DOWN) +
                listOf(MovementStep.WALK_LEFT, MovementStep.WALK_LEFT) +
                List(3) { MovementStep.WALK_DOWN },
    )
    ctx.removeNpc(RIVAL)
    ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_LAKE_ACUITY)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GRUNT_M_STORAGE_KEY)
    ctx.setVar(SinnohVars.VAR_LAKE_ACUITY_STATE, 2)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_LAB_PROF_ROWAN)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_LAKE_VERITY_LOW_WATER_COUNTERPART)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_LAKE_VERITY_LOW_WATER_PROF_ROWAN)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_LAKE_VERITY_COUNTERPART)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_LAKE_VERITY_PROF_ROWAN)
    ctx.clearFlag(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED)
  }
}

/** Script ids on `MAP_HEADER_LAKE_ACUITY`, keyed `region:bank:map:id`. */
internal val LakeAcuityScripts: Map<String, Script> =
    mapOf(
        "3:1:62:1" to LakeAcuity_CoordEvent_JupiterRival,
    )

private const val JUPITER = 1
private const val RIVAL = 2
private const val PLAYER_WEST_X = 14
