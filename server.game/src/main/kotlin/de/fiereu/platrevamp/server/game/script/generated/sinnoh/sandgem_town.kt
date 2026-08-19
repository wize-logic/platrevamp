package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.dialog.generated.sinnoh.SandgemTown
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The counterpart goes back to the spot outside the lab once the player has been inside it, and the
 * rest of the body picks whether they are drawn as Dawn or as Lucas — graphics this server does not
 * model, the same no-op [Route201_OnTransition] carries.
 */
internal object SandgemTown_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_SANDGEM_TOWN_STATE) == 1) {
      ctx.repositionNpc(COUNTERPART, COUNTERPART_X, COUNTERPART_Y)
    }
  }
}

/**
 * Walking into Sandgem for the first time: the counterpart spots the player on the town's west
 * edge, walks them across to the lab door, and the rival comes out of it at a run on the way past.
 *
 * The trigger is the column at x=164 over six rows, and the decomp writes the scene out six times,
 * once per row. Both walks are the same shape with the row in them: he comes west to whichever tile
 * the player is standing beside, and then the pair of them go back east to the door.
 */
internal object SandgemTown_CoordEvent_CounterpartLeadToLab : Script {
  override suspend fun run(ctx: ScriptContext) {
    val row = ctx.playerY

    ctx.moveNpc(COUNTERPART, MovementStep.DELAY_16)
    ctx.moveSelfAndNpcs(playerNoticeCounterpart(row), COUNTERPART to counterpartWalkToPlayer(row))
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTown.LucasTheProfsWaitingToSeeYou
        else SandgemTown.DawnTheProfessorIsWaiting)

    ctx.moveSelfAndNpcs(playerWalkToLab(row), COUNTERPART to counterpartWalkToLab(row))
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTown.LucasThisIsItOurLab else SandgemTown.DawnThisIsItOurLab)

    rivalBurstsOutOfTheLab(ctx)

    ctx.sayNpc(
        COUNTERPART, if (ctx.isFemale) SandgemTown.LucasLetsGoIn else SandgemTown.DawnLetsGoInside)
    ctx.moveSelfAndNpcs(
        listOf(
            MovementStep.DELAY_8,
            MovementStep.FACE_UP,
            MovementStep.DELAY_16,
            MovementStep.WALK_UP,
            MovementStep.WALK_UP,
        ),
        COUNTERPART to
            listOf(
                MovementStep.WALK_UP,
                MovementStep.WALK_LEFT,
                MovementStep.WALK_UP,
                MovementStep.SET_INVISIBLE,
            ),
    )
    ctx.removeNpc(COUNTERPART)
    ctx.setVar(SinnohVars.VAR_SANDGEM_TOWN_STATE, 1)
    ctx.warp(
        Region.SINNOH.wireValue.toInt(),
        LAB_BANK,
        LAB_MAP,
        LAB_ENTRY_X,
        LAB_ENTRY_Y,
        Direction.UP,
    )
  }
}

/** The second front-door thud of the opening, and the last the rival is seen before Jubilife. */
private suspend fun rivalBurstsOutOfTheLab(ctx: ScriptContext) {
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_RIVAL)
  ctx.showNpc(RIVAL)
  ctx.moveNpc(RIVAL, MovementStep.FAST_DOWN, MovementStep.FACE_DOWN, MovementStep.FACE_DOWN)
  // The wall-hit sound is the client's; the box it plays under has no speaker.
  ctx.sign(SandgemTown.BigThud)
  ctx.sayNpc(RIVAL, SandgemTown.OhItsYouPlayer)
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
      RIVAL to
          buildList {
            repeat(2) { add(MovementStep.FAST_RIGHT) }
            add(MovementStep.FAST_DOWN)
            repeat(7) { add(MovementStep.FAST_RIGHT) }
          },
      COUNTERPART to listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
  )
  ctx.removeNpc(RIVAL)
}

/**
 * Coming back out of the lab with a Pokedex: Rowan follows the player out to hand over TM27, and
 * the counterpart then walks them along the row of buildings naming each one.
 */
