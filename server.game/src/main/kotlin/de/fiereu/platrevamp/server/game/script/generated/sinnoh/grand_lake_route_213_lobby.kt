package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GrandLakeRoute213Lobby
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GrandLakeRoute213Lobby_OnTransition`:
 * ```
 * End
 * ```
 */
internal object GrandLakeRoute213Lobby_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GrandLakeRoute213Lobby_OnTransition")
}

/**
 * Not ported yet. Decomp `GrandLakeRoute213Lobby_Policeman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message GrandLakeRoute213Lobby_Text_YouMayRest
 * CloseMessage
 * FadeScreenOut
 * WaitFadeScreen
 * PlayFanfare SEQ_ASA_sseq
 * WaitFanfare
 * HealParty
 * FadeScreenIn
 * WaitFadeScreen
 * Message GrandLakeRoute213Lobby_Text_RestoredYourPokemon
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object GrandLakeRoute213Lobby_Policeman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GrandLakeRoute213Lobby_Policeman")
}

internal object GrandLakeRoute213Lobby_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GrandLakeRoute213Lobby.HotelIsSoRomantic)
}

/**
 * Not ported yet. Decomp `GrandLakeRoute213Lobby_Looker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * GoToIfSet FLAG_TALKED_TO_GRAND_LAKE_ROUTE_213_LOBBY_LOOKER, GrandLakeRoute213Lobby_IWillSearchInside
 * SetFlag FLAG_TALKED_TO_GRAND_LAKE_ROUTE_213_LOBBY_LOOKER
 * FacePlayer
 * Message GrandLakeRoute213Lobby_Text_GoSearchOutside
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object GrandLakeRoute213Lobby_Looker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GrandLakeRoute213Lobby_Looker")
}

/** Script ids on `MAP_HEADER_GRAND_LAKE_ROUTE_213_LOBBY`, keyed `region:bank:map:id`. */
internal val GrandLakeRoute213LobbyScripts: Map<String, Script> =
    mapOf(
        "3:1:120:1" to GrandLakeRoute213Lobby_OnTransition,
        "3:1:120:2" to GrandLakeRoute213Lobby_Policeman,
        "3:1:120:3" to GrandLakeRoute213Lobby_AceTrainerF,
        "3:1:120:4" to GrandLakeRoute213Lobby_Looker,
    )
