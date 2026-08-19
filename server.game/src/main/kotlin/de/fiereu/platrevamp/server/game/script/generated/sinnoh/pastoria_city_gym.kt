package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityGym
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** The water starts at the green level, which is what the three map-local vars say. */
internal object PastoriaGym_Init : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setVar(SinnohVars.VAR_MAP_LOCAL_0x01, 0)
    ctx.setVar(SinnohVars.VAR_MAP_LOCAL_0x02, 1)
    ctx.setVar(SinnohVars.VAR_MAP_LOCAL_0x03, 0)
  }
}

/**
 * The three buttons, each a coordinate trigger on a tile that only fires while its own level is
 * off. `PressPastoriaGymButton` raises and lowers the water, which is map blocks the engine slides
 * and nothing here can move — so the state changes and the water does not, and the gym is walkable
 * rather than a puzzle.
 */
internal object PastoriaGym_BlueButton : Script {
  override suspend fun run(ctx: ScriptContext) = pressButton(ctx, blue = 1, green = 0, yellow = 0)
}

internal object PastoriaGym_GreenButton : Script {
  override suspend fun run(ctx: ScriptContext) = pressButton(ctx, blue = 0, green = 1, yellow = 0)
}

internal object PastoriaGym_YellowButton : Script {
  override suspend fun run(ctx: ScriptContext) = pressButton(ctx, blue = 0, green = 0, yellow = 1)
}

private fun pressButton(ctx: ScriptContext, blue: Int, green: Int, yellow: Int) {
  ctx.setVar(SinnohVars.VAR_MAP_LOCAL_0x01, blue)
  ctx.setVar(SinnohVars.VAR_MAP_LOCAL_0x02, green)
  ctx.setVar(SinnohVars.VAR_MAP_LOCAL_0x03, yellow)
}

/** Crasher Wake, and the Fen Badge. His six trainers fight from the trainer table. */
internal object PastoriaGym_Wake : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.FEN)) {
      if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_WAKE_TM55)) {
        giveBrine(ctx)
        return
      }
      ctx.say(PastoriaCityGym.PastoriaGym_Text_WakeAfterbadge)
      return
    }

    ctx.say(PastoriaCityGym.PastoriaGym_Text_WakeIntro)
    if (ctx.trainerBattle(WAKE) != BattleResult.VICTORY) return

    ctx.say(PastoriaCityGym.PastoriaGym_Text_BeatWake)
    ctx.say(PastoriaCityGym.PastoriaGym_Text_WakeReveiveFenBadge)
    ctx.giveBadge(Badge.FEN)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_FISHERMAN_ERICK)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_SAILOR_DAMIAN)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_FISHERMAN_WALTER)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_SAILOR_SAMSON)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_TUBER_JACKY)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_TUBER_CAITLYN)
    ctx.setVar(SinnohVars.VAR_PASTORIA_CITY_STATE, 3)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_PASTORIA_CITY_GRUNT_M)
    ctx.setFlag(SinnohFlags.FLAG_BLOCK_PASTORIA_CITY_CROAGUNK_EVENT)
    ctx.say(PastoriaCityGym.PastoriaGym_Text_WakeExplainFenBadge)
    giveBrine(ctx)
  }
}

private suspend fun giveBrine(ctx: ScriptContext) {
  if (!ctx.giveItem(Items.TM55)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_WAKE_TM55)
  ctx.say(PastoriaCityGym.PastoriaGym_Text_WakeExplainTM55)
}

internal object PastoriaGym_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.FEN)) PastoriaCityGym.PastoriaGym_Text_GymGuideAfterbadge
          else PastoriaCityGym.PastoriaGym_Text_GymGuideBeforebadge)
}

internal object PastoriaGym_GymStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          if (ctx.hasBadge(Badge.FEN)) PastoriaCityGym.PastoriaGym_Text_GymStatueAfterBadge
          else PastoriaCityGym.PastoriaGym_Text_GymStatueBeforeBadge)
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_GYM`, keyed `region:bank:map:id`. */
internal val PastoriaCityGymScripts: Map<String, Script> =
    mapOf(
        "3:0:122:1" to PastoriaGym_Init,
        "3:0:122:2" to PastoriaGym_BlueButton,
        "3:0:122:3" to PastoriaGym_GreenButton,
        "3:0:122:4" to PastoriaGym_YellowButton,
        "3:0:122:5" to PastoriaGym_Wake,
        "3:0:122:6" to PastoriaGym_GymGuide,
        "3:0:122:7" to PastoriaGym_GymStatue,
    )

private const val WAKE = 316
