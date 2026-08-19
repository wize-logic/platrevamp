package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityDPGym_OnTransition`:
 * ```
 * End
 * ```
 */
internal object EternaCityDPGym_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityDPGym_OnTransition")
}

/**
 * Not ported yet. Decomp `EternaCityDPGym_OnLoad`:
 * ```
 * End
 * ```
 */
internal object EternaCityDPGym_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityDPGym_OnLoad")
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_DP_GYM`, keyed `region:bank:map:id`. */
internal val EternaCityDpGymScripts: Map<String, Script> =
    mapOf(
        "3:0:68:1" to EternaCityDPGym_OnTransition,
        "3:0:68:2" to EternaCityDPGym_OnLoad,
    )
