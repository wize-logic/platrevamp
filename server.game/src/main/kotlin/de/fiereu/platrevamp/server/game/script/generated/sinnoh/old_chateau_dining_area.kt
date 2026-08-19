package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `OldChateauDiningArea_OnTransition`:
 * ```
 * CheckShouldShowGhost 10, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, 1, OldChateauDiningArea_ShowOldMan
 * SetFlag FLAG_HIDE_OLD_CHATEAU_DINING_AREA_OLD_MAN
 * End
 * ```
 */
internal object OldChateauDiningArea_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OldChateauDiningArea_OnTransition")
}

/**
 * Not ported yet. Decomp `OldChateauDiningArea_OnFrame_OldManLeave`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, OldChateauDiningArea_Movement_PlayerWatchOldManLeave
 * ApplyMovement LOCALID_OLD_MAN, OldChateauDiningArea_Movement_OldManLeave
 * WaitMovement
 * SetFlag FLAG_HIDE_OLD_CHATEAU_DINING_AREA_OLD_MAN
 * RemoveObject LOCALID_OLD_MAN
 * SetVar VAR_OLD_CHATEAU_DINING_AREA_OLD_MAN_STATE, 0
 * ReleaseAll
 * End
 * ```
 */
internal object OldChateauDiningArea_OnFrame_OldManLeave : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port OldChateauDiningArea_OnFrame_OldManLeave")
}

/** Script ids on `MAP_HEADER_OLD_CHATEAU_DINING_AREA`, keyed `region:bank:map:id`. */
internal val OldChateauDiningAreaScripts: Map<String, Script> =
    mapOf(
        "3:1:40:1" to OldChateauDiningArea_OnTransition,
        "3:1:40:2" to OldChateauDiningArea_OnFrame_OldManLeave,
    )
