package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.MtCoronet1fNorthRoom1
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronet1FNorthRoom1_GruntF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(MtCoronet1fNorthRoom1.MtCoronet1FNorthRoom1_Text_NoWayToPeakFromThisSide)
}

internal object MtCoronet1FNorthRoom1_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GRUNT_M_1, MovementStep.FACE_DOWN)
    ctx.sayNpc(GRUNT_M_1, MtCoronet1fNorthRoom1.MtCoronet1FNorthRoom1_Text_FogIsSoThick)
    ctx.moveNpc(GRUNT_M_2, MovementStep.FACE_UP)
    ctx.sayNpc(GRUNT_M_2, MtCoronet1fNorthRoom1.MtCoronet1FNorthRoom1_Text_MyPokemonCantUseDefog)
    ctx.moveNpcs(
        GRUNT_M_1 to listOf(MovementStep.FACE_LEFT),
        GRUNT_M_2 to listOf(MovementStep.FACE_LEFT),
    )
  }
}

/** Script ids on `MAP_HEADER_MT_CORONET_1F_NORTH_ROOM_1`, keyed `region:bank:map:id`. */
internal val MtCoronet1fNorthRoom1Scripts: Map<String, Script> =
    mapOf(
        "3:0:218:1" to MtCoronet1FNorthRoom1_GruntF,
        "3:0:218:2" to MtCoronet1FNorthRoom1_GruntM,
    )

private const val GRUNT_M_1 = 16
private const val GRUNT_M_2 = 17
