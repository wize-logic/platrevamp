package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route215GateToVeilstoneCity_RuinManiac`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_USED_SECRETPOTION, Route215GateToVeilstoneCity_BlockingPokemonAreGone
 * Message Route215GateToVeilstoneCity_Text_PokemonAreBlockingCelestic
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route215GateToVeilstoneCity_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route215GateToVeilstoneCity_RuinManiac")
}

/** Script ids on `MAP_HEADER_ROUTE_215_GATE_TO_VEILSTONE_CITY`, keyed `region:bank:map:id`. */
internal val Route215GateToVeilstoneCityScripts: Map<String, Script> =
    mapOf(
        "3:0:149:1" to Route215GateToVeilstoneCity_RuinManiac,
    )
