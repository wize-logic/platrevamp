package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `IronIslandHouse_OnTransition`:
 * ```
 * GoToIfSet FLAG_RECEIVED_IRON_ISLAND_HOUSE_METAL_COAT, IronIslandHouse_HideByron
 * GetNationalDexEnabled VAR_MAP_LOCAL_0x00
 * CallIfEq VAR_MAP_LOCAL_0x00, TRUE, IronIslandHouse_ShowByron
 * End
 * ```
 */
internal object IronIslandHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandHouse_OnTransition")
}

/**
 * Not ported yet. Decomp `IronIslandHouse_Byron`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message IronIslandHouse_Text_TakeApology
 * SetVar VAR_0x8004, ITEM_METAL_COAT
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, IronIslandHouse_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_IRON_ISLAND_HOUSE_METAL_COAT
 * Message IronIslandHouse_Text_EvolveUsingMetalCoat
 * CloseMessage
 * GetPlayerDir VAR_0x8004
 * GoToIfEq VAR_0x8004, DIR_WEST, IronIslandHouse_ByronLeaveNorthWest
 * GoToIfEq VAR_0x8004, DIR_EAST, IronIslandHouse_ByronLeaveSouthEast
 * GoToIfEq VAR_0x8004, DIR_NORTH, IronIslandHouse_ByronLeaveNorthWest
 * GoToIfEq VAR_0x8004, DIR_SOUTH, IronIslandHouse_ByronLeaveSouthEast
 * End
 * ```
 */
internal object IronIslandHouse_Byron : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandHouse_Byron")
}

/** Script ids on `MAP_HEADER_IRON_ISLAND_HOUSE`, keyed `region:bank:map:id`. */
internal val IronIslandHouseScripts: Map<String, Script> =
    mapOf(
        "3:2:2:1" to IronIslandHouse_OnTransition,
        "3:2:2:2" to IronIslandHouse_Byron,
    )
