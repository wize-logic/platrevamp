package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.dialog.DialogLine
import de.fiereu.platrevamp.dialog.generated.sinnoh.MenuEntries
import de.fiereu.platrevamp.dialog.generated.sinnoh.PoketchCo3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PoketchCo3F_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PoketchCo3f.PoketchCo3F_Text_TheresGenderedModels)
}

internal object PoketchCo3F_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PoketchCo3f.PoketchCo3F_Text_MyHusbandsThePresident)
}

internal object PoketchCo3F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PoketchCo3f.PoketchCo3F_Text_PeopleEverywhereMakeApps)
}

/**
 * The four app-description terminals. The decomp only lists apps the player has registered;
 * this server has no app table, so every app on the terminal is offered. Exit is last.
 */
internal object PoketchCo3F_PCSouthWest : Script {
  override suspend fun run(ctx: ScriptContext) =
      poketchAppCatalog(
          ctx,
          PoketchCo3f.PoketchCo3F_Text_DescriptionsOfPoketchApps1,
          PoketchCo3f.PoketchCo3F_Text_ReadAboutWhichPoketchApp1,
          MenuEntries.DigitalWatch to PoketchCo3f.PoketchCo3F_Text_DescriptionDigitalWatch,
          MenuEntries.AnalogWatch to PoketchCo3f.PoketchCo3F_Text_DescriptionAnalogWatch,
          MenuEntries.Stopwatch to PoketchCo3f.PoketchCo3F_Text_DescriptionStopwatch,
          MenuEntries.KitchenTimer to PoketchCo3f.PoketchCo3F_Text_DescriptionKitchenTimer,
          MenuEntries.AlarmClock to PoketchCo3f.PoketchCo3F_Text_DescriptionAlarmClock,
          MenuEntries.Calendar to PoketchCo3f.PoketchCo3F_Text_DescriptionCalendar,
      )
}

internal object PoketchCo3F_PCSouthMiddle : Script {
  override suspend fun run(ctx: ScriptContext) =
      poketchAppCatalog(
          ctx,
          PoketchCo3f.PoketchCo3F_Text_DescriptionsOfPoketchApps2,
          PoketchCo3f.PoketchCo3F_Text_ReadAboutWhichPoketchApp2,
          MenuEntries.Calculator to PoketchCo3f.PoketchCo3F_Text_DescriptionCalculator,
          MenuEntries.MemoPad to PoketchCo3f.PoketchCo3F_Text_DescriptionMemoPad,
          MenuEntries.FriendshipChecker to PoketchCo3f.PoketchCo3F_Text_DescriptionFriendshipChecker,
          MenuEntries.DayCareChecker to PoketchCo3f.PoketchCo3F_Text_DescriptionDayCareChecker,
          MenuEntries.MatchupChecker to PoketchCo3f.PoketchCo3F_Text_DescriptionMatchupChecker,
          MenuEntries.PokemonHistory to PoketchCo3f.PoketchCo3F_Text_DescriptionPokemonHistory,
          MenuEntries.BerrySearcher to PoketchCo3f.PoketchCo3F_Text_DescriptionBerrySearcher,
      )
}

internal object PoketchCo3F_PCSouthEast : Script {
  override suspend fun run(ctx: ScriptContext) =
      poketchAppCatalog(
          ctx,
          PoketchCo3f.PoketchCo3F_Text_DescriptionsOfPoketchApps3,
          PoketchCo3f.PoketchCo3F_Text_ReadAboutWhichPoketchApp3,
          MenuEntries.PokemonList to PoketchCo3f.PoketchCo3F_Text_DescriptionPokemonList,
          MenuEntries.DotArtist to PoketchCo3f.PoketchCo3F_Text_DescriptionDotArtist,
          MenuEntries.CoinToss to PoketchCo3f.PoketchCo3F_Text_DescriptionCoinToss,
          MenuEntries.Roulette to PoketchCo3f.PoketchCo3F_Text_DescriptionRoulette,
          MenuEntries.ColorChanger to PoketchCo3f.PoketchCo3F_Text_DescriptionColorChanger,
          MenuEntries.MarkingMap to PoketchCo3f.PoketchCo3F_Text_DescriptionMarkingMap,
      )
}

internal object PoketchCo3F_PCNorthWest : Script {
  override suspend fun run(ctx: ScriptContext) =
      poketchAppCatalog(
          ctx,
          PoketchCo3f.PoketchCo3F_Text_DescriptionsOfPoketchApps4,
          PoketchCo3f.PoketchCo3F_Text_ReadAboutWhichPoketchApp4,
          MenuEntries.Pedometer to PoketchCo3f.PoketchCo3F_Text_DescriptionPedometer,
          MenuEntries.Counter to PoketchCo3f.PoketchCo3F_Text_DescriptionCounter,
          MenuEntries.TrainerCounter to PoketchCo3f.PoketchCo3F_Text_DescriptionTrainerCounter,
          MenuEntries.LinkSearcher to PoketchCo3f.PoketchCo3F_Text_DescriptionLinkSearcher,
          MenuEntries.MoveTester to PoketchCo3f.PoketchCo3F_Text_DescriptionMoveTester,
          MenuEntries.DowsingMachine to PoketchCo3f.PoketchCo3F_Text_DescriptionDowsingMachine,
      )
}

private suspend fun poketchAppCatalog(
    ctx: ScriptContext,
    intro: DialogLine,
    which: DialogLine,
    vararg apps: Pair<DialogLine, DialogLine>,
) {
  ctx.say(intro)
  val names = apps.map { it.first } + MenuEntries.PoketchDescriptionsExit
  while (true) {
    val pick = ctx.askList(which, *names.toTypedArray())
    if (pick !in apps.indices) return
    ctx.say(apps[pick].second)
  }
}

/** Script ids on `MAP_HEADER_POKETCH_CO_3F`, keyed `region:bank:map:id`. */
internal val PoketchCo3fScripts: Map<String, Script> =
    mapOf(
        "3:0:10:1" to PoketchCo3F_NinjaBoy,
        "3:0:10:2" to PoketchCo3F_PokefanF,
        "3:0:10:3" to PoketchCo3F_ExpertF,
        "3:0:10:4" to PoketchCo3F_PCSouthWest,
        "3:0:10:5" to PoketchCo3F_PCSouthMiddle,
        "3:0:10:6" to PoketchCo3F_PCSouthEast,
        "3:0:10:7" to PoketchCo3F_PCNorthWest,
    )
