package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SandgemTownCounterpartHouse1F_ExpertM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetNationalDexEnabled VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, SandgemTownCounterpartHouse1F_YouveGotANationalPokedex
 * Message SandgemTownCounterpartHouse1F_Text_RowanIsBack
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SandgemTownCounterpartHouse1F_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SandgemTownCounterpartHouse1F_ExpertM")
}

/**
 * Not ported yet. Decomp `SandgemTownCounterpartHouse1F_Twin`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetNationalDexEnabled VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, SandgemTownCounterpartHouse1F_TwinNationalDex
 * GoTo SandgemTownCounterpartHouse1F_SameAsMyBigSibling
 * ```
 */
internal object SandgemTownCounterpartHouse1F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SandgemTownCounterpartHouse1F_Twin")
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN_COUNTERPART_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val SandgemTownCounterpartHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:1:167:1" to SandgemTownCounterpartHouse1F_ExpertM,
        "3:1:167:2" to SandgemTownCounterpartHouse1F_Twin,
    )
