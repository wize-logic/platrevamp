package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `RuinManiacCaveLong_RuinManiac`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetUnownFormsSeenCount VAR_RESULT
 * GoToIfGe VAR_RESULT, 26, RuinManiacCaveLong_ImCloseToUnown
 * Message RuinManiacCaveLong_Text_ImFascinatedByUnown
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object RuinManiacCaveLong_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RuinManiacCaveLong_RuinManiac")
}

/**
 * Not ported yet. Decomp `RuinManiacCaveLong_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_RUIN_MANIAC_CAVE
 * End
 * ```
 */
internal object RuinManiacCaveLong_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RuinManiacCaveLong_OnTransition")
}

/** Script ids on `MAP_HEADER_RUIN_MANIAC_CAVE_LONG`, keyed `region:bank:map:id`. */
internal val RuinManiacCaveLongScripts: Map<String, Script> =
    mapOf(
        "3:2:0:1" to RuinManiacCaveLong_RuinManiac,
        "3:2:0:2" to RuinManiacCaveLong_OnTransition,
    )
