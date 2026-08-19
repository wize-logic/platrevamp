package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SnowpointCityGym
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * Candice is in two places once the Galactic story moves her, and this keeps her out of the city
 * while she is in her gym. The nineteen snowballs are objects on common script **2037** — a shared
 * push script, not a map-local one (SETTLED §94's offset table) — so they are not this map's to
 * port and they do not move.
 */
internal object SnowpointGym_Init : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_DUMMY_0x00EB)) {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_SNOWPOINT_CITY_CANDICE)
    }
  }
}

/** Candice, and the Icicle Badge. Her six ace trainers fight from the trainer table. */
internal object SnowpointGym_Candice : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.ICICLE)) {
      if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_CANDICE_TM72)) {
        giveAvalanche(ctx)
        return
      }
      ctx.say(SnowpointCityGym.SnowpointGym_Text_CandiceAfterBadge)
      return
    }

    ctx.say(SnowpointCityGym.SnowpointGym_Text_CandiceIntro)
    if (ctx.trainerBattle(CANDICE) != BattleResult.VICTORY) return

    ctx.say(SnowpointCityGym.SnowpointGym_Text_BeatCandice)
    ctx.say(SnowpointCityGym.SnowpointGym_Text_CandiceReceiveIciclebadge)
    ctx.giveBadge(Badge.ICICLE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_SERGIO)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_ISAIAH)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_ANTON)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_SAVANNAH)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_ALICIA)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_BRENNA)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_GALACTIC_GRUNTS)
    ctx.say(SnowpointCityGym.SnowpointGym_Text_CandiceExplainIcicleBadge)
    giveAvalanche(ctx)
  }
}

private suspend fun giveAvalanche(ctx: ScriptContext) {
  if (!ctx.giveItem(Items.TM72)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_CANDICE_TM72)
  ctx.say(SnowpointCityGym.SnowpointGym_Text_CandiceExplainTM72)
}

internal object SnowpointGym_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.ICICLE)) SnowpointCityGym.SnowpointGym_Text_GymGuideAfterBadge
          else SnowpointCityGym.SnowpointGym_Text_GymGuideBeforeBadge)
}

internal object SnowpointGym_GymStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          if (ctx.hasBadge(Badge.ICICLE)) SnowpointCityGym.SnowpointGym_Text_GymStatueAfterBadge
          else SnowpointCityGym.SnowpointGym_Text_GymStatueBeforeBadge)
}

/** Script ids on `MAP_HEADER_SNOWPOINT_CITY_GYM`, keyed `region:bank:map:id`. */
internal val SnowpointCityGymScripts: Map<String, Script> =
    mapOf(
        "3:0:167:1" to SnowpointGym_Init,
        "3:0:167:2" to SnowpointGym_Candice,
        "3:0:167:3" to SnowpointGym_GymGuide,
        "3:0:167:4" to SnowpointGym_GymStatue,
    )

private const val CANDICE = 319
