package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCitySoutheastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneCitySoutheastHouse_Clown`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_VEILSTONE_CITY_SOUTHEAST_HOUSE_COIN_CASE, VeilstoneCitySoutheastHouse_IAmATearfulClown
 * Message VeilstoneCitySoutheastHouse_Text_WatchThisCoin
 * Message VeilstoneCitySoutheastHouse_Text_Spin
 * CloseMessage
 * GetPlayerDir VAR_RESULT
 * GoToIfEq VAR_RESULT, DIR_WEST, VeilstoneCitySoutheastHouse_ClownSpinWest
 * GoToIfEq VAR_RESULT, DIR_NORTH, VeilstoneCitySoutheastHouse_ClownSpinNorth
 * GoToIfEq VAR_RESULT, DIR_EAST, VeilstoneCitySoutheastHouse_ClownSpinEast
 * GoToIfEq VAR_RESULT, DIR_SOUTH, VeilstoneCitySoutheastHouse_ClownSpinSouth
 * End
 * ```
 */
internal object VeilstoneCitySoutheastHouse_Clown : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCitySoutheastHouse_Clown")
}

internal object VeilstoneCitySoutheastHouse_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneCitySoutheastHouse.ThereAreManyMagicians)
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_SOUTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val VeilstoneCitySoutheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:145:1" to VeilstoneCitySoutheastHouse_Clown,
        "3:0:145:2" to VeilstoneCitySoutheastHouse_BlackBelt,
    )
