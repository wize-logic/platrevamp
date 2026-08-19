package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route228SouthHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route228SouthHouse_Gentleman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message Route228SouthHouse_Text_LendAnEar
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route228SouthHouse_ShouldntBurdenYou
 * GoToIfEq VAR_RESULT, MENU_NO, Route228SouthHouse_PayMeNoHeed
 * End
 * ```
 */
internal object Route228SouthHouse_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route228SouthHouse_Gentleman")
}

internal object Route228SouthHouse_BooksSpace : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route228SouthHouse.SpaceAndTheGalaxies)
}

internal object Route228SouthHouse_BooksTime : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route228SouthHouse.BeyondTimeAndSpace)
}

internal object Route228SouthHouse_BooksMind : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route228SouthHouse.MindAndMatter)
}

internal object Route228SouthHouse_BooksMachines : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(Route228SouthHouse.MachinesAndTheirConstruction)
}

/** Script ids on `MAP_HEADER_ROUTE_228_SOUTH_HOUSE`, keyed `region:bank:map:id`. */
internal val Route228SouthHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:247:1" to Route228SouthHouse_Gentleman,
        "3:1:247:2" to Route228SouthHouse_BooksSpace,
        "3:1:247:3" to Route228SouthHouse_BooksTime,
        "3:1:247:4" to Route228SouthHouse_BooksMind,
        "3:1:247:5" to Route228SouthHouse_BooksMachines,
    )
