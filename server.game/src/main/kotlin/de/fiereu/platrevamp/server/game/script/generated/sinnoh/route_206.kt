package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route206
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object Route206_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_CYCLING_ROAD_UNUSED)
}

/**
 * Cycling Road, whose whole body is `ForceBicycling` — the avatar state that puts the player on a
 * bike and keeps them on it, which is `PlayerAvatar`'s and the same told-not-asked wall Surf is
 * behind (SETTLED §96), with no retail bit of its own on 0x28 to tell it with. The road is walkable
 * on foot here; the flags it sets are kept so the gates either end read the right thing.
 */
internal object Route206_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.playerX in CYCLING_ROAD_WEST..CYCLING_ROAD_EAST &&
        (ctx.playerY == CYCLING_ROAD_NORTH_GATE_ROW ||
            ctx.playerY == CYCLING_ROAD_SOUTH_GATE_ROW)) {
      ctx.setFlag(SinnohFlags.FLAG_MAP_LOCAL_0x03)
      ctx.setFlag(SinnohFlags.FLAG_ON_CYCLING_ROAD)
    }
  }
}

internal object Route206_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route206.TwoCavesOnRoute206)
}

internal object Route206_ArrowSignpostEternaCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route206.SignEternaCity)
}

internal object Route206_ArrowSignpostOreburghCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route206.SignOreburghCity)
}

/** Script ids on `MAP_HEADER_ROUTE_206`, keyed `region:bank:map:id`. */
internal val Route206Scripts: Map<String, Script> =
    mapOf(
        "3:1:94:1" to Route206_OnTransition,
        "3:1:94:2" to Route206_OnResume,
        "3:1:94:3" to Route206_Hiker,
        "3:1:94:4" to Route206_ArrowSignpostEternaCity,
        "3:1:94:5" to Route206_ArrowSignpostOreburghCity,
    )

/** The eight columns the road runs on, and the row inside each of its two gates. */
private const val CYCLING_ROAD_WEST = 299

private const val CYCLING_ROAD_EAST = 306

private const val CYCLING_ROAD_NORTH_GATE_ROW = 576

private const val CYCLING_ROAD_SOUTH_GATE_ROW = 681
