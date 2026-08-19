package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghMineB2f
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * Roark at the bottom of the mine, and the gate on the first badge: he is not in his gym until the
 * player has come down here and found him, and talking to him is what sends him back up.
 *
 * `StartDestroyObstacleAnimation` is the client's rock-smash cut-in; the rock it destroys is a map
 * object this server can only take off the player's screen, which is what `removeNpc` does.
 */
internal object OreburghMineB2F_Roark : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(ROARK, MovementStep.FACE_RIGHT)
    ctx.say(OreburghMineB2f.OreburghMineB2F_Text_StandBackAndWatch)
    ctx.removeNpc(ROCK_SMASH_1)
    ctx.say(OreburghMineB2f.OreburghMineB2F_Text_BouldersNeedToBeSmashed)

    ctx.moveNpc(ROARK, *List(6) { MovementStep.WALK_RIGHT }.toTypedArray())
    ctx.removeNpc(ROARK)
    ctx.setFlag(SinnohFlags.FLAG_ROARK_RETURNED_TO_OREBURGH_GYM)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_OREBURGH_CITY_RIVAL)
  }
}

internal object OreburghMineB2F_Machop1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghMineB2f.OreburghMineB2F_Text_MachopCryMaaacho)
}

internal object OreburghMineB2F_Machop3 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghMineB2f.OreburghMineB2F_Text_MachopCryChopChop)
}

internal object OreburghMineB2F_Machop2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghMineB2f.OreburghMineB2F_Text_MachopCryChopmacho)
}

internal object OreburghMineB2F_Worker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghMineB2f.OreburghMineB2F_Text_IMetMachopOnRoute207)
}

/** Script ids on `MAP_HEADER_OREBURGH_MINE_B2F`, keyed `region:bank:map:id`. */
internal val OreburghMineB2fScripts: Map<String, Script> =
    mapOf(
        "3:0:199:1" to OreburghMineB2F_Roark,
        "3:0:199:2" to OreburghMineB2F_Machop1,
        "3:0:199:3" to OreburghMineB2F_Machop3,
        "3:0:199:4" to OreburghMineB2F_Machop2,
        "3:0:199:5" to OreburghMineB2F_Worker,
    )

/** `LOCALID_ROARK` and the rock he smashes, the map's first two object events. */
private const val ROARK = 0

private const val ROCK_SMASH_1 = 1
