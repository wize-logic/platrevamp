package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route212North
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route212North_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212North.MrBacklotLikesVisitors)
}

/**
 * Not ported yet. Decomp `Route212North_ArrowSignpostHearthomeCity`:
 * ```
 * ShowArrowSign Route212North_Text_SignHearthomeCity
 * End
 * ```
 */
internal object Route212North_ArrowSignpostHearthomeCity : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route212North_ArrowSignpostHearthomeCity")
}

/**
 * Not ported yet. Decomp `Route212North_SignboardPokemonMansion`:
 * ```
 * ShowLandmarkSign Route212North_Text_SignPokemonMansion
 * End
 * ```
 */
internal object Route212North_SignboardPokemonMansion : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route212North_SignboardPokemonMansion")
}

/**
 * Not ported yet. Decomp `Route212North_TrainerTipsSignpost`:
 * ```
 * ShowScrollingSign Route212North_Text_TrainerTipsReorganizeItems
 * End
 * ```
 */
internal object Route212North_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route212North_TrainerTipsSignpost")
}

internal object Route212North_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212North.FindAttractiveTree)
}

internal object Route212North_PolicemanBobby : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212North.SayHiToPolicemen)
}

internal object Route212North_PolicemanAlex : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212North.PatrolsDayAndNight)
}

internal object Route212North_PolicemanDylan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212North.WorkingHard)
}

internal object Route212North_PolicemanCaleb : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212North.PatrolTooMuch)
}

/**
 * Not ported yet. Decomp `Route212North_OnTransition`:
 * ```
 * GetTimeOfDay VAR_MAP_LOCAL_0x00
 * GoToIfInRange VAR_MAP_LOCAL_0x00, TIMEOFDAY_MORNING, TIMEOFDAY_TWILIGHT, Route212North_SetPolicemenNoBattle
 * GoToIfInRange VAR_MAP_LOCAL_0x00, TIMEOFDAY_NIGHT, TIMEOFDAY_LATE_NIGHT, Route212North_SetPolicemenBattle
 * End
 * ```
 */
internal object Route212North_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route212North_OnTransition")
}

/** Script ids on `MAP_HEADER_ROUTE_212_NORTH`, keyed `region:bank:map:id`. */
internal val Route212NorthScripts: Map<String, Script> =
    mapOf(
        "3:1:111:1" to Route212North_Youngster,
        "3:1:111:2" to Route212North_ArrowSignpostHearthomeCity,
        "3:1:111:3" to Route212North_SignboardPokemonMansion,
        "3:1:111:4" to Route212North_TrainerTipsSignpost,
        "3:1:111:5" to Route212North_Collector,
        "3:1:111:6" to Route212North_PolicemanBobby,
        "3:1:111:7" to Route212North_PolicemanAlex,
        "3:1:111:8" to Route212North_PolicemanDylan,
        "3:1:111:9" to Route212North_PolicemanCaleb,
        "3:1:111:10" to Route212North_OnTransition,
    )
