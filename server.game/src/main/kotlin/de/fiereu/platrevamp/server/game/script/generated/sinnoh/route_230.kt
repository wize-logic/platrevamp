package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route230
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route230_ArrowSignpostFightArea`:
 * ```
 * ShowArrowSign Route230_Text_SignFightArea
 * End
 * ```
 */
internal object Route230_ArrowSignpostFightArea : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route230_ArrowSignpostFightArea")
}

internal object Route230_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route230.VisitBattleFrontier)
}

internal object Route230_RichBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route230.ChallengeOtherTrainers)
}

/** Script ids on `MAP_HEADER_ROUTE_230`, keyed `region:bank:map:id`. */
internal val Route230Scripts: Map<String, Script> =
    mapOf(
        "3:1:215:1" to Route230_ArrowSignpostFightArea,
        "3:1:215:2" to Route230_Fisherman,
        "3:1:215:3" to Route230_RichBoy,
    )
