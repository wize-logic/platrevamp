package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route226House
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route226House_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_THE_MEISTERS_HOUSE
 * End
 * ```
 */
internal object Route226House_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route226House_OnTransition")
}

/**
 * Not ported yet. Decomp `Route226House_Meister`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_TRADED_FOR_FOPPA_MAGIKARP, Route226House_MakeFriendsAnywhere
 * GoToIfSet FLAG_ENABLED_POKEDEX_LANGUAGE_DETECTION, Route226House_AskTrade
 * Message Route226House_Text_ImTheMeister
 * TurnOnPokedexLanguageDetection
 * SetFlag FLAG_ENABLED_POKEDEX_LANGUAGE_DETECTION
 * Message Route226House_Text_PowerUpPokedex
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route226House_Meister : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route226House_Meister")
}

internal object Route226House_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route226House.VisitedOver150Countries)
}

/** Script ids on `MAP_HEADER_ROUTE_226_HOUSE`, keyed `region:bank:map:id`. */
internal val Route226HouseScripts: Map<String, Script> =
    mapOf(
        "3:1:243:1" to Route226House_OnTransition,
        "3:1:243:2" to Route226House_Meister,
        "3:1:243:3" to Route226House_BgSign,
    )
