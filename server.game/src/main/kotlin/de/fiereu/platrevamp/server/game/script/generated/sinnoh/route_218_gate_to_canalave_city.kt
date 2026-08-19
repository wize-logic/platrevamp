package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route218GateToCanalaveCity
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route218GateToCanalaveCity_Policeman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route218GateToCanalaveCity.ISureAmThirsty)
}

/**
 * Not ported yet. Decomp `Route218GateToCanalaveCity_CoordEvent_ScientistM`:
 * ```
 * LockAll
 * Call Route218GateToCanalaveCity_ScientistMWalkToPlayer
 * BufferPlayerName 0
 * BufferCounterpartName 1
 * GetPlayerGender VAR_RESULT
 * GoToIfEq VAR_RESULT, GENDER_MALE, Route218GateToCanalaveCity_UpgradeYourPokedexMale
 * GoTo Route218GateToCanalaveCity_UpgradeYourPokedexFemale
 * End
 * ```
 */
internal object Route218GateToCanalaveCity_CoordEvent_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route218GateToCanalaveCity_CoordEvent_ScientistM")
}

/** Script ids on `MAP_HEADER_ROUTE_218_GATE_TO_CANALAVE_CITY`, keyed `region:bank:map:id`. */
internal val Route218GateToCanalaveCityScripts: Map<String, Script> =
    mapOf(
        "3:1:134:1" to Route218GateToCanalaveCity_Policeman,
        "3:1:134:2" to Route218GateToCanalaveCity_CoordEvent_ScientistM,
    )
