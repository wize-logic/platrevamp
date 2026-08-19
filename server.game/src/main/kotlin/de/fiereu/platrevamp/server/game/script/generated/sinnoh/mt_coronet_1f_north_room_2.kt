package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronet1FNorthRoom2_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Which Iceberg Ruins warp a tile answers to is SetWarpEventPos, and a MapDef's warps are read-only
 * here. The room stays on whichever warps the map already has.
 */
internal object MtCoronet1FNorthRoom2_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object MtCoronet1FNorthRoom2_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_MT_CORONET_1F_NORTH_ROOM_2`, keyed `region:bank:map:id`. */
internal val MtCoronet1fNorthRoom2Scripts: Map<String, Script> =
    mapOf(
        "3:0:217:1" to MtCoronet1FNorthRoom2_Dummy1,
        "3:0:217:2" to MtCoronet1FNorthRoom2_OnTransition,
        "3:0:217:3" to MtCoronet1FNorthRoom2_OnLoad,
    )
