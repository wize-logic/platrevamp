package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FloaromaTown
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** `End` and nothing else: the town has no arrival behaviour of its own. */
internal object FloaromaTown_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** The pair of grunts blocking the meadow gate, who are two objects sharing one script. */
internal object FloaromaTown_Grunts : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GRUNT_WEST, MovementStep.FACE_RIGHT)
    ctx.say(FloaromaTown.ThisDoesntSeemCool)
    ctx.moveNpc(GRUNT_EAST, MovementStep.FACE_LEFT)
    ctx.say(FloaromaTown.DontComplain)
  }
}

internal object FloaromaTown_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE) >= WINDWORKS_CLEARED) {
      ctx.say(FloaromaTown.OddlyPleasantMood)
      return
    }
    ctx.say(FloaromaTown.IWantedToGetFlowers)
    ctx.moveNpc(SCHOOL_KID_M, MovementStep.FACE_UP)
    ctx.say(FloaromaTown.GalacticGuysWentToMeadow)
  }
}

internal object FloaromaTown_LassWest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FloaromaTown.ISimplyLoveItHere)
}

internal object FloaromaTown_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FloaromaTown.WelcomeToFloaroma)
}

internal object FloaromaTown_LassEast : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FloaromaTown.BerriesCanBeFoodForPokemon)
}

internal object FloaromaTown_Camper : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FloaromaTown.DrawnHereByHoney)
}

internal object FloaromaTown_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(FloaromaTown.MapSign)
}

internal object FloaromaTown_SignboardFlowerShop : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(FloaromaTown.SignFlowerShop)
}

internal object FloaromaTown_SignboardFloaromaMeadow : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(FloaromaTown.SignFlowerMeadow)
}

/**
 * The woman with the Gracidea, which she only hands over to a player carrying the event Shaymin.
 * `FindPartySlotWithFatefulEncounterSpecies` is a distribution flag on a Pokemon this server has no
 * event to give out, so the branch that would find one is never taken and she says her other line.
 */
internal object FloaromaTown_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasItem(Items.GRACIDEA)) FloaromaTown.GracideaFlowersBeenAroundLongTime
          else FloaromaTown.DoYouKnowGracideaFlowers)
}

/** Script ids on `MAP_HEADER_FLOAROMA_TOWN`, keyed `region:bank:map:id`. */
internal val FloaromaTownScripts: Map<String, Script> =
    mapOf(
        "3:1:170:1" to FloaromaTown_OnTransition,
        "3:1:170:2" to FloaromaTown_Grunts,
        "3:1:170:3" to FloaromaTown_SchoolKidM,
        "3:1:170:4" to FloaromaTown_LassWest,
        "3:1:170:5" to FloaromaTown_PokemonBreederF,
        "3:1:170:6" to FloaromaTown_LassEast,
        "3:1:170:7" to FloaromaTown_Camper,
        "3:1:170:8" to FloaromaTown_MapSignpost,
        "3:1:170:9" to FloaromaTown_SignboardFlowerShop,
        "3:1:170:10" to FloaromaTown_SignboardFloaromaMeadow,
        "3:1:170:11" to FloaromaTown_Beauty,
    )

/** The map's object events, in the order its table lists them. */
private const val SCHOOL_KID_M = 2

private const val GRUNT_WEST = 7

private const val GRUNT_EAST = 8

/** `VAR_VALLEY_WINDWORKS_TEAM_GALACTIC_STATE` once the building has been cleared. */
private const val WINDWORKS_CLEARED = 2
