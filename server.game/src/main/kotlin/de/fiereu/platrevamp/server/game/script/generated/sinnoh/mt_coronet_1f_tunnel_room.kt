package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.MtCoronet1fTunnelRoom
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronet1FTunnelRoom_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(MtCoronet1fTunnelRoom.MtCoronet1FTunnelRoom_Text_ImHopelesslyLost)
    ctx.moveNpc(GRUNT_M, MovementStep.FACE_UP)
  }
}

/** Script ids on `MAP_HEADER_MT_CORONET_1F_TUNNEL_ROOM`, keyed `region:bank:map:id`. */
internal val MtCoronet1fTunnelRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:216:1" to MtCoronet1FTunnelRoom_GruntM,
    )

private const val GRUNT_M = 16
