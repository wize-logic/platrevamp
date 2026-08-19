package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route209
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object Route209_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route209.ThisIsTheLostTower)
}

/**
 * The Hallowed Tower. Putting the Odd Keystone in is portable; the 32 underground greetings that
 * would wake Spiritomb are a counter this server does not keep, so after the stone is in the tower
 * talks as if the count is still zero.
 */
internal object Route209_HallowedTower : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_HALLOWED_TOWER_STATE) == 1) {
      ctx.sign(Route209.BuiltManyYearsAgo)
      return
    }
    if (!ctx.hasItem(Items.ODD_KEYSTONE)) {
      ctx.sign(Route209.ThereIsABrokenTower)
      return
    }
    if (!ctx.askYesNo(Route209.UseTheOddKeystone)) return
    ctx.sign(Route209.PlayerUsedTheOddKeystone)
    ctx.takeItem(Items.ODD_KEYSTONE)
    ctx.setVar(SinnohVars.VAR_HALLOWED_TOWER_STATE, 1)
  }
}

internal object Route209_ArrowSignpostHearthomeCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route209.SignHearthomeCity)
}

internal object Route209_ArrowSignpostSolaceonTown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route209.SignSolaceonTown)
}

internal object Route209_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_GOOD_ROD)) {
      if (!ctx.askYesNo(Route209.GoodRodIsReallyGood)) {
        ctx.say(Route209.YouDontLikeToFish)
        return
      }
      ctx.say(Route209.TakeThisGoodRod)
      if (!ctx.giveItem(Items.GOOD_ROD)) return
      ctx.setFlag(SinnohFlags.FLAG_RECEIVED_GOOD_ROD)
    }
    if (ctx.askYesNo(Route209.DoINeedToExplain)) ctx.say(Route209.ExplainHowToFish)
    else ctx.say(Route209.WhenYouReelYouBattle)
  }
}

internal object Route209_JoggerRichard : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route209.DoYouJogEveryMorning)
}

internal object Route209_JoggerRaul : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route209.PokemonChasedAfterMe)
}

/**
 * Which pair of joggers is out is the time of day, and the clock has no primitive. The arm a player
 * who has none of it would take is the rest of the day: the pair that will not battle.
 */
internal object Route209_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_209_JOGGER_RICHARD_NO_BATTLE)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_209_JOGGER_RAUL_NO_BATTLE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_209_JOGGER_RICHARD)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_209_JOGGER_RAUL)
  }
}

internal object Route209_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route209.TrainerTipsRegisterKeyItems)
}

/** Script ids on `MAP_HEADER_ROUTE_209`, keyed `region:bank:map:id`. */
internal val Route209Scripts: Map<String, Script> =
    mapOf(
        "3:1:100:1" to Route209_PokefanM,
        "3:1:100:2" to Route209_HallowedTower,
        "3:1:100:3" to Route209_ArrowSignpostHearthomeCity,
        "3:1:100:4" to Route209_ArrowSignpostSolaceonTown,
        "3:1:100:5" to Route209_Fisherman,
        "3:1:100:6" to Route209_JoggerRichard,
        "3:1:100:7" to Route209_JoggerRaul,
        "3:1:100:8" to Route209_OnTransition,
        "3:1:100:9" to Route209_TrainerTipsSignpost,
    )
