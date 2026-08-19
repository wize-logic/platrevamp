package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route210South
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * The four Psyduck blocking the north road. Without the SecretPotion they stand firm; with it they
 * run off and Cynthia hands over the Old Charm. The hide flag is written here because RemoveObject
 * does not survive a map load on this server.
 */
internal object Route210South_Psyduck : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.hasItem(Items.SECRETPOTION)) {
      ctx.say(Route210South.PsyduckAreStandingFirm)
      return
    }
    if (!ctx.askYesNo(Route210South.AskUseSecretPotion)) return
    ctx.say(Route210South.PlayerUsedTheSecretPotion)
    ctx.moveNpcs(
        PSYDUCK_3 to
            listOf(MovementStep.WALK_UP, MovementStep.FACE_DOWN) +
                List(8) { MovementStep.DELAY_8 } +
                List(8) { MovementStep.WALK_UP },
        PSYDUCK_4 to
            List(2) { MovementStep.WALK_UP } +
                listOf(MovementStep.FACE_DOWN, MovementStep.FACE_DOWN) +
                List(6) { MovementStep.DELAY_8 } +
                List(8) { MovementStep.WALK_UP },
        PSYDUCK_2 to
            listOf(
                MovementStep.FACE_RIGHT,
                MovementStep.FACE_LEFT,
                MovementStep.FACE_RIGHT,
                MovementStep.DELAY_8,
                MovementStep.DELAY_8,
                MovementStep.FACE_UP,
                MovementStep.FAST_UP,
                MovementStep.FAST_UP,
                MovementStep.DELAY_8,
                MovementStep.DELAY_8,
            ) +
                List(3) { MovementStep.WALK_LEFT } +
                listOf(MovementStep.FACE_RIGHT) +
                List(3) { MovementStep.FAST_RIGHT } +
                List(8) { MovementStep.FAST_UP },
        PSYDUCK_1 to
            List(2) { MovementStep.WALK_UP } +
                List(8) { MovementStep.DELAY_8 } +
                List(8) { MovementStep.WALK_UP },
    )
    ctx.removeNpc(PSYDUCK_3)
    ctx.removeNpc(PSYDUCK_4)
    ctx.removeNpc(PSYDUCK_2)
    ctx.removeNpc(PSYDUCK_1)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_210_SOUTH_PSYDUCK)

    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_210_SOUTH_CYNTHIA)
    ctx.showNpcAt(CYNTHIA, ctx.playerX, CYNTHIA_ROW)
    ctx.moveNpc(CYNTHIA, *List(7) { MovementStep.WALK_UP }.toTypedArray())
    ctx.moveSelf(MovementStep.FACE_DOWN)
    if (!ctx.askYesNoNpc(CYNTHIA, Route210South.DeliverThisOldCharm)) {
      while (!ctx.askYesNoNpc(CYNTHIA, Route210South.WillYouGoToCelestic)) {
        /* she keeps asking until the charm is taken */
      }
    }
    if (!ctx.giveItem(Items.OLD_CHARM)) return
    ctx.sayNpc(CYNTHIA, Route210South.ImCountingOnYou)
    ctx.moveNpc(CYNTHIA, *List(9) { MovementStep.WALK_DOWN }.toTypedArray())
    ctx.removeNpc(CYNTHIA)
    ctx.setFlag(SinnohFlags.FLAG_USED_SECRETPOTION)
  }
}

internal object Route210South_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route210South.Dummy6)
}

internal object Route210South_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_ROUTE_210_SOUTH_TM51)) {
      ctx.say(Route210South.YouShouldRestToo)
      if (!ctx.giveItem(Items.TM51)) return
      ctx.setFlag(SinnohFlags.FLAG_RECEIVED_ROUTE_210_SOUTH_TM51)
    }
    ctx.say(Route210South.BirdPokemonWouldCrash)
  }
}

internal object Route210South_SignboardCafeCabin : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route210South.SignCafeCabin)
}

internal object Route210South_ArrowSignpostSolaceonTown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route210South.SignSolaceonTown)
}

internal object Route210South_JoggerWyatt : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route210South.WellKeepOnRunning)
}

/**
 * Which jogger is out is the time of day, and the clock has no primitive. The arm a player who has
 * none of it would take is the rest of the day: the one that will not battle.
 */
internal object Route210South_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_210_SOUTH_JOGGER_WYATT_NO_BATTLE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_210_SOUTH_JOGGER_WYATT)
  }
}

/** Script ids on `MAP_HEADER_ROUTE_210_SOUTH`, keyed `region:bank:map:id`. */
internal val Route210SouthScripts: Map<String, Script> =
    mapOf(
        "3:1:106:1" to Route210South_Psyduck,
        "3:1:106:2" to Route210South_Dummy2,
        "3:1:106:3" to Route210South_AceTrainerF,
        "3:1:106:4" to Route210South_SignboardCafeCabin,
        "3:1:106:5" to Route210South_ArrowSignpostSolaceonTown,
        "3:1:106:6" to Route210South_JoggerWyatt,
        "3:1:106:7" to Route210South_OnTransition,
    )

/** `LOCALID_PSYDUCK_*` / `LOCALID_CYNTHIA`, counted from the map's object_events. */
private const val PSYDUCK_1 = 19

private const val CYNTHIA = 20

private const val PSYDUCK_2 = 26

private const val PSYDUCK_3 = 27

private const val PSYDUCK_4 = 28

/** Row Cynthia is placed on, south of the psyduck blockade. */
private const val CYNTHIA_ROW = 596
