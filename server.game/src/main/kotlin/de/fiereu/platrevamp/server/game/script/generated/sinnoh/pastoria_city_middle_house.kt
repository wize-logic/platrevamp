package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityMiddleHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PastoriaCityMiddleHouse_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityMiddleHouse.FemaleCombeeEvolves)
}

/**
 * Not ported yet. Decomp `PastoriaCityMiddleHouse_BugCatcher`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_PASTORIA_CITY_MIDDLE_HOUSE_MACHO_BRACE, PastoriaCityMiddleHouse_YoureGood
 * GoToIfSet FLAG_TALKED_TO_PASTORIA_CITY_MIDDLE_HOUSE_BUG_CATCHER, PastoriaCityMiddleHouse_HandlePartyCombeeGenderCount
 * Message PastoriaCityMiddleHouse_Text_CatchBothGendersCombee
 * SetFlag FLAG_TALKED_TO_PASTORIA_CITY_MIDDLE_HOUSE_BUG_CATCHER
 * GoTo PastoriaCityMiddleHouse_BugCatcherEnd
 * End
 * ```
 */
internal object PastoriaCityMiddleHouse_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityMiddleHouse_BugCatcher")
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_MIDDLE_HOUSE`, keyed `region:bank:map:id`. */
internal val PastoriaCityMiddleHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:128:1" to PastoriaCityMiddleHouse_OldMan,
        "3:0:128:2" to PastoriaCityMiddleHouse_BugCatcher,
    )
