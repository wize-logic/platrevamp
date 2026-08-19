package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CelesticTownCave
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The post-game Cynthia lecture is FLAG_ARRESTED_CHARON_STARK_MOUNTAIN. A player who has none of it
 * examines the painting, which is the arm that lets Cyrus in.
 */
internal object CelesticTownCave_Painting : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_ARRESTED_CHARON_STARK_MOUNTAIN) ||
        ctx.isFlagSet(SinnohFlags.FLAG_EXAMINED_CELESTIC_TOWN_CAVE_PAINTING)) {
      ctx.sign(CelesticTownCave.PlayerExaminedPainting)
      return
    }
    ctx.sign(CelesticTownCave.WhatsThisAbout)
    ctx.setFlag(SinnohFlags.FLAG_EXAMINED_CELESTIC_TOWN_CAVE_PAINTING)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_CAVE_ELDER)
    ctx.showNpcAt(ELDER, ELDER_ENTER_X, ELDER_ENTER_Y)
    val onNine = ctx.playerX == 9
    ctx.moveNpc(ELDER, *elderEnter(onNine).toTypedArray())
    ctx.moveSelf(if (onNine) MovementStep.FACE_RIGHT else MovementStep.FACE_LEFT)
    ctx.sayNpc(ELDER, CelesticTownCave.AncientLegendOfSinnoh)
    ctx.sayNpc(ELDER, CelesticTownCave.IdLikeToKnowMore)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_DOWN),
        ELDER to listOf(MovementStep.FACE_DOWN),
    )
    ctx.sayNpc(ELDER, CelesticTownCave.WhoMightYouBe)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_ELDER)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_CAVE_CYRUS)
    ctx.showNpcAt(CYRUS, ELDER_ENTER_X, ELDER_ENTER_Y)
    ctx.moveNpc(CYRUS, *cyrusEnter(onNine).toTypedArray())
    ctx.sayNpc(CYRUS, CelesticTownCave.MyNameIsCyrus)
    ctx.sayNpc(ELDER, CelesticTownCave.NotInterested)
    if (!ctx.askYesNoNpc(CYRUS, CelesticTownCave.ChallengeMe)) {
      ctx.sayNpc(CYRUS, CelesticTownCave.YouChoseCoward2)
      if (onNine) {
        ctx.moveSelfAndNpcs(
            listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT, MovementStep.FAST_LEFT),
            ELDER to listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT),
            CYRUS to listOf(MovementStep.WALK_LEFT, MovementStep.WALK_UP),
        )
      } else {
        ctx.moveSelfAndNpcs(
            listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT, MovementStep.FAST_RIGHT),
            ELDER to listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
            CYRUS to listOf(MovementStep.WALK_RIGHT, MovementStep.WALK_UP),
        )
      }
      return
    }
    ctx.sayNpc(CYRUS, CelesticTownCave.ErrorOfYourWays)
    if (ctx.trainerBattle(CYRUS_TRAINER) != BattleResult.VICTORY) return
    defeatedCyrus(ctx)
  }
}

internal object CelesticTownCave_Cyrus : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(CelesticTownCave.WellChallengeMe)) {
      ctx.say(CelesticTownCave.YouChoseCoward)
      return
    }
    ctx.say(CelesticTownCave.ErrorOfYourWays)
    if (ctx.trainerBattle(CYRUS_TRAINER) != BattleResult.VICTORY) return
    defeatedCyrus(ctx)
  }
}

internal object CelesticTownCave_Elder : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CelesticTownCave.WeValueMemories)
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN_CAVE`, keyed `region:bank:map:id`. */
internal val CelesticTownCaveScripts: Map<String, Script> =
    mapOf(
        "3:1:193:1" to CelesticTownCave_Painting,
        "3:1:193:2" to CelesticTownCave_Cyrus,
        "3:1:193:3" to CelesticTownCave_Elder,
    )

private const val ELDER = 0
private const val CYRUS = 1
private const val ELDER_ENTER_X = 4
private const val ELDER_ENTER_Y = 11
private const val CYRUS_TRAINER = 913

private suspend fun defeatedCyrus(ctx: ScriptContext) {
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_CYNTHIA)
  ctx.setVar(SinnohVars.VAR_CELESTIC_TOWN_STATE, 1)
  ctx.sayNpc(CYRUS, CelesticTownCave.Remarkable)
  ctx.removeNpc(CYRUS)
  ctx.setFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_CAVE_CYRUS)
  faceElder(ctx)
  ctx.sayNpc(ELDER, CelesticTownCave.YouShouldTakeThis)
  if (!ctx.giveItem(Items.HM03)) return
  ctx.setFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_ELDER)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_NORTH_HOUSE_ELDER)
  ctx.setFlag(SinnohFlags.FLAG_DUMMY_0x098D)
  ctx.sayNpc(ELDER, CelesticTownCave.SurfAcrossWater)
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
      ELDER to elderLeave(ctx.playerX),
  )
  ctx.removeNpc(ELDER)
  ctx.setFlag(SinnohFlags.FLAG_HIDE_CELESTIC_TOWN_CAVE_ELDER)
}

private suspend fun faceElder(ctx: ScriptContext) {
  val face =
      when (ctx.playerX) {
        8 -> MovementStep.WALK_RIGHT
        11 -> MovementStep.WALK_LEFT
        9 -> if (ctx.playerY == 4) MovementStep.WALK_UP else MovementStep.FACE_RIGHT
        else -> if (ctx.playerY == 4) MovementStep.WALK_UP else MovementStep.FACE_LEFT
      }
  val elderFace = if (ctx.playerX <= 9) MovementStep.FACE_LEFT else MovementStep.FACE_RIGHT
  ctx.moveSelfAndNpcs(listOf(face), ELDER to listOf(elderFace))
}

private fun elderEnter(onNine: Boolean): List<MovementStep> =
    List(6) { MovementStep.WALK_UP } +
        listOf(MovementStep.WALK_RIGHT, MovementStep.WALK_UP) +
        List(if (onNine) 5 else 4) { MovementStep.WALK_RIGHT } +
        MovementStep.WALK_UP

private fun cyrusEnter(onNine: Boolean): List<MovementStep> =
    List(6) { MovementStep.WALK_UP } +
        listOf(MovementStep.WALK_RIGHT, MovementStep.WALK_UP) +
        List(if (onNine) 5 else 4) { MovementStep.WALK_RIGHT } +
        MovementStep.FACE_UP

private fun elderLeave(x: Int): List<MovementStep> =
    listOf(MovementStep.WALK_DOWN) +
        List(if (x == 10) 4 else 5) { MovementStep.WALK_LEFT } +
        listOf(MovementStep.WALK_DOWN, MovementStep.WALK_LEFT) +
        List(6) { MovementStep.WALK_DOWN }
