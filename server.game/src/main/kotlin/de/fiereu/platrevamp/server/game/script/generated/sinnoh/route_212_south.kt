package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route212South
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route212South_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212South.CrossLogsOnBike)
}

internal object Route212South_Lady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212South.ImNotStuck)
}

internal object Route212South_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212South.HowAboutPokemonMansion)
}

/**
 * Not ported yet. Decomp `Route212South_ArrowSignpostPastoriaCity`:
 * ```
 * ShowArrowSign Route212South_Text_SignPastoriaCity
 * End
 * ```
 */
internal object Route212South_ArrowSignpostPastoriaCity : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route212South_ArrowSignpostPastoriaCity")
}

/**
 * Not ported yet. Decomp `Route212South_SignboardShardsWanted`:
 * ```
 * ShowLandmarkSign Route212South_Text_SignShardsWanted
 * End
 * ```
 */
internal object Route212South_SignboardShardsWanted : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route212South_SignboardShardsWanted")
}

internal object Route212South_PolicemanDanny : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212South.ConstantPatrol)
}

/**
 * Not ported yet. Decomp `Route212South_OnTransition`:
 * ```
 * GetTimeOfDay VAR_MAP_LOCAL_0x00
 * GoToIfInRange VAR_MAP_LOCAL_0x00, TIMEOFDAY_MORNING, TIMEOFDAY_TWILIGHT, Route212South_SetPolicemanNoBattle
 * GoToIfInRange VAR_MAP_LOCAL_0x00, TIMEOFDAY_NIGHT, TIMEOFDAY_LATE_NIGHT, Route212South_SetPolicemanBattle
 * End
 * ```
 */
internal object Route212South_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route212South_OnTransition")
}

/**
 * Not ported yet. Decomp `Route212South_TrainerTipsSignpost`:
 * ```
 * ShowScrollingSign Route212South_Text_TrainerTipsBog
 * End
 * ```
 */
internal object Route212South_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route212South_TrainerTipsSignpost")
}

/** Script ids on `MAP_HEADER_ROUTE_212_SOUTH`, keyed `region:bank:map:id`. */
internal val Route212SouthScripts: Map<String, Script> =
    mapOf(
        "3:1:115:1" to Route212South_SchoolKidM,
        "3:1:115:2" to Route212South_Lady,
        "3:1:115:3" to Route212South_Collector,
        "3:1:115:4" to Route212South_ArrowSignpostPastoriaCity,
        "3:1:115:5" to Route212South_SignboardShardsWanted,
        "3:1:115:6" to Route212South_PolicemanDanny,
        "3:1:115:7" to Route212South_OnTransition,
        "3:1:115:8" to Route212South_TrainerTipsSignpost,
    )
