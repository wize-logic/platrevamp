package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FullmoonIslandForest_Dummy1`:
 * ```
 * End
 * ```
 */
internal object FullmoonIslandForest_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FullmoonIslandForest_Dummy1")
}

/**
 * Not ported yet. Decomp `FullmoonIslandForest_Cresselia`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * DrawPokemonPreview SPECIES_CRESSELIA, GENDER_FEMALE
 * WaitABPress
 * RemovePokemonPreview
 * PlayCry SPECIES_CRESSELIA
 * GetPlayerDir VAR_RESULT
 * CallIfEq VAR_RESULT, DIR_NORTH, FullmoonIslandForest_CresseliaMoveAwayForLunarWing
 * ReleaseObject LOCALID_CRESSELIA
 * FlickerObject LOCALID_CRESSELIA, 6, 8
 * LockObject LOCALID_CRESSELIA
 * SetFlag FLAG_HIDE_FULLMOON_ISLAND_FOREST_CRESSELIA
 * RemoveObject LOCALID_CRESSELIA
 * ActivateRoamingPokemon ROAMING_SLOT_CRESSELIA
 * GoToIfEq VAR_ROAMING_CRESSELIA_STATE, ROAMER_STATE_RESET, FullmoonIslandForest_ResetCresseliaRoamingState
 * ClearFlag FLAG_OBTAINED_FULLMOON_ISLAND_FOREST_LUNAR_WING
 * AddObject LOCALID_ITEM_LUNAR_WING
 * SetFlag FLAG_MET_CRESSELIA
 * Message FullmoonIslandForest_Text_SomethingSparkling
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object FullmoonIslandForest_Cresselia : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FullmoonIslandForest_Cresselia")
}

/** Script ids on `MAP_HEADER_FULLMOON_ISLAND_FOREST`, keyed `region:bank:map:id`. */
internal val FullmoonIslandForestScripts: Map<String, Script> =
    mapOf(
        "3:1:5:1" to FullmoonIslandForest_Dummy1,
        "3:1:5:2" to FullmoonIslandForest_Cresselia,
    )
