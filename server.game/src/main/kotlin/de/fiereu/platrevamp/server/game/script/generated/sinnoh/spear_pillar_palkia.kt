package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SpearPillarPalkia_Rift`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfGe VAR_SPEAR_PILLAR_PALKIA_STATE, 1, SpearPillarPalkia_SpaceEmanatesFromRift
 * GoToIfSet FLAG_CAUGHT_PALKIA, SpearPillarPalkia_SpaceEmanatesFromRift
 * Message SpearPillarPalkia_Text_WillYouChallengePalkia
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, SpearPillarPalkia_RiftEnd
 * PlayCry SPECIES_PALKIA
 * Message SpearPillarPalkia_Text_PalkiaCry
 * WaitCry
 * CloseMessage
 * StartLegendaryBattle SPECIES_PALKIA, 70
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, SpearPillarPalkia_BlackOut
 * SetVar VAR_SPEAR_PILLAR_PALKIA_STATE, 1
 * CheckDidNotCapture VAR_RESULT
 * CallIfEq VAR_RESULT, FALSE, SpearPillarPalkia_SetFlagCaughtPalkia
 * ReleaseAll
 * End
 * ```
 */
internal object SpearPillarPalkia_Rift : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SpearPillarPalkia_Rift")
}

/**
 * Not ported yet. Decomp `SpearPillarPalkia_OnTransition`:
 * ```
 * Call SpearPillarPalkia_TryEnableHallOfOrigin
 * End
 * ```
 */
internal object SpearPillarPalkia_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SpearPillarPalkia_OnTransition")
}

/** Script ids on `MAP_HEADER_SPEAR_PILLAR_PALKIA`, keyed `region:bank:map:id`. */
internal val SpearPillarPalkiaScripts: Map<String, Script> =
    mapOf(
        "3:2:73:1" to SpearPillarPalkia_Rift,
        "3:2:73:2" to SpearPillarPalkia_OnTransition,
    )
