package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `OldChateauBackMiddleEastRoom_OnTransition`:
 * ```
 * CheckShouldShowGhost 25, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, 1, OldChateauBackMiddleEastRoom_ShowTwin
 * SetFlag FLAG_HIDE_OLD_CHATEAU_BACK_MIDDLE_EAST_ROOM_TWIN
 * End
 * ```
 */
internal object OldChateauBackMiddleEastRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port OldChateauBackMiddleEastRoom_OnTransition")
}

/**
 * Not ported yet. Decomp `OldChateauBackMiddleEastRoom_OnFrame_TwinLeave`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_TWIN, OldChateauBackMiddleEastRoom_Movement_TwinLeave
 * WaitMovement
 * SetFlag FLAG_HIDE_OLD_CHATEAU_BACK_MIDDLE_EAST_ROOM_TWIN
 * RemoveObject LOCALID_TWIN
 * SetVar VAR_OLD_CHATEAU_BACK_MIDDLE_EAST_ROOM_TWIN_STATE, 0
 * ReleaseAll
 * End
 * ```
 */
internal object OldChateauBackMiddleEastRoom_OnFrame_TwinLeave : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port OldChateauBackMiddleEastRoom_OnFrame_TwinLeave")
}

/** Script ids on `MAP_HEADER_OLD_CHATEAU_BACK_MIDDLE_EAST_ROOM`, keyed `region:bank:map:id`. */
internal val OldChateauBackMiddleEastRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:46:1" to OldChateauBackMiddleEastRoom_OnTransition,
        "3:1:46:2" to OldChateauBackMiddleEastRoom_OnFrame_TwinLeave,
    )
