package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route212House
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route212House_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_ROUTE_212_MOVE_TUTOR
 * End
 * ```
 */
internal object Route212House_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route212House_OnTransition")
}

internal object Route212House_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212House.DaddyCollectsShards)
}

internal object Route212House_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212House.DaddyLikesBlueShards)
}

internal object Route212House_Diary : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route212House.BlueShardsForMe)
}

/**
 * Not ported yet. Decomp `Route212House_Hiker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message Route212House_Text_WantToTeachMove
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route212House_TryTeachMove
 * GoToIfEq VAR_RESULT, MENU_NO, Route212House_SeeYouThen
 * End
 * ```
 */
internal object Route212House_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route212House_Hiker")
}

/** Script ids on `MAP_HEADER_ROUTE_212_HOUSE`, keyed `region:bank:map:id`. */
internal val Route212HouseScripts: Map<String, Script> =
    mapOf(
        "3:1:116:1" to Route212House_OnTransition,
        "3:1:116:2" to Route212House_Twin,
        "3:1:116:3" to Route212House_Beauty,
        "3:1:116:4" to Route212House_Diary,
        "3:1:116:5" to Route212House_Hiker,
    )
