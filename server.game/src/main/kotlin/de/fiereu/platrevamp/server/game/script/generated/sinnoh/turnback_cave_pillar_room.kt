package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TurnbackCavePillarRoom_OnTransition`:
 * ```
 * Call TurnbackCavePillarRoom_IncrementVars
 * InitTurnbackCave VAR_TURNBACK_CAVE_PILLARS_SEEN, VAR_TURNBACK_CAVE_ROOMS_VISITED
 * End
 * ```
 */
internal object TurnbackCavePillarRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCavePillarRoom_OnTransition")
}

/**
 * Not ported yet. Decomp `TurnbackCavePillarRoom_Pillar`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8004, VAR_TURNBACK_CAVE_PILLARS_SEEN
 * SetVar VAR_0x8005, VAR_TURNBACK_CAVE_ROOMS_VISITED
 * BufferNumber 0, VAR_0x8004
 * BufferNumber 1, VAR_0x8005
 * Message TurnbackCavePillarRoom_Text_PillarsSeenRoomsVisited
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object TurnbackCavePillarRoom_Pillar : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCavePillarRoom_Pillar")
}

/** Script ids on `MAP_HEADER_TURNBACK_CAVE_PILLAR_ROOM`, keyed `region:bank:map:id`. */
internal val TurnbackCavePillarRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:13:1" to TurnbackCavePillarRoom_OnTransition,
        "3:1:13:2" to TurnbackCavePillarRoom_Pillar,
    )
