package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GrandLakeValorLakefrontWestHouse_GameDirector`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_MAP_LOCAL_0x01, GrandLakeValorLakefrontWestHouse_StoriesAreUnique
 * CheckLocalDexCompleted VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, GrandLakeValorLakefrontWestHouse_ImTheGameDirector
 * GoToIfUnset FLAG_RECEIVED_LOCAL_DEX_DIPLOMA, GrandLakeValorLakefrontWestHouse_ShowLocalDexDiploma
 * CheckNationalDexCompleted VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, GrandLakeValorLakefrontWestHouse_ShowLocalDexDiploma
 * GoTo GrandLakeValorLakefrontWestHouse_ShowNationalDexDiploma
 * ```
 */
internal object GrandLakeValorLakefrontWestHouse_GameDirector : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port GrandLakeValorLakefrontWestHouse_GameDirector")
}

/** Script ids on `MAP_HEADER_GRAND_LAKE_VALOR_LAKEFRONT_WEST_HOUSE`, keyed `region:bank:map:id`. */
internal val GrandLakeValorLakefrontWestHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:83:1" to GrandLakeValorLakefrontWestHouse_GameDirector,
    )
