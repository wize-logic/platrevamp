package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FloaromaMeadow
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object FloaromaMeadow_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_FLOAROMA_MEADOW)
}

/**
 * The two grunts shaking down the honey seller, and the Works Key that opens Valley Windworks. They
 * are fought one after the other from the same trigger, which is how the decomp writes it too.
 */
internal object FloaromaMeadow_CoordEvent_Grunts : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(FloaromaMeadow.HandOverThatHoney)
    ctx.say(FloaromaMeadow.DoAsWeSay)
    ctx.moveNpcs(
        GRUNT_WEST to listOf(MovementStep.FACE_DOWN),
        GRUNT_EAST to listOf(MovementStep.FACE_DOWN),
    )
    ctx.say(FloaromaMeadow.WhatllWeDo)
    ctx.say(FloaromaMeadow.EnsureTheBratStaysQuiet)

    if (ctx.trainerBattle(GRUNT_1_TRAINER) != BattleResult.VICTORY) return
    ctx.moveNpc(GRUNT_WEST, MovementStep.FACE_RIGHT)
    ctx.say(FloaromaMeadow.ThisIsSoLame)
    ctx.moveNpc(GRUNT_WEST, MovementStep.FACE_DOWN)
    ctx.say(FloaromaMeadow.ImUpNextHeheheh)

    if (ctx.trainerBattle(GRUNT_2_TRAINER) != BattleResult.VICTORY) return
    ctx.say(FloaromaMeadow.LetsGetBackToWindworks)
    ctx.removeNpc(GRUNT_WEST)
    ctx.removeNpc(GRUNT_EAST)
    ctx.setVar(SinnohVars.VAR_FLOAROMA_MEADOW_STATE, 1)

    // The key they dropped, which the honey seller picks up and hands over rather than leaving it
    // on the ground: the decomp adds the object and removes it again inside the same scene.
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_FLOAROMA_MEADOW_WORKS_KEY)
    ctx.moveNpc(
        POKEFAN_M,
        *buildList {
              add(MovementStep.WALK_DOWN)
              add(MovementStep.FACE_RIGHT)
              add(MovementStep.DELAY_16)
              if (ctx.playerX == EAST_TRIGGER_COLUMN) add(MovementStep.WALK_RIGHT)
              add(MovementStep.FACE_DOWN)
            }
            .toTypedArray())
    ctx.removeNpc(ITEM_WORKS_KEY)

    ctx.sayNpc(POKEFAN_M, FloaromaMeadow.KeyMustBeForWindworks)
    ctx.giveItem(Items.WORKS_KEY)
    ctx.setFlag(SinnohFlags.FLAG_OBTAINED_FLOAROMA_MEADOW_WORKS_KEY)
    ctx.sayNpc(POKEFAN_M, FloaromaMeadow.ThankYouTakeALot)
    ctx.sayNpc(
        POKEFAN_M,
        if (ctx.giveItem(Items.HONEY, HONEY_GIFT)) FloaromaMeadow.SlatherHoneyOnATree
        else FloaromaMeadow.YourBagsFull)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_FLOAROMA_MEADOW_GRUNTS)
    ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_FLOAROMA_MEADOW)
  }
}

/** `End` and nothing else, on the two grunt objects the coordinate trigger fights instead. */
internal object FloaromaMeadow_Grunt_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * The honey seller afterwards.
 *
 * His counter is a three-entry local menu — one, ten, or no thanks. There is still no money
 * primitive, so a pick of one or ten opens the mart window that sells the same item at the same
 * price out of the same wallet; what is lost is the ten-at-once entry, not the honey.
 */
internal object FloaromaMeadow_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) {
    when (
        ctx.askList(
            FloaromaMeadow.BuySomeHoney,
            FloaromaMeadow.Times1,
            FloaromaMeadow.Times10,
            FloaromaMeadow.NoThanks,
        )) {
      0,
      1 -> ctx.pokemart(Items.HONEY)
      else -> ctx.say(FloaromaMeadow.OopsyWellComeAgain)
    }
  }
}

internal object FloaromaMeadow_Dummy6 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(FloaromaMeadow.Dummy18)
}

/** The key on the ground, for a player who walked away from the scene before taking it. */
internal object FloaromaMeadow_ItemWorksKey : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.giveItem(Items.WORKS_KEY)) return
    ctx.setFlag(SinnohFlags.FLAG_OBTAINED_FLOAROMA_MEADOW_WORKS_KEY)
    ctx.removeNpc(ITEM_WORKS_KEY)
  }
}

/** Script ids on `MAP_HEADER_FLOAROMA_MEADOW`, keyed `region:bank:map:id`. */
internal val FloaromaMeadowScripts: Map<String, Script> =
    mapOf(
        "3:1:0:1" to FloaromaMeadow_OnTransition,
        "3:1:0:2" to FloaromaMeadow_CoordEvent_Grunts,
        "3:1:0:3" to FloaromaMeadow_Grunt_Unused,
        "3:1:0:4" to FloaromaMeadow_Grunt_Unused,
        "3:1:0:5" to FloaromaMeadow_PokefanM,
        "3:1:0:6" to FloaromaMeadow_Dummy6,
        "3:1:0:7" to FloaromaMeadow_ItemWorksKey,
    )

/** The map's object events, in the order its table lists them. */
private const val GRUNT_WEST = 0

private const val GRUNT_EAST = 1

private const val POKEFAN_M = 2

private const val ITEM_WORKS_KEY = 3

/** The trigger is two tiles wide; from the east one he takes a step across first. */
private const val EAST_TRIGGER_COLUMN = 13

private const val HONEY_GIFT = 10

/** `TRAINER_GALACTIC_GRUNT_FLOAROMA_MEADOW_1` and `_2`. */
private const val GRUNT_1_TRAINER = 296

private const val GRUNT_2_TRAINER = 297
