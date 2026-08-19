package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SpearPillarDialga_Rift`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfGe VAR_SPEAR_PILLAR_DIALGA_STATE, 1, SpearPillarDialga_TimeEmanatesFromRift
 * GoToIfSet FLAG_CAUGHT_DIALGA, SpearPillarDialga_TimeEmanatesFromRift
 * Message SpearPillarDialga_Text_WillYouChallengeDialga
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, SpearPillarDialga_RiftEnd
 * PlayCry SPECIES_DIALGA
 * Message SpearPillarDialga_Text_DialgaCry
 * WaitCry
 * CloseMessage
 * StartLegendaryBattle SPECIES_DIALGA, 70
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, SpearPillarDialga_BlackOut
 * SetVar VAR_SPEAR_PILLAR_DIALGA_STATE, 1
 * CheckDidNotCapture VAR_RESULT
 * CallIfEq VAR_RESULT, FALSE, SpearPillarDialga_SetFlagCaughtDialga
 * ReleaseAll
 * End
 * ```
 */
internal object SpearPillarDialga_Rift : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SpearPillarDialga_Rift")
}

/**
 * Not ported yet. Decomp `SpearPillarDialga_OnTransition`:
 * ```
 * Call SpearPillarDialga_TryEnableHallOfOrigin
 * End
 * ```
 */
internal object SpearPillarDialga_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SpearPillarDialga_OnTransition")
}

/** Script ids on `MAP_HEADER_SPEAR_PILLAR_DIALGA`, keyed `region:bank:map:id`. */
internal val SpearPillarDialgaScripts: Map<String, Script> =
    mapOf(
        "3:2:72:1" to SpearPillarDialga_Rift,
        "3:2:72:2" to SpearPillarDialga_OnTransition,
    )
