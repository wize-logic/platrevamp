package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OldChateauSideRooms
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OldChateauSideRooms_Notebook : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(OldChateauSideRooms.ItsAnOldNotebook)
}

/** Script ids on `MAP_HEADER_OLD_CHATEAU_SIDE_ROOMS`, keyed `region:bank:map:id`. */
internal val OldChateauSideRoomsScripts: Map<String, Script> =
    mapOf(
        "3:1:41:1" to OldChateauSideRooms_Notebook,
    )
