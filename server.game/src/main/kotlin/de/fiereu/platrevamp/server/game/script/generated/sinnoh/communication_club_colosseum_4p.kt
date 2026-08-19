package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CommunicationClubColosseum4P_OnTransition`:
 * ```
 * FieldCommEnterBattleRoom
 * End
 * ```
 */
internal object CommunicationClubColosseum4P_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port CommunicationClubColosseum4P_OnTransition")
}

/** Script ids on `MAP_HEADER_COMMUNICATION_CLUB_COLOSSEUM_4P`, keyed `region:bank:map:id`. */
internal val CommunicationClubColosseum4pScripts: Map<String, Script> =
    mapOf(
        "3:1:77:1" to CommunicationClubColosseum4P_OnTransition,
    )
