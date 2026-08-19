package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHq4f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object GalacticHQ4F_CoordEvent_Cyrus : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(CYRUS, MovementStep.FACE_DOWN)
    ctx.sayNpc(CYRUS, GalacticHq4f.GalacticHQ4F_Text_SpeechWasBigLie)
    ctx.moveNpc(CYRUS, MovementStep.WALK_DOWN)
    ctx.sayNpc(CYRUS, GalacticHq4f.GalacticHQ4F_Text_IKnowWhyYoureHere)
    if (ctx.playerX == PLAYER_EAST_X) {
      ctx.moveNpc(CYRUS, MovementStep.WALK_DOWN, MovementStep.WALK_RIGHT, MovementStep.FACE_DOWN)
    } else {
      ctx.moveNpc(CYRUS, MovementStep.WALK_DOWN)
    }
    if (ctx.trainerBattle(CYRUS_TRAINER) != BattleResult.VICTORY) return
    ctx.sayNpc(CYRUS, GalacticHq4f.GalacticHQ4F_Text_YouAreIndeedStrong)
    ctx.giveItem(Items.MASTER_BALL)
    ctx.sayNpc(CYRUS, GalacticHq4f.GalacticHQ4F_Text_IMakePowerMyOwn)
    ctx.moveNpc(
        CYRUS,
        MovementStep.WALK_UP,
        *List(4) { MovementStep.WALK_RIGHT }.toTypedArray(),
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
        MovementStep.WALK_UP,
        MovementStep.FACE_DOWN,
    )
    ctx.sayNpc(CYRUS, GalacticHq4f.GalacticHQ4F_Text_TakeWarpPanel)
    ctx.moveNpc(CYRUS, *List(7) { MovementStep.WALK_RIGHT }.toTypedArray())
    ctx.removeNpc(CYRUS)
    ctx.setVar(SinnohVars.VAR_GALACTIC_HQ_4F_STATE, 1)
  }
}

internal object GalacticHQ4F_Door : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.hasItem(Items.GALACTIC_KEY)) {
      ctx.say(GalacticHq4f.GalacticHQ4F_Text_DoorIsLocked)
      return
    }
    if (!ctx.askYesNo(GalacticHq4f.GalacticHQ4F_Text_UseGalacticKey)) return
    ctx.say(GalacticHq4f.GalacticHQ4F_Text_DoorOpened)
    ctx.moveNpcs(
        DOOR_WEST to listOf(MovementStep.FAST_LEFT),
        DOOR_EAST to listOf(MovementStep.FAST_RIGHT),
    )
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_4F_DOOR)
    ctx.removeNpc(DOOR_WEST)
    ctx.removeNpc(DOOR_EAST)
  }
}

internal object GalacticHQ4F_BgSignWarpPanels : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHq4f.GalacticHQ4F_Text_TeamGalacticWarpPanels)
}

/**
 * The three reports are InitGlobalTextMenu. There is no list menu, so they are read out in order.
 */
internal object GalacticHQ4F_Report : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sign(GalacticHq4f.GalacticHQ4F_Text_TeamGalacticReport)
    ctx.sign(GalacticHq4f.GalacticHQ4F_Text_ReportCreationOfSpace)
    ctx.sign(GalacticHq4f.GalacticHQ4F_Text_ReportMythicalPokemon)
    ctx.sign(GalacticHq4f.GalacticHQ4F_Text_ReportRedChain)
  }
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_4F`, keyed `region:bank:map:id`. */
internal val GalacticHq4fScripts: Map<String, Script> =
    mapOf(
        "3:1:52:1" to GalacticHQ4F_CoordEvent_Cyrus,
        "3:1:52:2" to GalacticHQ4F_Door,
        "3:1:52:3" to GalacticHQ4F_BgSignWarpPanels,
        "3:1:52:4" to GalacticHQ4F_Report,
    )

private const val CYRUS = 0
private const val DOOR_WEST = 1
private const val DOOR_EAST = 2
private const val PLAYER_EAST_X = 9
private const val CYRUS_TRAINER = 403
