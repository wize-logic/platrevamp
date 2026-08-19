package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route202
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The counterpart moves to the grass patch he demonstrates the Poke Radar in once the tutorial is
 * behind the player; the rest of the body is the Dawn-or-Lucas graphics this server does not model.
 */
internal object Route202_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_ROUTE_202_STATE) >= 2) ctx.repositionNpc(COUNTERPART, 186, 817)
  }
}

internal object Route202_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route202.SomePokemonOnlyInTheMorning)
}

internal object Route202_ArrowSignpostSandgemTown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route202.SignSandgemTown)
}

internal object Route202_ArrowSignpostJubilifeCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route202.SignJubilifeCity)
}

internal object Route202_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route202.TrainerTipsEarnExpPoints)
}

/**
 * The first step out of Sandgem, and the road north's one gate: the counterpart comes across to
 * meet the player and either sends them home to tell their family or hands over five Poke Balls and
 * gets out of the way.
 *
 * **The catching demonstration is not here.** `StartCatchingTutorial` is a scripted battle the
 * client plays out on its own — a fixed encounter with a fixed script and no decisions in it — and
 * this server has no wire that hands the client a battle to act out. The words either side of it
 * are ported and the Poke Balls are given, so the gate opens; what is missing is the demonstration
 * rather than anything the story turns on.
 */
internal object Route202_CoordEvent_CatchingTutorial : Script {
  override suspend fun run(ctx: ScriptContext) {
    val row = ctx.playerY
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT),
        COUNTERPART to listOf(MovementStep.FACE_RIGHT, MovementStep.DELAY_16),
    )
    ctx.moveNpc(COUNTERPART, *counterpartWalkToPlayer(row).toTypedArray())

    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_PARCEL)) {
      sendThePlayerHome(ctx, row)
      return
    }

    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) Route202.LucasIllDemonstrateHowToCatch
        else Route202.DawnIllDemonstrateHowToCatch)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_LEFT, MovementStep.WALK_LEFT),
        COUNTERPART to listOf(MovementStep.WALK_LEFT, MovementStep.WALK_LEFT),
    )
    ctx.moveNpc(COUNTERPART, MovementStep.FACE_RIGHT)

    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) Route202.LucasIllGiveYouFivePokeBalls
        else Route202.DawnIllGiveYouFivePokeBalls)
    ctx.giveItem(Items.POKE_BALL, POKE_BALLS_GIVEN)
    ctx.sayNpc(COUNTERPART, if (ctx.isFemale) Route202.LucasSeeYouAround else Route202.DawnByeNow)

    ctx.moveNpc(COUNTERPART, *List(12) { MovementStep.WALK_LEFT }.toTypedArray())
    ctx.removeNpc(COUNTERPART)
    ctx.setVar(SinnohVars.VAR_ROUTE_202_STATE, 1)
  }
}

/** No parcel yet, so he steps into the player's tile to push them back east and goes home again. */
private suspend fun sendThePlayerHome(ctx: ScriptContext, row: Int) {
  val told = ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_ROUTE_202_COUNTERPART)
  ctx.sayNpc(
      COUNTERPART,
      when {
        ctx.isFemale && told -> Route202.LucasGoTellYourFamily
        ctx.isFemale -> Route202.LucasDidYouTellYourFamily
        told -> Route202.DawnGoTellYourFamily
        else -> Route202.DawnDidYouTellYourFamily
      })
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.WALK_RIGHT),
      COUNTERPART to
          buildList {
            add(MovementStep.WALK_RIGHT)
            repeat(6) { add(MovementStep.WALK_LEFT) }
            addAll(counterpartWalkHome(row))
            add(MovementStep.FACE_RIGHT)
          },
  )
  ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_ROUTE_202_COUNTERPART)
}

/** He waits on row 827 and comes level with whichever of the five rows the player is on. */
private fun counterpartWalkToPlayer(row: Int): List<MovementStep> = buildList {
  repeat(4) { add(MovementStep.WALK_RIGHT) }
  val northward = COUNTERPART_ROW - row
  repeat(kotlin.math.abs(northward)) {
    add(if (northward > 0) MovementStep.WALK_UP else MovementStep.WALK_DOWN)
  }
  add(MovementStep.WALK_RIGHT)
}

private fun counterpartWalkHome(row: Int): List<MovementStep> = buildList {
  val northward = COUNTERPART_ROW - row
  repeat(kotlin.math.abs(northward)) {
    add(if (northward > 0) MovementStep.WALK_DOWN else MovementStep.WALK_UP)
  }
}

/**
 * The Poke Radar, which he comes back to Route 202 to demonstrate once the player has one.
 *
 * The camera pan over the grass is refused (`SCRIPTS.md`). The three boxes and the
 * state it leaves behind are ported.
 */
internal object Route202_Counterpart : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(
        if (ctx.isFemale) Route202.LucasLetMeExplainPokeRadar else Route202.DawnLetMeShowPokeRadar)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT), COUNTERPART to listOf(MovementStep.FACE_RIGHT))
    ctx.say(
        if (ctx.isFemale) Route202.LucasPokemonInPatchOfGrass
        else Route202.DawnPokemonInPatchOfGrass)

    ctx.moveSelfAndNpcs(listOf(MovementStep.FACE_UP), COUNTERPART to listOf(MovementStep.FACE_DOWN))
    ctx.say(if (ctx.isFemale) Route202.LucasHeresTheStrangePart else Route202.DawnItGetsInteresting)

    ctx.moveNpc(COUNTERPART, *List(6) { MovementStep.WALK_UP }.toTypedArray())
    ctx.removeNpc(COUNTERPART)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_COUNTERPART)
    ctx.setVar(SinnohVars.VAR_ROUTE_202_STATE, 3)
  }
}

/** Script ids on `MAP_HEADER_ROUTE_202`, keyed `region:bank:map:id`. */
internal val Route202Scripts: Map<String, Script> =
    mapOf(
        "3:1:87:1" to Route202_OnTransition,
        "3:1:87:2" to Route202_Youngster,
        "3:1:87:3" to Route202_ArrowSignpostSandgemTown,
        "3:1:87:4" to Route202_ArrowSignpostJubilifeCity,
        "3:1:87:5" to Route202_TrainerTipsSignpost,
        "3:1:87:6" to Route202_CoordEvent_CatchingTutorial,
        "3:1:87:7" to Route202_Counterpart,
    )

/** `LOCALID_COUNTERPART`, and the row he waits on. */
private const val COUNTERPART = 3

private const val COUNTERPART_ROW = 827

private const val POKE_BALLS_GIVEN = 5
