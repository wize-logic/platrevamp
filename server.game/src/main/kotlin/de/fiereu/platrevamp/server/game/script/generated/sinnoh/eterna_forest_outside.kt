package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaForestOutside_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_ETERNA_FOREST
 * End
 * ```
 */
internal object EternaForestOutside_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaForestOutside_OnTransition")
}

/**
 * Not ported yet. Decomp `EternaForestOutside_Dummy2`:
 * ```
 * ShowLandmarkSign EternaForestOutside_Text_Dummy2
 * End
 * ```
 */
internal object EternaForestOutside_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaForestOutside_Dummy2")
}

/**
 * Not ported yet. Decomp `EternaForestOutside_Dummy3`:
 * ```
 * ShowScrollingSign EternaForestOutside_Text_Dummy3
 * End
 * ```
 */
internal object EternaForestOutside_Dummy3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaForestOutside_Dummy3")
}

/**
 * Not ported yet. Decomp `EternaForestOutside_PokemonBreederF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ETERNA_FOREST_OUTSIDE_ACCESSORY_BIG_TREE, EternaForestOutside_ITradeBerriesForAccessories
 * SetVar VAR_0x8004, ACCESSORY_BIG_TREE
 * BufferAccessoryName 0, VAR_0x8004
 * Message EternaForestOutside_Text_AreYouCollectingAccessories
 * SetVar VAR_0x8005, 1
 * Common_GiveAccessoryWaitForConfirm
 * SetFlag FLAG_RECEIVED_ETERNA_FOREST_OUTSIDE_ACCESSORY_BIG_TREE
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object EternaForestOutside_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaForestOutside_PokemonBreederF")
}

/** Script ids on `MAP_HEADER_ETERNA_FOREST_OUTSIDE`, keyed `region:bank:map:id`. */
internal val EternaForestOutsideScripts: Map<String, Script> =
    mapOf(
        "3:0:202:1" to EternaForestOutside_OnTransition,
        "3:0:202:2" to EternaForestOutside_Dummy2,
        "3:0:202:3" to EternaForestOutside_Dummy3,
        "3:0:202:4" to EternaForestOutside_PokemonBreederF,
    )
