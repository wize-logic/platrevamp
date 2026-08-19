package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FlowerParadise_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_FLOWER_PARADISE
 * GetNationalDexEnabled VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, FlowerParadise_HideShaymin
 * CheckItem ITEM_OAKS_LETTER, 1, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, FlowerParadise_HideShaymin
 * CheckDistributionEvent DISTRIBUTION_EVENT_SHAYMIN, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, FlowerParadise_HideShaymin
 * GoToIfSet FLAG_CAUGHT_SHAYMIN, FlowerParadise_HideShaymin
 * ClearFlag FLAG_HIDE_FLOWER_PARADISE_SHAYMIN
 * End
 * ```
 */
internal object FlowerParadise_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FlowerParadise_OnTransition")
}

/**
 * Not ported yet. Decomp `FlowerParadise_OnLoad`:
 * ```
 * GoToIfSet FLAG_MAP_LOCAL_REMOVE_OBJECT, FlowerParadise_RemoveShaymin
 * End
 * ```
 */
internal object FlowerParadise_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FlowerParadise_OnLoad")
}

/**
 * Not ported yet. Decomp `FlowerParadise_Shaymin`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * PlayCry SPECIES_SHAYMIN
 * Message FlowerParadise_Text_KyuuUuhn
 * CloseMessage
 * SetFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * StartFatefulEncounter SPECIES_SHAYMIN, 30
 * ClearFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, FlowerParadise_BlackOut
 * CheckDidNotCapture VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, FlowerParadise_ShayminDisappearedAmongFlowers
 * SetFlag FLAG_CAUGHT_SHAYMIN
 * ReleaseAll
 * End
 * ```
 */
internal object FlowerParadise_Shaymin : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FlowerParadise_Shaymin")
}

/** Script ids on `MAP_HEADER_FLOWER_PARADISE`, keyed `region:bank:map:id`. */
internal val FlowerParadiseScripts: Map<String, Script> =
    mapOf(
        "3:1:18:1" to FlowerParadise_OnTransition,
        "3:1:18:2" to FlowerParadise_OnLoad,
        "3:1:18:3" to FlowerParadise_Shaymin,
    )
