package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCityGym
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The punching bags, which are map blocks the engine slides about
 * (`InitPersistedMapFeaturesForVeilstoneGym`). Nothing here moves a block, so they stand still and
 * the gym is walkable rather than a puzzle.
 */
internal object VeilstoneGym_Init : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Maylene, and the Cobble Badge. Her four black belts fight from the trainer table. */
internal object VeilstoneGym_Maylene : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.COBBLE)) {
      if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_MAYLENE_TM60)) {
        giveDrainPunch(ctx)
        return
      }
      ctx.say(VeilstoneCityGym.VeilstoneGym_Text_MayleneAfterBadge)
      return
    }

    ctx.say(VeilstoneCityGym.VeilstoneGym_Text_MayleneIntro)
    if (ctx.trainerBattle(MAYLENE) != BattleResult.VICTORY) return

    ctx.say(VeilstoneCityGym.VeilstoneGym_Text_BeatMaylene)
    ctx.say(VeilstoneCityGym.VeilstoneGym_Text_MayleneReceiveBadge)
    ctx.giveBadge(Badge.COBBLE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_BLACK_BELT_COLBY)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_BLACK_BELT_DARREN)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_BLACK_BELT_RAFAEL)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_BLACK_BELT_JEFFERY)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GAME_CORNER_LOOKER)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_COUNTERPART)
    ctx.setVar(SinnohVars.VAR_VEILSTONE_WAREHOUSE_GUARDS_FIGHTABLE, 1)
    ctx.setVar(SinnohVars.VAR_VEILSTONE_CITY_COUNTERPART_NEEDS_HELP_STATE, 1)
    ctx.say(VeilstoneCityGym.VeilstoneGym_Text_MayleneExplainBadge)
    giveDrainPunch(ctx)
  }
}

private suspend fun giveDrainPunch(ctx: ScriptContext) {
  if (!ctx.giveItem(Items.TM60)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_MAYLENE_TM60)
  ctx.say(VeilstoneCityGym.VeilstoneGym_Text_MayleneExplainTM60)
}

internal object VeilstoneGym_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.COBBLE)) VeilstoneCityGym.VeilstoneGym_Text_GymGuideAfterBadge
          else VeilstoneCityGym.VeilstoneGym_Text_GymGuideBeforeBadge)
}

internal object VeilstoneGym_GymStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          if (ctx.hasBadge(Badge.COBBLE)) VeilstoneCityGym.VeilstoneGym_Text_GymStatueAfterBadge
          else VeilstoneCityGym.VeilstoneGym_Text_GymStatueBeforeBadge)
}

internal object VeilstoneGym_LeftPoster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneCityGym.VeilstoneGym_Text_GoodDeedEveryDay)
}

internal object VeilstoneGym_RightPoster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneCityGym.VeilstoneGym_Text_TreasureEveryEncounter)
}

internal object VeilstoneGym_MiddlePoster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneCityGym.VeilstoneGym_Text_OneDayAtATime)
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_GYM`, keyed `region:bank:map:id`. */
internal val VeilstoneCityGymScripts: Map<String, Script> =
    mapOf(
        "3:0:133:1" to VeilstoneGym_Init,
        "3:0:133:2" to VeilstoneGym_Maylene,
        "3:0:133:3" to VeilstoneGym_GymGuide,
        "3:0:133:4" to VeilstoneGym_GymStatue,
        "3:0:133:5" to VeilstoneGym_LeftPoster,
        "3:0:133:6" to VeilstoneGym_RightPoster,
        "3:0:133:7" to VeilstoneGym_MiddlePoster,
    )

private const val MAYLENE = 317
