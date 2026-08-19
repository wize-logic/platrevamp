package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SolaceonTown
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object SolaceonTown_Rancher1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SolaceonTown.BreathingInRefreshingAir)
}

internal object SolaceonTown_Cowgirl1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(if (ctx.hasBadge(Badge.RELIC)) SolaceonTown.TakeATour else SolaceonTown.TakeItEasy)
}

internal object SolaceonTown_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SolaceonTown.ImTooLittle)
}

internal object SolaceonTown_Cowgirl2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SolaceonTown.IVisitTheLostTower)
}

internal object SolaceonTown_Rancher2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SolaceonTown.UsedToBeNothing)
}

/**
 * The Pokemon History app. The seen-count gate is here. Below fifty species the story continues
 * on the "meet fifty" line. At fifty the decomp would hand over the app; this port takes the
 * already-registered line rather than inventing an app id.
 */
internal object SolaceonTown_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.localDexSeenCount() < 50) SolaceonTown.IfCompetentMetFiftyPokemon
          else SolaceonTown.EachPokemonOwnHistory)
}

internal object SolaceonTown_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SolaceonTown.MapSign)
}

internal object SolaceonTown_SignboardPokemonDayCare : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SolaceonTown.SignPokemonDayCare)
}

internal object SolaceonTown_SignboardPokemonNewsPress : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SolaceonTown.SignPokemonNewsPress)
}

/**
 * Whether the Day-Care man faces the egg is a count this server does not keep, so he keeps the
 * facing the map already gave him.
 */
internal object SolaceonTown_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object SolaceonTown_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * The rival drops in from the north of whichever column the player is on, points at the ruins and
 * runs back the way he came. The music swap and the exclamation marks are the client's.
 */
internal object SolaceonTown_CoordEvent_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SOLACEON_TOWN_RIVAL)
    ctx.showNpcAt(RIVAL, ctx.playerX, RIVAL_ROW)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_UP),
        RIVAL to List(7) { MovementStep.FAST_DOWN },
    )
    ctx.sayNpc(RIVAL, SolaceonTown.Yahoo)
    ctx.moveNpc(
        RIVAL,
        MovementStep.WALK_IN_PLACE_FAST_LEFT,
        MovementStep.DELAY_8,
        MovementStep.WALK_IN_PLACE_FAST_RIGHT,
        MovementStep.DELAY_8,
        MovementStep.FACE_DOWN,
    )
    ctx.sayNpc(RIVAL, SolaceonTown.IGotSomethingCool)
    ctx.sayNpc(RIVAL, SolaceonTown.CheckOutTheRuins)
    ctx.moveNpc(RIVAL, *List(7) { MovementStep.FAST_UP }.toTypedArray())
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_SOLACEON_TOWN_STATE, 1)
  }
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN`, keyed `region:bank:map:id`. */
internal val SolaceonTownScripts: Map<String, Script> =
    mapOf(
        "3:1:177:1" to SolaceonTown_Rancher1,
        "3:1:177:2" to SolaceonTown_Cowgirl1,
        "3:1:177:3" to SolaceonTown_Twin,
        "3:1:177:4" to SolaceonTown_Cowgirl2,
        "3:1:177:5" to SolaceonTown_Rancher2,
        "3:1:177:6" to SolaceonTown_RuinManiac,
        "3:1:177:7" to SolaceonTown_MapSignpost,
        "3:1:177:8" to SolaceonTown_SignboardPokemonDayCare,
        "3:1:177:9" to SolaceonTown_SignboardPokemonNewsPress,
        "3:1:177:10" to SolaceonTown_OnTransition,
        "3:1:177:11" to SolaceonTown_OnResume,
        "3:1:177:12" to SolaceonTown_CoordEvent_Rival,
    )

/** `LOCALID_RIVAL`, the map's nineteenth object event. He is placed on row 661. */
private const val RIVAL = 18

private const val RIVAL_ROW = 661
