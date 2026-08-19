package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `RuinManiacCaveShort_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_RUIN_MANIAC_CAVE
 * End
 * ```
 */
internal object RuinManiacCaveShort_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RuinManiacCaveShort_OnTransition")
}

/**
 * Not ported yet. Decomp `RuinManiacCaveShort_RuinManiac`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetUnownFormsSeenCount VAR_RESULT
 * GoToIfGe VAR_RESULT, 10, RuinManiacCaveShort_IWantRareUnown
 * Message RuinManiacCaveShort_Text_GoCatchUnown
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object RuinManiacCaveShort_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RuinManiacCaveShort_RuinManiac")
}

/** Script ids on `MAP_HEADER_RUIN_MANIAC_CAVE_SHORT`, keyed `region:bank:map:id`. */
internal val RuinManiacCaveShortScripts: Map<String, Script> =
    mapOf(
        "3:1:30:1" to RuinManiacCaveShort_OnTransition,
        "3:1:30:2" to RuinManiacCaveShort_RuinManiac,
    )
