package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CanalaveCityGym
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** The lifts, which are map blocks the engine raises. They stand still here. */
internal object CanalaveGym_Init : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Byron, and the Mine Badge — the one whose reward is the rest of the story: it puts the rival on
 * the bridge, the rival, the counterpart and Rowan in the library, and moves Canalave on to 2.
 */
internal object CanalaveGym_Byron : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.MINE)) {
      if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_BYRON_TM91)) {
        giveFlashCannon(ctx)
        return
      }
      ctx.say(CanalaveCityGym.CanalaveGym_Text_ByronAfterBadge)
      return
    }

    ctx.say(CanalaveCityGym.CanalaveGym_Text_ByronIntro)
    if (ctx.trainerBattle(BYRON) != BattleResult.VICTORY) return

    ctx.say(CanalaveCityGym.CanalaveGym_Text_BeatByron)
    ctx.say(CanalaveCityGym.CanalaveGym_Text_ByronReceiveMineBadge)
    ctx.giveBadge(Badge.MINE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_BLACK_BELT_DAVID)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_WORKER_JACKSON)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_WORKER_GARY)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_CESAR)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_BREANNA)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_BLACK_BELT_RICKY)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_WORKER_GERARDO)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_BRIDGE)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_LIBRARY)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_LIBRARY_RIVAL)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_LIBRARY_COUNTERPART)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_LIBRARY_ROWAN)
    ctx.setVar(SinnohVars.VAR_CANALAVE_CITY_STATE, 2)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_LAB_PROF_ROWAN)
    ctx.say(CanalaveCityGym.CanalaveGym_Text_ByronExplainMineBadge)
    giveFlashCannon(ctx)
  }
}

private suspend fun giveFlashCannon(ctx: ScriptContext) {
  if (!ctx.giveItem(Items.TM91)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_BYRON_TM91)
  ctx.say(CanalaveCityGym.CanalaveGym_Text_ByronExplainTM91)
}

internal object CanalaveGym_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.MINE)) CanalaveCityGym.CanalaveGym_Text_GymGuideAfterBadge
          else CanalaveCityGym.CanalaveGym_Text_GymGuideBeforeBadge)
}

internal object CanalaveGym_GymStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          if (ctx.hasBadge(Badge.MINE)) CanalaveCityGym.CanalaveGym_Text_GymStatueAfterBadge
          else CanalaveCityGym.CanalaveGym_Text_GymStatueBeforeBadge)
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_GYM`, keyed `region:bank:map:id`. */
internal val CanalaveCityGymScripts: Map<String, Script> =
    mapOf(
        "3:0:35:1" to CanalaveGym_Init,
        "3:0:35:2" to CanalaveGym_Byron,
        "3:0:35:3" to CanalaveGym_GymGuide,
        "3:0:35:4" to CanalaveGym_GymStatue,
    )

private const val BYRON = 250
