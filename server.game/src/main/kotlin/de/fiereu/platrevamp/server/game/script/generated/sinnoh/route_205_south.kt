package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route205South
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** `End` and nothing else. */
internal object Route205South_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object Route205South_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route205South.ManyPoisonTypePokemon)
}

internal object Route205South_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route205South.SlatherHoneyOnATree)
}

/** The two grunts across the road north, talked to rather than walked into. */
internal object Route205South_Grunts : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GRUNT_WEST, MovementStep.FACE_DOWN)
    ctx.say(Route205South.TeamGalacticConductingResearch)
    ctx.moveNpc(GRUNT_EAST, MovementStep.FACE_DOWN)
    ctx.setFlag(SinnohFlags.FLAG_DUMMY_0x007F)
    ctx.say(Route205South.ResearchInvolvesCatchingPokemon2)
  }
}

/** And the same pair walked into, who push the player back off the tile. */
internal object Route205South_CoordEvent_Grunts : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GRUNT_WEST, MovementStep.FACE_RIGHT)
    ctx.say(Route205South.TeamGalacticConductingResearch)
    ctx.moveNpc(GRUNT_EAST, MovementStep.FACE_LEFT)
    ctx.say(Route205South.ResearchInvolvesCatchingPokemon1)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_DOWN),
        GRUNT_WEST to listOf(MovementStep.WALK_RIGHT, MovementStep.WALK_LEFT),
    )
    ctx.moveNpc(GRUNT_EAST, MovementStep.FACE_DOWN)
    ctx.setFlag(SinnohFlags.FLAG_DUMMY_0x007F)
  }
}

/**
 * The engineer's daughter, sitting where the road turns. Hearing her is what takes the pair of
 * grunts out of Floaroma Town and opens the meadow, so both ways of meeting her write the same
 * three things down.
 */
internal object Route205South_LittleGirl : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_ROUTE_205_SOUTH_LITTLE_GIRL)) {
      ctx.say(Route205South.IWantToSeeMyPapa)
      return
    }
    hearHerOut(ctx)
    ctx.say(Route205South.HelpIWantToSeeMyPapa)
  }
}

/** Walking past her does it too: she calls out from whichever of the six rows the player is on. */
internal object Route205South_CoordEvent_LittleGirl : Script {
  override suspend fun run(ctx: ScriptContext) {
    val fromTheNorth = ctx.playerY <= LITTLE_GIRL_ROW
    ctx.moveSelfAndNpcs(
        listOf(if (fromTheNorth) MovementStep.FACE_DOWN else MovementStep.FACE_UP),
        LITTLE_GIRL to listOf(if (fromTheNorth) MovementStep.FACE_UP else MovementStep.FACE_DOWN),
    )
    hearHerOut(ctx)
    ctx.sayNpc(LITTLE_GIRL, Route205South.HelpIWantToSeeMyPapa)
  }
}

private fun hearHerOut(ctx: ScriptContext) {
  if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_ROUTE_205_SOUTH_LITTLE_GIRL)) return
  ctx.setFlag(SinnohFlags.FLAG_HIDE_FLOAROMA_TOWN_GRUNTS)
  ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_ROUTE_205_SOUTH_LITTLE_GIRL)
  ctx.setVar(SinnohVars.VAR_VALLEY_WINDWORKS_STATE, 1)
}

internal object Route205South_ArrowSignpostFloaromaTown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route205South.SignFloaromaTown)
}

internal object Route205South_ArrowSignpostEternaForest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route205South.SignEternaForest)
}

internal object Route205South_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(Route205South.TrainerTipsItemsAutomaticallySorted)
}

/** Script ids on `MAP_HEADER_ROUTE_205_SOUTH`, keyed `region:bank:map:id`. */
internal val Route205SouthScripts: Map<String, Script> =
    mapOf(
        "3:1:91:1" to Route205South_OnTransition,
        "3:1:91:2" to Route205South_BugCatcher,
        "3:1:91:3" to Route205South_Youngster,
        "3:1:91:4" to Route205South_Grunts,
        "3:1:91:5" to Route205South_LittleGirl,
        "3:1:91:6" to Route205South_CoordEvent_LittleGirl,
        "3:1:91:7" to Route205South_CoordEvent_Grunts,
        "3:1:91:8" to Route205South_ArrowSignpostFloaromaTown,
        "3:1:91:9" to Route205South_ArrowSignpostEternaForest,
        "3:1:91:10" to Route205South_TrainerTipsSignpost,
    )

/** The map's object events, in the order its table lists them. */
private const val GRUNT_EAST = 12

private const val GRUNT_WEST = 13

private const val LITTLE_GIRL = 18

/** The row she sits on; the trigger covers three rows either side of it. */
private const val LITTLE_GIRL_ROW = 661
