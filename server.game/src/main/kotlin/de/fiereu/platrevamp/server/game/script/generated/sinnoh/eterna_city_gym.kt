package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityGym
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The rotating hedge, which is engine machinery: `InitPersistedMapFeaturesForEternaGym` and
 * `AdvanceEternaGymClock` turn the gym's own map blocks, and nothing on this side turns a block.
 * The hedge stands still, so the gym is walkable rather than a puzzle — a plainly named cost, and
 * the reason every `AdvanceEternaGymClock` below is absent rather than faked.
 */
internal object EternaGym_InitFeatures : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object EternaGym_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.FOREST)) EternaCityGym.EternaGym_Text_GymGuideAfterBadge
          else EternaCityGym.EternaGym_Text_GymGuideBeforeBadge)
}

internal object EternaGym_GymStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          if (ctx.hasBadge(Badge.FOREST)) EternaCityGym.EternaGym_Text_GymStatueAfterBadge
          else EternaCityGym.EternaGym_Text_GymStatueBeforeBadge)
}

/** Gardenia, and the Forest Badge. Beating her retires her three gym trainers and a fourth. */
internal object EternaGym_Gardenia : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.FOREST)) {
      if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_GARDENIA_TM86)) {
        giveGrassKnot(ctx)
        return
      }
      ctx.say(EternaCityGym.EternaGym_Text_GardeniaGymBeaten)
      return
    }

    ctx.say(EternaCityGym.EternaGym_Text_GardeniaIntro)
    if (ctx.trainerBattle(GARDENIA) != BattleResult.VICTORY) return

    ctx.say(EternaCityGym.EternaGym_Text_BeatGardenia)
    ctx.say(EternaCityGym.EternaGym_Text_GardeniaReceiveForestBadge)
    ctx.giveBadge(Badge.FOREST)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_AROMA_LADY_JENNA)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_AROMA_LADY_ANGELA)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_LASS_CAROLINE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_BEAUTY_LINDSAY)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ETERNA_FOREST_GARDENIA)
    ctx.say(EternaCityGym.EternaGym_Text_GardeniaExplainForestBadge)
    giveGrassKnot(ctx)
  }
}

private suspend fun giveGrassKnot(ctx: ScriptContext) {
  if (!ctx.giveItem(Items.TM86)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_GARDENIA_TM86)
  ctx.say(EternaCityGym.EternaGym_Text_GardeniaExplainGrassKnot)
}

/**
 * Her three trainers, who are a ladder rather than three independent fights: each is behind the
 * count of the ones before it, which is what the hedge would have made you walk to in order.
 */
internal object EternaGym_LassCaroline : Script {
  override suspend fun run(ctx: ScriptContext) =
      gymTrainer(
          ctx,
          rung = 1,
          trainerId = CAROLINE,
          before = EternaCityGym.EternaGym_Text_LassCarolineBeforeBattle,
          after = EternaCityGym.EternaGym_Text_LassCarolineAfterBattle,
      )
}

internal object EternaGym_AromaLadyJenna : Script {
  override suspend fun run(ctx: ScriptContext) =
      gymTrainer(
          ctx,
          rung = 2,
          trainerId = JENNA,
          before = EternaCityGym.EternaGym_Text_AromaLadyJennaBeforeBattle,
          after = EternaCityGym.EternaGym_Text_AromaLadyJennaAfterBattle,
      )
}

internal object EternaGym_AromaLadyAngela : Script {
  override suspend fun run(ctx: ScriptContext) =
      gymTrainer(
          ctx,
          rung = 3,
          trainerId = ANGELA,
          before = EternaCityGym.EternaGym_Text_AromaLadyAngelaBeforeBattle,
          after = EternaCityGym.EternaGym_Text_AromaLadyAngelaAfterBattle,
      )
}

private suspend fun gymTrainer(
    ctx: ScriptContext,
    rung: Int,
    trainerId: Int,
    before: de.fiereu.platrevamp.common.dialog.DialogLine,
    after: de.fiereu.platrevamp.common.dialog.DialogLine,
) {
  if (ctx.getVar(SinnohVars.VAR_ETERNA_GYM_TRAINERS_BEATEN) >= rung) {
    ctx.say(after)
    return
  }
  ctx.say(before)
  if (ctx.trainerBattle(trainerId) != BattleResult.VICTORY) return
  ctx.say(after)
  ctx.setVar(SinnohVars.VAR_ETERNA_GYM_TRAINERS_BEATEN, rung)
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_GYM`, keyed `region:bank:map:id`. */
internal val EternaCityGymScripts: Map<String, Script> =
    mapOf(
        "3:0:67:1" to EternaGym_InitFeatures,
        "3:0:67:2" to EternaGym_GymGuide,
        "3:0:67:3" to EternaGym_GymStatue,
        "3:0:67:4" to EternaGym_Gardenia,
        "3:0:67:5" to EternaGym_LassCaroline,
        "3:0:67:6" to EternaGym_AromaLadyJenna,
        "3:0:67:7" to EternaGym_AromaLadyAngela,
    )

private const val GARDENIA = 315
private const val CAROLINE = 324
private const val JENNA = 259
private const val ANGELA = 260
