package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonRuinsManiacTunnnelRoom_Inscription`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * MessageUnown SolaceonRuinsManiacTunnnelRoom_Text_Interrobang
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SolaceonRuinsManiacTunnnelRoom_Inscription : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port SolaceonRuinsManiacTunnnelRoom_Inscription")
}

/** Script ids on `MAP_HEADER_SOLACEON_RUINS_MANIAC_TUNNEL_ROOM`, keyed `region:bank:map:id`. */
internal val SolaceonRuinsManiacTunnelRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:225:1" to SolaceonRuinsManiacTunnnelRoom_Inscription,
    )