internal object SandgemTown_OnFrame_ExitLab : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_PROF_ROWAN)
    ctx.showNpc(PROF_ROWAN)
    ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_DOWN)
    ctx.sayNpc(PROF_ROWAN, SandgemTown.BigPlayer)
    ctx.moveSelfAndNpcs(listOf(MovementStep.FACE_UP), COUNTERPART to listOf(MovementStep.DELAY_8))

    ctx.sayNpc(PROF_ROWAN, SandgemTown.TakeThisAsWell)
    ctx.giveItem(Items.TM27)
    ctx.sayNpc(PROF_ROWAN, SandgemTown.ContainsTheMoveReturn)
    ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_UP, MovementStep.SET_INVISIBLE)
    ctx.removeNpc(PROF_ROWAN)
    // The decomp clears his hide flag on the way in and never sets it again, leaning on an engine
    // object list this server does not keep across a map load; without this he would be standing
    // outside his own lab for ever afterwards. `TwinleafTown_CoordEvent_RivalThud` does the same.
    ctx.setFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_PROF_ROWAN)

    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTown.LucasWellIllBeProfessorHadTMs
        else SandgemTown.DawnIDidntKnowProfessorHadTMs)
    ctx.moveSelfAndNpcs(listOf(MovementStep.FACE_DOWN), COUNTERPART to listOf(MovementStep.WALK_UP))
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTown.LucasShowYouAFewThings
        else SandgemTown.DawnIllActAsYourMentor)

    // The Pokemon Center, then the Mart beside it: the same walk east twice over.
    ctx.moveSelfAndNpcs(
        buildList {
          add(MovementStep.WALK_DOWN)
          repeat(9) { add(MovementStep.WALK_RIGHT) }
          add(MovementStep.FACE_UP)
        },
        COUNTERPART to walkEastAndFaceNorth(10),
    )
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTown.LucasThisIsThePokemonCenter
        else SandgemTown.DawnThisIsThePokemonCenter)

    ctx.moveSelfAndNpcs(walkEastAndFaceNorth(10), COUNTERPART to walkEastAndFaceNorth(10))
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTown.LucasThisIsThePokeMart else SandgemTown.DawnThisIsThePokeMart)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT),
        COUNTERPART to listOf(MovementStep.FACE_LEFT, MovementStep.DELAY_8),
    )
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTown.LucasLetYourFamilyKnow else SandgemTown.DawnLetYourFamilyKnow)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN, MovementStep.FACE_LEFT),
        COUNTERPART to
            buildList {
              add(MovementStep.WALK_DOWN)
              repeat(5) { add(MovementStep.WALK_LEFT) }
              repeat(10) { add(MovementStep.WALK_UP) }
            },
    )
    ctx.removeNpc(COUNTERPART)
    ctx.setVar(SinnohVars.VAR_SANDGEM_TOWN_STATE, 2)
  }
}

private fun walkEastAndFaceNorth(steps: Int): List<MovementStep> = buildList {
  repeat(steps) { add(MovementStep.WALK_RIGHT) }
  add(MovementStep.FACE_UP)
}

/** Whichever tile of the trigger column the player stopped on, the counterpart comes to it. */
private fun counterpartWalkToPlayer(row: Int): List<MovementStep> =
    when (row) {
      843 -> listOf(west(4), listOf(MovementStep.WALK_UP)).flatten()
      844 ->
          listOf(
              MovementStep.WALK_LEFT,
              MovementStep.WALK_LEFT,
              MovementStep.WALK_UP,
              MovementStep.WALK_LEFT,
          )
      845 -> west(3)
      846 -> west(4) + MovementStep.FACE_DOWN
      847 -> west(4) + MovementStep.WALK_DOWN
      // 848, and the fallback: the far south end of the column.
      else -> west(4) + listOf(MovementStep.WALK_DOWN, MovementStep.WALK_DOWN)
    }

/**
 * Three rows turn the player round to look at him; on the two middle ones he is already in view.
 */
private fun playerNoticeCounterpart(row: Int): List<MovementStep> =
    when (row) {
      843 -> listOf(MovementStep.DELAY_16, MovementStep.FACE_DOWN)
      844,
      845 -> emptyList()
      else -> listOf(MovementStep.DELAY_16, MovementStep.FACE_UP)
    }

