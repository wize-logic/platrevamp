package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityDPGymLeaderRoom_Fantina`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerDir VAR_RESULT
 * GoToIfEq VAR_RESULT, DIR_NORTH, HearthomeCityDPGymLeaderRoom_FantinaSpinNorth
 * GoToIfEq VAR_RESULT, DIR_SOUTH, HearthomeCityDPGymLeaderRoom_FantinaSpinSouth
 * GoToIfEq VAR_RESULT, DIR_WEST, HearthomeCityDPGymLeaderRoom_FantinaSpinWest
 * GoToIfEq VAR_RESULT, DIR_EAST, HearthomeCityDPGymLeaderRoom_FantinaSpinEast
 * End
 * ```
 */
internal object HearthomeCityDPGymLeaderRoom_Fantina : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityDPGymLeaderRoom_Fantina")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymLeaderRoom_TryGiveTM65`:
 * ```
 * SetVar VAR_0x8004, ITEM_TM65
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, HearthomeCityDPGymLeaderRoom_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_FANTINA_TM65
 * BufferItemName 0, VAR_0x8004
 * BufferTMHMMoveName 1, VAR_0x8004
 * Message HearthomeCityDPGymLeaderRoom_Text_Dummy4
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityDPGymLeaderRoom_TryGiveTM65 : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymLeaderRoom_TryGiveTM65")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymLeaderRoom_BagIsFull`:
 * ```
 * Common_MessageBagIsFull
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityDPGymLeaderRoom_BagIsFull : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityDPGymLeaderRoom_BagIsFull")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymLeaderRoom_FantinaPostBattle`:
 * ```
 * GoToIfUnset FLAG_RECEIVED_FANTINA_TM65, HearthomeCityDPGymLeaderRoom_TryGiveTM65
 * Message HearthomeCityDPGymLeaderRoom_Text_Dummy5
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityDPGymLeaderRoom_FantinaPostBattle : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymLeaderRoom_FantinaPostBattle")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymLeaderRoom_BlackOut`:
 * ```
 * BlackOutFromBattle
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityDPGymLeaderRoom_BlackOut : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityDPGymLeaderRoom_BlackOut")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_DP_GYM_LEADER_ROOM`, keyed `region:bank:map:id`. */
internal val HearthomeCityDpGymLeaderRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:100:1" to HearthomeCityDPGymLeaderRoom_Fantina,
        "3:0:100:2" to HearthomeCityDPGymLeaderRoom_TryGiveTM65,
        "3:0:100:3" to HearthomeCityDPGymLeaderRoom_BagIsFull,
        "3:0:100:4" to HearthomeCityDPGymLeaderRoom_FantinaPostBattle,
        "3:0:100:5" to HearthomeCityDPGymLeaderRoom_BlackOut,
    )
