package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SandgemTownCounterpartHouse2F_PC`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * BufferPlayerName 0
 * Message SandgemTownCounterpartHouse2F_Text_PlayerCheckedPCScreen
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SandgemTownCounterpartHouse2F_PC : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SandgemTownCounterpartHouse2F_PC")
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN_COUNTERPART_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val SandgemTownCounterpartHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:1:168:1" to SandgemTownCounterpartHouse2F_PC,
    )
