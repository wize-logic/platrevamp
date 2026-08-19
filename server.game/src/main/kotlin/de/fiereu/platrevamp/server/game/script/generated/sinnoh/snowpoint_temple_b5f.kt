package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SnowpointTempleB5F_OnLoad`:
 * ```
 * GoToIfSet FLAG_MAP_LOCAL_REMOVE_OBJECT, SnowpointTempleB5F_RemoveRegigigas
 * End
 * ```
 */
internal object SnowpointTempleB5F_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SnowpointTempleB5F_OnLoad")
}

/**
 * Not ported yet. Decomp `SnowpointTempleB5F_Regigigas`:
 * ```
 * LockAll
 * PlaySE SE_CONFIRM_sseq_3
 * WaitSE SE_CONFIRM_sseq_3
 * GoToIfSet FLAG_AWAKENED_REGIGIGAS, SnowpointTempleB5F_EncounterRegigigas
 * CheckHasAllLegendaryTitansInParty VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, SnowpointTempleB5F_GatherThreePokemon
 * SetFlag FLAG_AWAKENED_REGIGIGAS
 * BufferPlayerName 0
 * Message SnowpointTempleB5F_Text_KingShallAppear
 * CloseMessage
 * ReleaseObject LOCALID_REGIGIGAS
 * ShakeObject LOCALID_REGIGIGAS, 8, 90, 3, 0
 * LockObject LOCALID_REGIGIGAS
 * GoTo SnowpointTempleB5F_EncounterRegigigas
 * End
 * ```
 */
internal object SnowpointTempleB5F_Regigigas : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SnowpointTempleB5F_Regigigas")
}

/** Script ids on `MAP_HEADER_SNOWPOINT_TEMPLE_B5F`, keyed `region:bank:map:id`. */
internal val SnowpointTempleB5fScripts: Map<String, Script> =
    mapOf(
        "3:1:27:1" to SnowpointTempleB5F_OnLoad,
        "3:1:27:2" to SnowpointTempleB5F_Regigigas,
    )
