package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaForest
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** Cheryl only remembers having travelled with the player once; before that she starts over. */
internal object EternaForest_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_TRAVELED_WITH_CHERYL)) {
      ctx.setVar(SinnohVars.VAR_ETERNA_FOREST_FOLLOWER_CHERYL_STATE, 0)
    }
  }
}

/**
 * Cheryl asks to walk through the forest with the player, and from here to the far exit she is a
 * follower.
 */
internal object EternaForest_CoordEvent_CherylStartFollowing : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(CHERYL, MovementStep.DELAY_16, MovementStep.WALK_DOWN, MovementStep.WALK_DOWN)
    ctx.sayNpc(
        CHERYL,
        if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_ETERNA_FOREST_CHERYL))
            EternaForest.LetsGetThroughForestTogether
        else EternaForest.MayIGoWithYou)
    ctx.sign(EternaForest.PlayerDecidedToGoWithCheryl)
    ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_ETERNA_FOREST_CHERYL)
    ctx.setVar(SinnohVars.VAR_ETERNA_FOREST_FOLLOWER_CHERYL_STATE, 1)
    ctx.sayNpc(CHERYL, EternaForest.IllKeepPokemonHealthy)
    ctx.setVar(SinnohVars.VAR_PARTNER_TRAINER_ID, CHERYL_TRAINER)
    ctx.setHasPartner(CHERYL)
  }
}

/** Stepping back out the way they came in: she waits by the entrance instead. */
internal object EternaForest_CoordEvent_PlayerLeaveCheryl : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(CHERYL, MovementStep.FACE_DOWN)
    ctx.sayNpc(CHERYL, EternaForest.IllWaitHereForYouThen)
    ctx.moveNpc(CHERYL, MovementStep.WALK_UP, MovementStep.WALK_UP, MovementStep.FACE_DOWN)
    ctx.clearHasPartner()
    ctx.setVar(SinnohVars.VAR_ETERNA_FOREST_FOLLOWER_CHERYL_STATE, 0)
  }
}

/** The far exit, where she says goodbye and leaves the Soothe Bell. */
internal object EternaForest_CoordEvent_CherylLeavePlayer : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(listOf(MovementStep.FACE_LEFT), CHERYL to listOf(MovementStep.DELAY_16))
    ctx.sayNpc(CHERYL, EternaForest.ThankYouSoMuch)
    if (ctx.giveItem(Items.SOOTHE_BELL)) {
      ctx.sayNpc(CHERYL, EternaForest.TokenOfAppreciation)
    }
    ctx.moveNpc(CHERYL, MovementStep.FACE_LEFT)
    ctx.sayNpc(CHERYL, EternaForest.ImSureWellMeetAgain)
    ctx.moveNpc(CHERYL, *List(3) { MovementStep.WALK_LEFT }.toTypedArray())
    ctx.clearHasPartner()
    ctx.removeNpc(CHERYL)
    ctx.setFlag(SinnohFlags.FLAG_TRAVELED_WITH_CHERYL)
    ctx.setVar(SinnohVars.VAR_ETERNA_FOREST_FOLLOWER_CHERYL_STATE, 2)
  }
}

/** Cheryl pointing out the Old Chateau on the way past. */
internal object EternaForest_OnFrame_CherylOldChateauCutscene : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setVar(SinnohVars.VAR_ETERNA_FOREST_CHERYL_OLD_CHATEAU_CUTSCENE_STATE, 2)
    ctx.moveNpc(CHERYL, MovementStep.FACE_UP)
    ctx.sayNpc(CHERYL, EternaForest.OldChateauAhead)
  }
}

/** `BufferPlayerName` and a release: a name into a box nothing opens. */
internal object EternaForest_Dummy4 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object EternaForest_Dummy5 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object EternaForest_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaForest.ImSearchingForBugPokemon)
}

/** Gardenia, out of her gym and looking at the chateau; talking to her sends her home. */
internal object EternaForest_Gardenia : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(EternaForest.WereYouIngriguedByRumors)
    ctx.moveNpc(GARDENIA, MovementStep.FACE_UP)
    ctx.say(EternaForest.GhostPokemonOfOldChateau)
    ctx.say(EternaForest.GoodLuckWithInvestigation)
    ctx.moveNpc(GARDENIA, *List(4) { MovementStep.WALK_DOWN }.toTypedArray())
    ctx.removeNpc(GARDENIA)
  }
}

internal object EternaForest_SignboardEternaForest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaForest.SignEternaForest)
}

internal object EternaForest_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaForest.TrainerTipsItemsOnGround)
}

internal object EternaForest_MossRock : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaForest.RockIsCoveredInMoss)
}

/** Script ids on `MAP_HEADER_ETERNA_FOREST`, keyed `region:bank:map:id`. */
internal val EternaForestScripts: Map<String, Script> =
    mapOf(
        "3:0:203:1" to EternaForest_CoordEvent_CherylStartFollowing,
        "3:0:203:2" to EternaForest_CoordEvent_PlayerLeaveCheryl,
        "3:0:203:3" to EternaForest_CoordEvent_CherylLeavePlayer,
        "3:0:203:4" to EternaForest_Dummy4,
        "3:0:203:5" to EternaForest_Dummy5,
        "3:0:203:6" to EternaForest_BugCatcher,
        "3:0:203:7" to EternaForest_Gardenia,
        "3:0:203:8" to EternaForest_SignboardEternaForest,
        "3:0:203:9" to EternaForest_TrainerTipsSignpost,
        "3:0:203:10" to EternaForest_MossRock,
        "3:0:203:11" to EternaForest_OnTransition,
        "3:0:203:12" to EternaForest_OnFrame_CherylOldChateauCutscene,
    )

/** `LOCALID_CHERYL` and `LOCALID_GARDENIA`. */
private const val CHERYL = 0

private const val GARDENIA = 24

/** `TRAINER_CHERYL_ETERNA_FOREST`, the partner id a double battle would read. */
private const val CHERYL_TRAINER = 608
