package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TurnbackCaveGiratinaRoom
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TurnbackCaveGiratinaRoom_OnLoad`:
 * ```
 * GoToIfSet FLAG_MAP_LOCAL_REMOVE_OBJECT, TurnbackCaveGiratinaRoom_RemoveGiratina
 * End
 * ```
 */
internal object TurnbackCaveGiratinaRoom_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCaveGiratinaRoom_OnLoad")
}

/**
 * Not ported yet. Decomp `TurnbackCaveGiratinaRoom_Giratina`:
 * ```
 * LockAll
 * PlaySE SE_CONFIRM_sseq_3
 * WaitSE SE_CONFIRM_sseq_3
 * PlayCry SPECIES_GIRATINA
 * Message TurnbackCaveGiratinaRoom_Text_GiratinaCry
 * CloseMessage
 * SetFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * StartLegendaryBattle SPECIES_GIRATINA, 47
 * ClearFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, TurnbackCaveGiratinaRoom_BlackOut
 * CheckDidNotCapture VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, TurnbackCaveGiratinaRoom_DefeatedGiratina
 * GoTo TurnbackCaveGiratinaRoom_CaughtGiratina
 * End
 * ```
 */
internal object TurnbackCaveGiratinaRoom_Giratina : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCaveGiratinaRoom_Giratina")
}

/**
 * Not ported yet. Decomp `TurnbackCaveGiratinaRoom_Item`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfEq VAR_TURNBACK_CAVE_ROOMS_VISITED, 3, TurnbackCaveGiratinaRoom_SetItemReaperCloth
 * GoToIfLt VAR_TURNBACK_CAVE_ROOMS_VISITED, 15, TurnbackCaveGiratinaRoom_SetItemRareBone
 * SetVar VAR_0x8004, ITEM_STARDUST
 * ```
 */
internal object TurnbackCaveGiratinaRoom_Item : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCaveGiratinaRoom_Item")
}

internal object TurnbackCaveGiratinaRoom_Inscription : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TurnbackCaveGiratinaRoom.PlaceWhereWorldsOverlap)
}

/**
 * Not ported yet. Decomp `TurnbackCaveGiratinaRoom_OnTransition`:
 * ```
 * End
 * ```
 */
internal object TurnbackCaveGiratinaRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCaveGiratinaRoom_OnTransition")
}

/**
 * Not ported yet. Decomp `TurnbackCaveGiratinaRoom_Portal`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message TurnbackCaveGiratinaRoom_Text_GoToDistortionWorld
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, TurnbackCaveGiratinaRoom_GoToDistortionWorld
 * GoTo TurnbackCaveGiratinaRoom_PortalEnd
 * End
 * ```
 */
internal object TurnbackCaveGiratinaRoom_Portal : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCaveGiratinaRoom_Portal")
}

/** Script ids on `MAP_HEADER_TURNBACK_CAVE_GIRATINA_ROOM`, keyed `region:bank:map:id`. */
internal val TurnbackCaveGiratinaRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:14:1" to TurnbackCaveGiratinaRoom_OnLoad,
        "3:1:14:2" to TurnbackCaveGiratinaRoom_Giratina,
        "3:1:14:3" to TurnbackCaveGiratinaRoom_Item,
        "3:1:14:4" to TurnbackCaveGiratinaRoom_Inscription,
        "3:1:14:5" to TurnbackCaveGiratinaRoom_OnTransition,
        "3:1:14:6" to TurnbackCaveGiratinaRoom_Portal,
    )
