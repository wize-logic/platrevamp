package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route221House
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route221House_ExpertM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_COULD_NOT_RECEIVE_ROUTE_221_HOUSE_REWARD, Route221House_TryGiveReward
 * GoToIfSet FLAG_DAILY_RECEIVED_ROUTE_221_HOUSE_REWARD, Route221House_ComeAgainTomorrow
 * GetDailyRandomLevel VAR_0x8000
 * BufferNumber 0, VAR_0x8000
 * GetPartyCount VAR_0x8002
 * SetVar VAR_0x8003, 0
 * ```
 */
internal object Route221House_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route221House_ExpertM")
}

internal object Route221House_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route221House.WinItemsFromMe)
}

/** Script ids on `MAP_HEADER_ROUTE_221_HOUSE`, keyed `region:bank:map:id`. */
internal val Route221HouseScripts: Map<String, Script> =
    mapOf(
        "3:1:138:1" to Route221House_ExpertM,
        "3:1:138:2" to Route221House_BgSign,
    )
