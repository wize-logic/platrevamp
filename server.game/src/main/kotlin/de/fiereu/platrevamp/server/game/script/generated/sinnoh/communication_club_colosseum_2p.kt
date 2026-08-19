package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CommunicationClubColosseum2P_OnTransition`:
 * ```
 * FieldCommEnterBattleRoom
 * End
 * ```
 */
internal object CommunicationClubColosseum2P_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port CommunicationClubColosseum2P_OnTransition")
}

/** Script ids on `MAP_HEADER_COMMUNICATION_CLUB_COLOSSEUM_2P`, keyed `region:bank:map:id`. */
internal val CommunicationClubColosseum2pScripts: Map<String, Script> =
    mapOf(
        "3:1:76:1" to CommunicationClubColosseum2P_OnTransition,
    )
