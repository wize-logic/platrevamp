package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.TwinleafTown
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Two states the player's house moves on when they step outside: 4 becomes 5 once the running shoes
 * are read about, and 6 becomes 7 once the journal is in hand. `VAR_DUMMY_0x40F4` is the decomp's
 * own name for a var nothing else reads; it is carried because dropping a write is how a ladder
 * quietly loses a rung.
 */
internal object TwinleafTown_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_DUMMY_0x40F4) == 1) ctx.setVar(SinnohVars.VAR_DUMMY_0x40F4, 2)
    when (ctx.getVar(SinnohVars.VAR_PLAYER_HOUSE_STATE)) {
      4 -> ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_STATE, 5)
      6 -> ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_STATE, 7)
    }
  }
}

/**
 * The first thing that happens outside: the rival comes through his own front door at a run,
 * flattens the player against it, remembers he has forgotten something and goes back in. Standing
 * on his doorstep is the trigger, so he is walking into the tile the player is on.
 *
 * The door animation, the wall-hit sound and the music the scene swaps in and out are presentation
 * the client owns and 14.4 refused; the exclamation mark over his head is the same. The decomp
 * clears his hide flag here and never sets it again, leaning on an engine object list this server
 * does not keep across a map load — so the flag goes back up at the end, which is what keeps him
 * from standing on his own doorstep for ever afterwards.
 */
internal object TwinleafTown_CoordEvent_RivalThud : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_RIVAL)
    ctx.showNpc(RIVAL)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP, MovementStep.WALK_DOWN),
        RIVAL to listOf(MovementStep.FAST_DOWN, MovementStep.FACE_UP),
    )
    ctx.sign(TwinleafTown.BigThud)

    // The beat the wall-hit sound and WaitTime hold open before he notices who he hit.
    ctx.moveNpc(RIVAL, MovementStep.DELAY_8)
    ctx.sayNpc(RIVAL, TwinleafTown.GoingToSeeProfRowan)

    ctx.moveSelfAndNpcs(
        listOf(
            MovementStep.DELAY_8,
            MovementStep.FACE_RIGHT,
            MovementStep.DELAY_8,
            MovementStep.FACE_UP,
        ),
        RIVAL to
            listOf(
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.FAST_RIGHT,
                MovementStep.DELAY_8,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_LEFT,
                MovementStep.FACE_DOWN,
            ),
    )
    ctx.sayNpc(RIVAL, TwinleafTown.OhJeezForgotSomething)

    ctx.moveNpc(RIVAL, MovementStep.WALK_UP, MovementStep.SET_INVISIBLE)
    ctx.removeNpc(RIVAL)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_RIVAL)
    ctx.setVar(SinnohVars.VAR_TWINLEAF_TOWN_GUITARIST_TRIGGER_STATE, 1)
    ctx.setVar(SinnohVars.VAR_TWINLEAF_TOWN_RIVAL_TRIGGER_STATE, 1)
  }
}

/**
 * The guitarist by the north exit, who has a different thing to say at each stage of the opening.
 */
internal object TwinleafTown_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          when {
            ctx.isFlagSet(SinnohFlags.FLAG_HAS_POKEDEX) -> TwinleafTown.EveryoneGoesOnAdventures
            ctx.getVar(SinnohVars.VAR_VISITED_LAKE_VERITY_WITH_RIVAL) >= 1 ->
                TwinleafTown.RivalWentTearingOffOuch
            ctx.isFlagSet(SinnohFlags.FLAG_RIVAL_LEFT_HOME) -> TwinleafTown.RivalWentTearingOff
            else -> TwinleafTown.RivalWasLookingForYou2
          })
}

/**
 * The band across the top of the town, which is the only way out to Route 201 and is eight tiles
 * wide: whichever of them the player walks onto, the guitarist cuts them off there and sends them
 * back to the rival. This is the scene the plan named as needing `GetPlayerMapPos` — the decomp
 * writes it out as eight copies of itself, one per column, and it is one path with the column in
 * it.
 */
