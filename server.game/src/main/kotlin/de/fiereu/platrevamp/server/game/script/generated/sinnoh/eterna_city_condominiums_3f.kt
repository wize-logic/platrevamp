package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityCondominiums3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object EternaCityCondominiums3F_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityCondominiums3f.EternaCityCondominiums3F_Text_GatheredUpBerries)
}

internal object EternaCityCondominiums3F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityCondominiums3f.EternaCityCondominiums3F_Text_BadgesFromGymsOrContestWins)
}

internal object EternaCityCondominiums3F_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityCondominiums3f.EternaCityCondominiums3F_Text_ImGonnaTakeYourFlag)
}

internal object EternaCityCondominiums3F_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(EternaCityCondominiums3f.EternaCityCondominiums3F_Text_ISetSomeTraps)
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_CONDOMINIUMS_3F`, keyed `region:bank:map:id`. */
internal val EternaCityCondominiums3fScripts: Map<String, Script> =
    mapOf(
        "3:0:78:1" to EternaCityCondominiums3F_BugCatcher,
        "3:0:78:2" to EternaCityCondominiums3F_PokefanM,
        "3:0:78:3" to EternaCityCondominiums3F_SchoolKidM,
        "3:0:78:4" to EternaCityCondominiums3F_NinjaBoy,
    )
