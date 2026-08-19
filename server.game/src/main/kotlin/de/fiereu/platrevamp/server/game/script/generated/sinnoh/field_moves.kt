package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FieldMoves
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * The obstacles a field move clears, which are objects rather than tiles: **688** of them across
 * Sinnoh — 49 cut trees, 590 smashable rocks, 49 strength boulders.
 *
 * These are not keyed to a map. An obstacle's script id is `SCRIPT_ID_OFFSET_FIELD_MOVES + n`
 * (10000), one of the offset chunks a DS build turns a symbol into (SETTLED §94), so one script
 * answers for every map that places one. `ScriptRegistry.forMap` already falls back to the bare
 * label after its keyed miss, which is what makes a shared id resolve; nothing in the region uses a
 * map-local id above **45**, so a bare key at 10000 can collide with nothing.
 *
 * The three tile walls — Surf, Waterfall and Rock Climb — are the other half of the same file, and
 * they are reached from the tile the player faces rather than from an object (`FieldMoveService`,
 * `InteractionService.onTileInteract`). Each of them ends by moving the avatar, and Surf leaves it
 * in a state the client draws and walks differently, which is the one piece of an HM this server
 * cannot do alone (SETTLED §96).
 *
 * Each of the three obstacles is the same four questions — is there something in the party that
 * knows the move, is the badge earned, does the player want to, and then the obstacle is gone. All
 * four are this server's. Cut and Rock Smash need no wire; Strength tells the client the
 * flag is on so the engine will slide the boulder. The cut-in animation and
 * the smashing are the client's and are left out rather than faked.
 */
internal object FieldMoves_CutTree : Script {
  override suspend fun run(ctx: ScriptContext) =
      clearObstacle(
          ctx,
          moveId = MOVE_CUT,
          badge = Badge.FOREST,
          ask = FieldMoves.WouldYouLikeToUseCut,
          refuse = FieldMoves.TreeLooksLikeCanBeCut,
          used = FieldMoves.PokemonUsedCut,
      )
}

internal object FieldMoves_Rock : Script {
  override suspend fun run(ctx: ScriptContext) =
      clearObstacle(
          ctx,
          moveId = MOVE_ROCK_SMASH,
          badge = Badge.COAL,
          ask = FieldMoves.WouldYouLikeToUseRockSmash,
          refuse = FieldMoves.PokemonMayBeAbleToSmashRock,
          used = FieldMoves.PokemonUsedRockSmash,
      )
}

/**
 * Strength is the one that does not remove its boulder. The decomp sets `FLAG_STRENGTH_ACTIVE`
 * (`DoStrengthFunc`) and leaves the rock where it is; walking into it then slides it. The server
 * owns that flag and the boulder's tile, and tells the client so the engine will animate the
 * same push.
 */
internal object FieldMoves_Boulder : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.strengthActive) {
      ctx.say(FieldMoves.StrengthMadePossibleToMove)
      return
    }
    if (!ctx.partyKnowsMove(MOVE_STRENGTH) || !ctx.hasBadge(Badge.MINE)) {
      ctx.say(FieldMoves.BoulderMayBeAbleToPush)
      return
    }
    if (!ctx.askYesNo(FieldMoves.WouldYouLikeToUseStrength)) return
    ctx.useStrength()
    ctx.say(FieldMoves.PokemonUsedStrength)
    ctx.say(FieldMoves.PokemonStrengthMadePossibleToMove)
  }
}

/**
 * The water tile in front of the player.
 *
 * The badge and the move are asked *before* the words, because on the cartridge they are asked by
 * the dispatcher rather than by the script: `Field_TileBehaviorToScript` only returns this script
 * when `TrainerInfo_HasBadge(info, 3)` and `Party_HasMonWithMove(MOVE_SURF)` both say yes, so a
 * player without either presses A at the sea and hears nothing at all. That silence is the retail
 * behaviour and it is kept here rather than improved on.
 */
internal object FieldMoves_Water : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.partyKnowsMove(MOVE_SURF) || !ctx.hasBadge(Badge.FEN)) return
    if (!ctx.askYesNo(FieldMoves.WouldYouLikeToUseSurf)) return
    // A tile has nobody to speak, so these boxes are signs: `ScriptManager_Set` is passed a null
    // object for a tile-behaviour script, where an obstacle passes the object that was talked to.
    ctx.sign(FieldMoves.PokemonUsedSurf)
    ctx.useSurf()
  }
}

/** The wall of rock, which is climbed in the direction the player is facing it from. */
internal object FieldMoves_RockyWall : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.partyKnowsMove(MOVE_ROCK_CLIMB) || !ctx.hasBadge(Badge.ICICLE)) {
      ctx.sign(FieldMoves.RockyWallWillMoveScale)
      return
    }
    if (!ctx.askYesNo(FieldMoves.WouldYouLikeToUseRockClimb)) return
    ctx.sign(FieldMoves.PokemonUsedRockClimb)
    ctx.useRockClimb()
  }
}

/** The falls, which are climbed. Riding one down is a step, and needs neither move nor script. */
internal object FieldMoves_Waterfall : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.partyKnowsMove(MOVE_WATERFALL) || !ctx.hasBadge(Badge.BEACON)) {
      ctx.sign(FieldMoves.WallOfWater)
      return
    }
    if (!ctx.askYesNo(FieldMoves.WouldYouLikeToUseWaterfall)) return
    ctx.sign(FieldMoves.PokemonUsedWaterfall)
    ctx.useWaterfall()
  }
}

/** Ask, then the obstacle is gone for this player — the decomp's `RemoveObject VAR_LAST_TALKED`. */
private suspend fun clearObstacle(
    ctx: ScriptContext,
    moveId: Int,
    badge: Badge,
    ask: de.fiereu.platrevamp.common.dialog.DialogLine,
    refuse: de.fiereu.platrevamp.common.dialog.DialogLine,
    used: de.fiereu.platrevamp.common.dialog.DialogLine,
) {
  if (!ctx.partyKnowsMove(moveId) || !ctx.hasBadge(badge)) {
    ctx.say(refuse)
    return
  }
  if (!ctx.askYesNo(ask)) return
  ctx.say(used)
  ctx.removeNpcTalkedTo()
}

/**
 * The field-move scripts, keyed by the shared id the offset table gives them rather than by a map.
 *
 * The numbers are this file's own `ScriptEntry` order in `scripts_field_moves.s`, which is what
 * `SCRIPT_ID(FIELD_MOVES, n)` in `Field_TileBehaviorToScript` counts: 3 is the rocky wall, 4 the
 * water and 6 the waterfall. 5 is Defog, which gates nothing, and 7 onward are the same moves used
 * from the bag menu, which this client has no menu for.
 */
internal val FieldMovesScripts: Map<String, Script> =
    mapOf(
        "10000" to FieldMoves_CutTree,
        "10001" to FieldMoves_Rock,
        "10002" to FieldMoves_Boulder,
        "10003" to FieldMoves_RockyWall,
        "10004" to FieldMoves_Water,
        "10006" to FieldMoves_Waterfall,
    )

private const val MOVE_CUT = 15
private const val MOVE_SURF = 57
private const val MOVE_WATERFALL = 127
private const val MOVE_ROCK_CLIMB = 431
private const val MOVE_STRENGTH = 70
private const val MOVE_ROCK_SMASH = 249
