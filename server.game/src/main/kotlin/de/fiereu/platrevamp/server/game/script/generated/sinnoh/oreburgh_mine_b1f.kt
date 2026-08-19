package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghMineB1f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** The hiker with the Flame Plate is only here while the Arceus event is running. */
internal object OreburghMineB1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_OREBURGH_MINE)
    if (ctx.getVar(SinnohVars.VAR_ARCEUS_EVENT_STATE) == 1) {
      ctx.clearFlag(SinnohFlags.FLAG_HIDE_OREBURGH_MINE_B1F_HIKER)
    } else {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_OREBURGH_MINE_B1F_HIKER)
    }
  }
}

internal object OreburghMineB1F_Worker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghMineB1f.OreburghMineB1F_Text_EveryoneKeepsTheirOwnPokemon)
}

internal object OreburghMineB1F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghMineB1f.OreburghMineB1F_Text_SomeRocksStartedMoving)
}

/** He gives the plate and climbs out; a full bag makes him wait for the player to come back. */
internal object OreburghMineB1F_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(
        if (ctx.isFlagSet(SinnohFlags.FLAG_COULD_NOT_RECEIVE_OREBURGH_MINE_B1F_FLAME_PLATE))
            OreburghMineB1f.OreburghMineB1F_Text_YouMayHaveItIfYoudLike
        else OreburghMineB1f.OreburghMineB1F_Text_IFoundSomethingInteresting)

    if (!ctx.giveItem(Items.FLAME_PLATE)) {
      ctx.say(OreburghMineB1f.OreburghMineB1F_Text_YouHaveAnOverabundance)
      ctx.setFlag(SinnohFlags.FLAG_COULD_NOT_RECEIVE_OREBURGH_MINE_B1F_FLAME_PLATE)
      return
    }
    ctx.say(OreburghMineB1f.OreburghMineB1F_Text_CreatedAtSameTimeAsSinnoh)

    // He goes up the ladder; from the westmost of the three rows he steps across to it first.
    val toTheLadder =
        (if (ctx.playerY == WEST_ROW) listOf(MovementStep.WALK_LEFT) else emptyList()) +
            List(3) { MovementStep.WALK_UP }
    ctx.moveNpc(HIKER, *toTheLadder.toTypedArray())
    ctx.removeNpc(HIKER)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_OREBURGH_MINE_B1F_HIKER)
  }
}

/** Script ids on `MAP_HEADER_OREBURGH_MINE_B1F`, keyed `region:bank:map:id`. */
internal val OreburghMineB1fScripts: Map<String, Script> =
    mapOf(
        "3:0:198:1" to OreburghMineB1F_OnTransition,
        "3:0:198:2" to OreburghMineB1F_Worker,
        "3:0:198:3" to OreburghMineB1F_Twin,
        "3:0:198:4" to OreburghMineB1F_Hiker,
    )

/** `LOCALID_HIKER`, the map's fourth object event. */
private const val HIKER = 3

private const val WEST_ROW = 3
