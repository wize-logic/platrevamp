package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonTownEastHouse_NinjaBoy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfUnset FLAG_RECEIVED_SOLACEON_TOWN_EAST_HOUSE_SEAL_CASE, SolaceonTownEastHouse_YouDontHaveASealCase
 * CallIfUnset FLAG_MAP_LOCAL_0x01, SolaceonTownEastHouse_SetVarFormNone
 * CheckPartyHasSpecies VAR_RESULT, SPECIES_UNOWN
 * GoToIfEq VAR_RESULT, TRUE, SolaceonTownEastHouse_CheckUnownForm
 * Message SolaceonTownEastHouse_Text_GiveUnownForSeals
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SolaceonTownEastHouse_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownEastHouse_NinjaBoy")
}

/**
 * Not ported yet. Decomp `SolaceonTownEastHouse_PokefanF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_SOLACEON_TOWN_EAST_HOUSE_SEAL_CASE, SolaceonTownEastHouse_IllExplainHowSealsWork
 * Message SolaceonTownEastHouse_Text_YouDontHaveASealCase
 * SetVar VAR_0x8004, ITEM_SEAL_CASE
 * SetVar VAR_0x8005, 1
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_SOLACEON_TOWN_EAST_HOUSE_SEAL_CASE
 * Call SolaceonTownEastHouse_GiveRandomSeals
 * Message SolaceonTownEastHouse_Text_IllExplainHowSealsWork
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SolaceonTownEastHouse_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownEastHouse_PokefanF")
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val SolaceonTownEastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:185:1" to SolaceonTownEastHouse_NinjaBoy,
        "3:1:185:2" to SolaceonTownEastHouse_PokefanF,
    )
