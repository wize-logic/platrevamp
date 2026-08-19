package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCityGalacticWarehouse
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object VeilstoneCityGalacticWarehouse_GalacticHQDoor : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.hasItem(Items.STORAGE_KEY)) {
      ctx.sign(VeilstoneCityGalacticWarehouse.ItNeedsASpecialKey)
      return
    }
    if (!ctx.askYesNo(VeilstoneCityGalacticWarehouse.AskUseTheStorageKey)) return
    ctx.setFlag(SinnohFlags.FLAG_USED_STORAGE_KEY)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GALACTIC_WAREHOUSE_GALACTIC_HQ_DOOR)
    ctx.takeItem(Items.STORAGE_KEY)
    ctx.sign(VeilstoneCityGalacticWarehouse.PlayerUsedTheStorageKey)
    ctx.moveNpcs(
        DOOR_WEST to listOf(MovementStep.FAST_LEFT),
        DOOR_EAST to listOf(MovementStep.FAST_RIGHT),
    )
    ctx.removeNpc(DOOR_WEST)
    ctx.removeNpc(DOOR_EAST)
  }
}

/** Looker checks the locked door, points at HM02 Fly, and sends the player on to Pastoria. */
internal object VeilstoneCityGalacticWarehouse_OnFrame_EnterWithLooker : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(LOOKER, MovementStep.WALK_UP, MovementStep.WALK_UP)
    ctx.sayNpc(LOOKER, VeilstoneCityGalacticWarehouse.AKeyIsNecessary)
    ctx.moveSelfAndNpcs(
        List(9) { MovementStep.DELAY_8 } + MovementStep.FACE_RIGHT,
        LOOKER to
            listOf(
                MovementStep.WALK_DOWN,
                MovementStep.WALK_DOWN,
                MovementStep.FACE_LEFT,
                MovementStep.DELAY_8,
                MovementStep.DELAY_8,
                MovementStep.FACE_RIGHT,
                MovementStep.DELAY_8,
                MovementStep.DELAY_8,
            ) +
                List(5) { MovementStep.WALK_RIGHT } +
                listOf(MovementStep.FACE_UP, MovementStep.FACE_LEFT),
    )
    ctx.sayNpc(LOOKER, VeilstoneCityGalacticWarehouse.ThisHMIsFly)
    ctx.moveSelfAndNpcs(
        List(4) { MovementStep.DELAY_8 } + MovementStep.FACE_UP,
        LOOKER to List(5) { MovementStep.WALK_LEFT } + MovementStep.FACE_DOWN,
    )
    ctx.setVar(SinnohVars.VAR_PASTORIA_CITY_STATE, 1)
    ctx.setVar(SinnohVars.VAR_VEILSTONE_CITY_GALACTIC_WAREHOUSE_STATE, 2)
    ctx.sayNpc(LOOKER, VeilstoneCityGalacticWarehouse.WeDidntLearnMuch)
  }
}

internal object VeilstoneCityGalacticWarehouse_Looker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneCityGalacticWarehouse.GalacticTransportedToPastoria)
}

internal object VeilstoneCityGalacticWarehouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_VEILSTONE_CITY_GALACTIC_WAREHOUSE_STATE) < 2) {
      ctx.repositionNpc(LOOKER, LOOKER_ENTRY_X, LOOKER_ENTRY_Y)
    }
  }
}

/** Looker opens the HQ door with the Storage Key and goes on ahead. */
internal object VeilstoneCityGalacticWarehouse_CoordEvent_LookerOpenDoor : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GALACTIC_WAREHOUSE_LOOKER)
    ctx.showNpcAt(LOOKER, LOOKER_AT_DOOR_X, LOOKER_AT_DOOR_Y)
    if (ctx.playerX == 8) {
      ctx.moveSelfAndNpcs(
          List(4) { MovementStep.DELAY_8 } + MovementStep.FACE_RIGHT,
          LOOKER to
              listOf(
                  MovementStep.WALK_UP,
                  MovementStep.WALK_UP,
                  MovementStep.WALK_RIGHT,
                  MovementStep.WALK_UP,
                  MovementStep.FACE_LEFT,
              ),
      )
    } else {
      ctx.moveSelfAndNpcs(
          List(3) { MovementStep.DELAY_8 } + MovementStep.FACE_LEFT,
          LOOKER to
              listOf(
                  MovementStep.WALK_UP,
                  MovementStep.WALK_UP,
                  MovementStep.WALK_UP,
                  MovementStep.FACE_RIGHT,
              ),
      )
    }
    ctx.sayNpc(LOOKER, VeilstoneCityGalacticWarehouse.IHaveKeptYouWaiting)
    ctx.moveNpc(LOOKER, MovementStep.FACE_UP)
    ctx.sayNpc(LOOKER, VeilstoneCityGalacticWarehouse.IWillUseTheStorageKey)
    ctx.setFlag(SinnohFlags.FLAG_USED_STORAGE_KEY)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GALACTIC_WAREHOUSE_GALACTIC_HQ_DOOR)
    ctx.moveNpcs(
        DOOR_WEST to listOf(MovementStep.FAST_LEFT),
        DOOR_EAST to listOf(MovementStep.FAST_RIGHT),
    )
    ctx.removeNpc(DOOR_WEST)
    ctx.removeNpc(DOOR_EAST)
    ctx.moveNpc(LOOKER, if (ctx.playerX == 8) MovementStep.FACE_LEFT else MovementStep.FACE_RIGHT)
    ctx.sayNpc(LOOKER, VeilstoneCityGalacticWarehouse.IWillGoOnAhead)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
        LOOKER to
            List(5) { MovementStep.WALK_UP } +
                listOf(
                    MovementStep.WALK_IN_PLACE_FAST_LEFT,
                    MovementStep.WALK_IN_PLACE_FAST_RIGHT,
                    MovementStep.DELAY_8,
                    MovementStep.DELAY_8,
                ) +
                List(if (ctx.playerX == 8) 6 else 7) { MovementStep.FAST_RIGHT },
    )
    ctx.removeNpc(LOOKER)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_LOOKER)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GALACTIC_WAREHOUSE_LOOKER)
    ctx.setVar(SinnohVars.VAR_VEILSTONE_CITY_GALACTIC_WAREHOUSE_STATE, 4)
  }
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_GALACTIC_WAREHOUSE`, keyed `region:bank:map:id`. */
internal val VeilstoneCityGalacticWarehouseScripts: Map<String, Script> =
    mapOf(
        "3:0:143:1" to VeilstoneCityGalacticWarehouse_GalacticHQDoor,
        "3:0:143:2" to VeilstoneCityGalacticWarehouse_OnFrame_EnterWithLooker,
        "3:0:143:3" to VeilstoneCityGalacticWarehouse_Looker,
        "3:0:143:4" to VeilstoneCityGalacticWarehouse_OnTransition,
        "3:0:143:5" to VeilstoneCityGalacticWarehouse_CoordEvent_LookerOpenDoor,
    )

private const val DOOR_WEST = 2
private const val DOOR_EAST = 3
private const val LOOKER = 4

private const val LOOKER_ENTRY_X = 8
private const val LOOKER_ENTRY_Y = 10
private const val LOOKER_AT_DOOR_X = 8
private const val LOOKER_AT_DOOR_Y = 11
