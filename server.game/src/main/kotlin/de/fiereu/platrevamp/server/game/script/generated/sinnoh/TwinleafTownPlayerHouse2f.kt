package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TwinleafTownPlayerHouse2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Bedroom Wii (bg event script 1). Decomp body:
 * ```
 * EventMessage TwinleafTownPlayerHouse2F_Text_ItsAWii
 * End
 * ```
 */
internal object TwinleafTownPlayerHouse2F_Wii : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sign(TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_ItsAWii)
  }
}

/**
 * Bedroom TV (bg event script 6). Decomp body:
 * ```
 * EventMessage TwinleafTownPlayerHouse2F_Text_MomBoughtTVAsGift
 * End
 * ```
 */
internal object TwinleafTownPlayerHouse2F_TV : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sign(TwinleafTownPlayerHouse2f.TwinleafTownPlayerHouse2F_Text_MomBoughtTVAsGift)
  }
}

/** Keys are `region:bank:map:scriptId` — Sinnoh events carry a number, not a unique label. */
internal val TwinleafTownPlayerHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:1:159:1" to TwinleafTownPlayerHouse2F_Wii,
        "3:1:159:6" to TwinleafTownPlayerHouse2F_TV,
    )
