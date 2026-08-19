package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.MenuEntries
import de.fiereu.platrevamp.dialog.generated.sinnoh.Route207
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.PoketchApp
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** Whether the counterpart is drawn as Dawn or as Lucas, which this server does not model. */
internal object Route207_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * The counterpart at the foot of Mt. Coronet with the Vs. Seeker.
 *
 * The pick-a-hand joke is a two-entry list; both hands hand over the same two things. The Dowsing
 * Machine is stock id 6, not on the MMO roster; the gift is a story flag. The Vs. Seeker is a real
 * bag entry and is given.
 */
internal object Route207_CoordEvent_Counterpart : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_207_COUNTERPART)
    ctx.showNpcAt(COUNTERPART, COUNTERPART_START_X, ctx.playerY)
    ctx.moveNpc(COUNTERPART, *List(3) { MovementStep.WALK_RIGHT }.toTypedArray())
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_LEFT), COUNTERPART to List(5) { MovementStep.WALK_RIGHT })

    ctx.askList(
        if (ctx.isFemale) Route207.LucasChooseAHand else Route207.DawnChooseWhichHand,
        MenuEntries.CounterpartHand_Right,
        MenuEntries.CounterpartHand_Left,
    )
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) Route207.LucasYouWantTheVsSeeker else Route207.DawnYouWantTheVsSeeker)
    ctx.giveItem(Items.VS_SEEKER)
    ctx.setFlag(SinnohFlags.FLAG_UNLOCKED_VS_SEEKER_LVL_1)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) Route207.LucasHaveThisTooThen else Route207.DawnHaveThisTooThen)
    ctx.registerPoketchApp(PoketchApp.DOWSINGMACHINE)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) Route207.LucasTryTouchingDowsingMachine
        else Route207.DawnUseDowsingMachineOften)

    ctx.moveNpc(COUNTERPART, *List(8) { MovementStep.WALK_LEFT }.toTypedArray())
    ctx.removeNpc(COUNTERPART)
    ctx.setVar(SinnohVars.VAR_ROUTE_207_COUNTERPART_TRIGGER_STATE, 1)
  }
}

internal object Route207_Dummy3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route207.Dummy8)
}

internal object Route207_CyclistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_BICYCLE)) Route207.ChangeGearTakeARun
          else Route207.ThatSlopesTooSlippery)
}

internal object Route207_ArrowSignpostMtCoronet : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route207.SignMtCoronet)
}

internal object Route207_ArrowSignpostOreburghCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route207.SignOreburghCity)
}

internal object Route207_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(Route207.TrainerTipsImmobilizedIfAsleepOrParalyzed)
}

/** Script ids on `MAP_HEADER_ROUTE_207`, keyed `region:bank:map:id`. */
internal val Route207Scripts: Map<String, Script> =
    mapOf(
        "3:1:97:1" to Route207_OnTransition,
        "3:1:97:2" to Route207_CoordEvent_Counterpart,
        "3:1:97:3" to Route207_Dummy3,
        "3:1:97:4" to Route207_CyclistM,
        "3:1:97:5" to Route207_ArrowSignpostMtCoronet,
        "3:1:97:6" to Route207_ArrowSignpostOreburghCity,
        "3:1:97:7" to Route207_TrainerTipsSignpost,
    )

/** `LOCALID_COUNTERPART`, and the column the scene drops him on the player's own row at. */
private const val COUNTERPART = 18

private const val COUNTERPART_START_X = 331