/** And back east to the lab door, which both of them end up standing under. */
private fun counterpartWalkToLab(row: Int): List<MovementStep> =
    when (row) {
      843 -> east(5) + MovementStep.FACE_UP
      844 -> east(4) + MovementStep.FACE_UP
      845 -> listOf(MovementStep.WALK_UP) + east(4) + MovementStep.FACE_UP
      846 -> east(2) + MovementStep.WALK_UP + east(3) + MovementStep.FACE_UP
      else -> north(2) + east(5) + MovementStep.FACE_UP
    }

private fun playerWalkToLab(row: Int): List<MovementStep> =
    when (row) {
      843 -> listOf(MovementStep.WALK_DOWN) + east(4) + MovementStep.FACE_UP
      844 -> east(4) + MovementStep.FACE_UP
      845 -> listOf(MovementStep.WALK_RIGHT, MovementStep.WALK_UP) + east(3) + MovementStep.FACE_UP
      846 ->
          listOf(MovementStep.WALK_UP) +
              east(2) +
              MovementStep.WALK_UP +
              east(2) +
              MovementStep.FACE_UP
      847 -> north(3) + east(4) + MovementStep.FACE_UP
      else -> north(4) + east(4) + MovementStep.FACE_UP
    }

private fun west(steps: Int) = List(steps) { MovementStep.WALK_LEFT }

private fun east(steps: Int) = List(steps) { MovementStep.WALK_RIGHT }

private fun north(steps: Int) = List(steps) { MovementStep.WALK_UP }

internal object SandgemTown_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SandgemTown.PokemonAreSoCool)
}

internal object SandgemTown_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SandgemTown.ItsAPokedexIsntIt)
}

internal object SandgemTown_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SandgemTown.IdBetterSaveThis)
}

internal object SandgemTown_RowansComeBack_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SandgemTown.RowansComeBack)
}

internal object SandgemTown_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SandgemTown.MapSign)
}

internal object SandgemTown_SignboardPokemonResearchLab : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SandgemTown.SignPokemonResearchLab)
}

internal object SandgemTown_SignboardCounterpartsHouse : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SandgemTown.SignCounterpartsHouse)
}

internal object SandgemTown_SignboardPokeMart : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SandgemTown.SignPokeMart)
}

internal object SandgemTown_SignboardPokemonCenter : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SandgemTown.SignPokemonCenter)
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN`, keyed `region:bank:map:id`. */
internal val SandgemTownScripts: Map<String, Script> =
    mapOf(
        "3:1:162:1" to SandgemTown_OnTransition,
        "3:1:162:2" to SandgemTown_CoordEvent_CounterpartLeadToLab,
        "3:1:162:3" to SandgemTown_OnFrame_ExitLab,
        "3:1:162:4" to SandgemTown_Youngster,
        "3:1:162:5" to SandgemTown_PokemonBreederM,
        "3:1:162:6" to SandgemTown_PokemonBreederF,
        "3:1:162:7" to SandgemTown_RowansComeBack_Unused,
        "3:1:162:8" to SandgemTown_MapSignpost,
        "3:1:162:9" to SandgemTown_SignboardPokemonResearchLab,
        "3:1:162:10" to SandgemTown_SignboardCounterpartsHouse,
        "3:1:162:11" to SandgemTown_SignboardPokeMart,
        "3:1:162:12" to SandgemTown_SignboardPokemonCenter,
    )

/** `LOCALID_RIVAL`, `LOCALID_SANDGEM_COUNTERPART` and `LOCALID_PROF_ROWAN`. */
private const val RIVAL = 3

private const val COUNTERPART = 4

private const val PROF_ROWAN = 14

/** Where `SandgemTown_SetCounterpartPositionExitLab` puts him back. */
private const val COUNTERPART_X = 168

private const val COUNTERPART_Y = 845

private const val LAB_BANK = 1
private const val LAB_MAP = 166
private const val LAB_ENTRY_X = 7
private const val LAB_ENTRY_Y = 15
