package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PoketchCo1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * The president, who hands out apps on badge count. Zero badges is the "new app when you get a
 * gym badge" line. Any badges skip the gift and take the "all sorts of people give apps" line,
 * rather than inventing an app id.
 */
internal object PoketchCo1F_PoketchCoPresident : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(PoketchCo1f.PoketchCo1F_Text_PresidentOfPoketchCompany)
    if (ctx.countBadgesAcquired() == 0) {
      ctx.say(PoketchCo1f.PoketchCo1F_Text_NewAppWhenYouGetAGymBadge)
    } else {
      ctx.say(PoketchCo1f.PoketchCo1F_Text_AllSortsOfPeopleGivePoketchApps)
    }
  }
}

internal object PoketchCo1F_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PoketchCo1f.PoketchCo1F_Text_IWillKeepDeveloping)
}

internal object PoketchCo1F_Receptionist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PoketchCo1f.PoketchCo1F_Text_WelcomeToThePoketchCompany)
}

internal object PoketchCo1F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PoketchCo1f.PoketchCo1F_Text_HeyDoYouWatchTV)
}

/**
 * Not ported yet. Decomp `PoketchCo1F_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_THE_POKETCH_WATCH, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, 0, PoketchCo1F_HideReporter
 * GoToIfLt VAR_JUBILIFE_CITY_STATE, 2, PoketchCo1F_HideReporter
 * ClearFlag FLAG_HIDE_POKETCH_CO_1F_REPORTER
 * End
 * ```
 */
internal object PoketchCo1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PoketchCo1F_OnTransition")
}

/** Script ids on `MAP_HEADER_POKETCH_CO_1F`, keyed `region:bank:map:id`. */
internal val PoketchCo1fScripts: Map<String, Script> =
    mapOf(
        "3:0:8:1" to PoketchCo1F_PoketchCoPresident,
        "3:0:8:2" to PoketchCo1F_ScientistM,
        "3:0:8:3" to PoketchCo1F_Receptionist,
        "3:0:8:4" to PoketchCo1F_Lass,
        "3:0:8:5" to PoketchCo1F_OnTransition,
    )
