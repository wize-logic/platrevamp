package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PoketchCo1f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.PoketchApp
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * The president, who hands out apps on badge count. Memo Pad is roster id 2, so that gift is
 * already on the device; marking map / link searcher / move tester are stock extras at 3 / 5 / 7
 * badges.
 */
internal object PoketchCo1F_PoketchCoPresident : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(PoketchCo1f.PoketchCo1F_Text_PresidentOfPoketchCompany)
    if (ctx.countBadgesAcquired() == 0) {
      ctx.say(PoketchCo1f.PoketchCo1F_Text_NewAppWhenYouGetAGymBadge)
      return
    }
    if (!ctx.isPoketchAppRegistered(PoketchApp.MEMOPAD)) {
      if (ctx.countBadgesAcquired() >= 1) {
        ctx.say(PoketchCo1f.PoketchCo1F_Text_IveDevelopedANewApp)
        ctx.registerPoketchApp(PoketchApp.MEMOPAD)
        ctx.say(PoketchCo1f.PoketchCo1F_Text_ThatsTheMemoPad)
      } else {
        ctx.say(PoketchCo1f.PoketchCo1F_Text_NewAppWhenYouGetAGymBadge)
      }
      return
    }
    if (!ctx.isPoketchAppRegistered(PoketchApp.MARKINGMAP)) {
      if (ctx.countBadgesAcquired() >= 3) {
        ctx.say(PoketchCo1f.PoketchCo1F_Text_IveDevelopedAnotherApp)
        ctx.registerPoketchApp(PoketchApp.MARKINGMAP)
        ctx.say(PoketchCo1f.PoketchCo1F_Text_MapDisplayedIsConvenient)
      } else {
        ctx.say(PoketchCo1f.PoketchCo1F_Text_NewAppWhenYouGetThreeBadges)
      }
      return
    }
    if (!ctx.isPoketchAppRegistered(PoketchApp.LINKSEARCHER)) {
      if (ctx.countBadgesAcquired() >= 5) {
        ctx.say(PoketchCo1f.PoketchCo1F_Text_IveDevelopedYetAnotherApp)
        ctx.registerPoketchApp(PoketchApp.LINKSEARCHER)
        ctx.say(PoketchCo1f.PoketchCo1F_Text_KnowHowManyPeopleAreCommunicating)
      } else {
        ctx.say(PoketchCo1f.PoketchCo1F_Text_NewAppWhenYouGetFiveBadges)
      }
      return
    }
    if (!ctx.isPoketchAppRegistered(PoketchApp.MOVETESTER)) {
      if (ctx.countBadgesAcquired() >= 7) {
        ctx.say(PoketchCo1f.PoketchCo1F_Text_IveDevelopedStillYetAnotherApp)
        ctx.registerPoketchApp(PoketchApp.MOVETESTER)
        ctx.say(PoketchCo1f.PoketchCo1F_Text_CheckTypeMatchups)
      } else {
        ctx.say(PoketchCo1f.PoketchCo1F_Text_NewAppWhenYouGetSevenBadges)
      }
      return
    }
    if (ctx.hasItem(Items.POKE_RADAR)) {
      ctx.say(PoketchCo1f.PoketchCo1F_Text_ShouldISolicitNewPoketchIdeas)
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