internal object TwinleafTown_CoordEvent_RivalWasLookingForYou : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GUITARIST, MovementStep.FACE_UP, MovementStep.DELAY_8)
    // The trigger's west end. Anything east of it is the same path with more steps east.
    val column = (ctx.playerX - GUITARIST_TRIGGER_X).coerceIn(0, 7)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.WALK_DOWN, MovementStep.FACE_UP),
        GUITARIST to guitaristStopPath(column),
    )
    ctx.sayNpc(GUITARIST, TwinleafTown.RivalWasLookingForYou1)
    ctx.moveNpc(GUITARIST, *guitaristWalkBackPath(column).toTypedArray())
  }
}

/**
 * Out of his corner, round the front of the player and one step south to block the way north. From
 * the west end he goes round the other side of the fence, which is the one column that is not the
 * others with a different number of steps east.
 */
private fun guitaristStopPath(column: Int): List<MovementStep> =
    if (column == 0) {
      listOf(
          MovementStep.FAST_UP,
          MovementStep.FAST_RIGHT,
          MovementStep.FAST_UP,
          MovementStep.FAST_UP,
          MovementStep.FAST_LEFT,
          MovementStep.FACE_DOWN,
          MovementStep.WALK_DOWN,
      )
    } else {
      buildList {
        repeat(3) { add(MovementStep.FAST_UP) }
        repeat(column) { add(MovementStep.FAST_RIGHT) }
        add(MovementStep.FACE_DOWN)
        add(MovementStep.WALK_DOWN)
      }
    }

/** And back to where he was standing. */
private fun guitaristWalkBackPath(column: Int): List<MovementStep> =
    if (column == 0) {
      listOf(
          MovementStep.WALK_RIGHT,
          MovementStep.WALK_DOWN,
          MovementStep.WALK_DOWN,
          MovementStep.WALK_LEFT,
      )
    } else {
      buildList {
        repeat(column) { add(MovementStep.WALK_LEFT) }
        repeat(2) { add(MovementStep.WALK_DOWN) }
      }
    }

internal object TwinleafTown_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(TwinleafTown.TechnologyBlowsMeAway)
}

/** The breeder south of the player's house, on the same three-stage ladder as the guitarist. */
internal object TwinleafTown_BreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          when {
            ctx.isFlagSet(SinnohFlags.FLAG_HAS_POKEDEX) -> TwinleafTown.HelpingPutTogetherPokedex
            ctx.getVar(SinnohVars.VAR_VISITED_LAKE_VERITY_WITH_RIVAL) >= 1 ->
                TwinleafTown.YouLookGoodTogether
            else -> TwinleafTown.WildPokemonAttack
          })
}

internal object TwinleafTown_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(TwinleafTown.MapSign)
}

internal object TwinleafTown_MailboxPlayer : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(TwinleafTown.PlayersHouse)
}

internal object TwinleafTown_MailboxRival : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(TwinleafTown.RivalsHouse)
}

/** Script ids on `MAP_HEADER_TWINLEAF_TOWN`, keyed `region:bank:map:id`. */
internal val TwinleafTownScripts: Map<String, Script> =
    mapOf(
        "3:1:155:1" to TwinleafTown_OnTransition,
        "3:1:155:2" to TwinleafTown_CoordEvent_RivalThud,
        "3:1:155:3" to TwinleafTown_Guitarist,
        "3:1:155:4" to TwinleafTown_CoordEvent_RivalWasLookingForYou,
        "3:1:155:5" to TwinleafTown_Collector,
        "3:1:155:6" to TwinleafTown_BreederF,
        "3:1:155:7" to TwinleafTown_MapSignpost,
        "3:1:155:8" to TwinleafTown_MailboxPlayer,
        "3:1:155:9" to TwinleafTown_MailboxRival,
    )

/** `LOCALID_RIVAL`, the map's third object event. */
private const val RIVAL = 2

/** `LOCALID_GUITARIST`, its fourth. */
private const val GUITARIST = 3

/** The west end of the eight-tile coordinate trigger the guitarist scene runs from. */
private const val GUITARIST_TRIGGER_X = 108
