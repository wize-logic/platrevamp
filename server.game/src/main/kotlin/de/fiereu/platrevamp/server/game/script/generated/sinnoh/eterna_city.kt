package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCity
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The two people who stand in the way out of Eterna stop doing it once the player has both the
 * Bicycle and the Explorer Kit, which is what `VAR_ETERNA_CITY_BLOCK_EXITS_STATE` is for.
 */
internal object EternaCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_ETERNA_CITY_STATE) == CYNTHIA_WAITING_WITH_EGG) {
      ctx.repositionNpc(CYNTHIA, 307, 541)
    }
    if (ctx.hasItem(Items.BICYCLE) && ctx.hasItem(Items.EXPLORER_KIT)) {
      ctx.setVar(SinnohVars.VAR_ETERNA_CITY_BLOCK_EXITS_STATE, 0)
    }
  }
}

/**
 * Cynthia by the statue, and HM01: this is where Cut arrives, which is the field move the road out
 * of Eterna and half of Sinnoh's shortcuts are behind.
 *
 * The trigger is an L of seven tiles and the decomp writes the scene out once per tile; she is put
 * down beside whichever one and walks the same two steps from all of them.
 */
internal object EternaCity_CoordEvent_CynthiaGiveCut : Script {
  override suspend fun run(ctx: ScriptContext) {
    val onTheTopRow = ctx.playerY == STATUE_TOP_ROW
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ETERNA_CITY_CYNTHIA)
    ctx.showNpcAt(
        CYNTHIA,
        if (onTheTopRow) ctx.playerX + CYNTHIA_TOP_ROW_OFFSET else CYNTHIA_COLUMN,
        ctx.playerY + if (onTheTopRow) CYNTHIA_TOP_ROW_ROW_OFFSET else 0,
    )
    // Nine tiles west along the row she was walking, and one north on the top row of the trigger.
    ctx.moveNpc(
        CYNTHIA,
        *(List(9) { MovementStep.WALK_LEFT } +
                (if (onTheTopRow) listOf(MovementStep.WALK_UP) else emptyList()))
            .toTypedArray())
    ctx.moveSelf(if (onTheTopRow) MovementStep.FACE_DOWN else MovementStep.FACE_RIGHT)

    ctx.sayNpc(CYNTHIA, EternaCity.OhYouHaveAPokedex)
    ctx.moveNpc(
        CYNTHIA,
        MovementStep.FACE_RIGHT,
        MovementStep.DELAY_16,
        if (onTheTopRow) MovementStep.FACE_UP else MovementStep.FACE_LEFT)
    ctx.sayNpc(CYNTHIA, EternaCity.TryUsingThis)
    ctx.giveItem(Items.HM01)
    ctx.sayNpc(CYNTHIA, EternaCity.CutCanBeUsedInField)

    // West off the statue's terrace and away south down the length of the city.
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT),
        CYNTHIA to
            buildList {
              if (!onTheTopRow) add(MovementStep.WALK_DOWN)
              repeat(if (onTheTopRow) 5 + (ctx.playerX - STATUE_WEST_COLUMN) else 6) {
                add(MovementStep.WALK_LEFT)
              }
              repeat(10) { add(MovementStep.WALK_DOWN) }
            },
    )
    ctx.removeNpc(CYNTHIA)
    ctx.setVar(SinnohVars.VAR_ETERNA_CITY_STATE, 2)
  }
}

/**
 * The rival runs the player into the statue, and Cyrus is standing at it.
 *
 * The two camera pans are refused (`SCRIPTS.md`); the boxes stay where the scene
 * stands, and the one with nobody under it is a sign.
 */
internal object EternaCity_CoordEvent_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    val row = ctx.playerY
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ETERNA_CITY_RIVAL)
    ctx.showNpcAt(RIVAL, RIVAL_RUN_START_X, RIVAL_RUN_START_Y)
    // He comes up the west side and turns east into whichever of the three rows the player is on.
    ctx.moveSelfAndNpcs(
        listOf(
            MovementStep.DELAY_16,
            MovementStep.DELAY_16,
            MovementStep.FAST_RIGHT,
            MovementStep.FACE_LEFT),
        RIVAL to
            (List(RIVAL_RUN_START_Y - row) { MovementStep.FAST_UP } +
                List(4) { MovementStep.FAST_RIGHT }),
    )
    ctx.sign(EternaCity.BigThud)
    ctx.sayNpc(RIVAL, EternaCity.YouCameToSeeStatue)

    // Round in front of the player and then the length of the city east to the statue.
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_16, MovementStep.FACE_DOWN),
        RIVAL to listOf(MovementStep.WALK_DOWN, MovementStep.WALK_RIGHT, MovementStep.FACE_UP),
    )
    ctx.moveSelfAndNpcs(
        buildList {
          if (row > STATUE_TRIGGER_TOP_ROW) add(MovementStep.WALK_UP)
          repeat(18) { add(MovementStep.WALK_RIGHT) }
          add(MovementStep.WALK_DOWN)
          add(MovementStep.WALK_RIGHT)
        },
        RIVAL to List(19) { MovementStep.WALK_RIGHT },
    )
    ctx.sayNpc(RIVAL, EternaCity.WhatThe)
    // The refused pan would have left nobody under this box.
    ctx.sign(EternaCity.SoThisIsEternasStatue)

    ctx.moveNpc(
        CYRUS,
        *(List(3) { MovementStep.WALK_LEFT } + listOf(MovementStep.WALK_UP, MovementStep.FACE_LEFT))
            .toTypedArray())
    ctx.sayNpc(CYRUS, EternaCity.PardonMeStandAside)
    ctx.moveSelfAndNpcs(
        listOf(
            MovementStep.WALK_DOWN,
            MovementStep.FACE_RIGHT,
            MovementStep.DELAY_16,
            MovementStep.FACE_LEFT),
        CYRUS to List(14) { MovementStep.WALK_LEFT },
        RIVAL to listOf(MovementStep.DELAY_16, MovementStep.WALK_IN_PLACE_FAST_LEFT),
    )
    ctx.removeNpc(CYRUS)

    ctx.moveSelfAndNpcs(listOf(MovementStep.FACE_UP), RIVAL to listOf(MovementStep.FAST_DOWN))
    ctx.sayNpc(RIVAL, EternaCity.GoCheckOutStatueSeeYou)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT),
        RIVAL to List(12) { MovementStep.FAST_LEFT },
    )
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_ETERNA_CITY_STATE, 1)
  }
}

/** Cynthia's egg, offered on the way to the bike shop and again by talking to her. */
internal object EternaCity_CoordEvent_CynthiaTryGiveEgg : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ETERNA_CITY_CYNTHIA)
    ctx.showNpcAt(CYNTHIA, EGG_CYNTHIA_COLUMN, ctx.playerY + EGG_CYNTHIA_ROW_OFFSET)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_LEFT),
        CYNTHIA to listOf(MovementStep.DELAY_16, MovementStep.WALK_UP, MovementStep.FACE_RIGHT),
    )
    if (offerTheEgg(ctx)) {
      ctx.moveNpc(CYNTHIA, *List(6) { MovementStep.WALK_DOWN }.toTypedArray())
      ctx.removeNpc(CYNTHIA)
    }
  }
}

internal object EternaCity_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_ETERNA_CITY_STATE) != CYNTHIA_WAITING_WITH_EGG) return
    if (!offerTheEgg(ctx)) return
    ctx.moveNpc(CYNTHIA, *List(6) { MovementStep.WALK_DOWN }.toTypedArray())
    ctx.removeNpc(CYNTHIA)
  }
}

/** True when the egg was taken; a refusal or a full party leaves her where she is to ask again. */
private suspend fun offerTheEgg(ctx: ScriptContext): Boolean {
  if (!ctx.askYesNoNpc(CYNTHIA, EternaCity.WillYouAcceptEgg)) {
    ctx.sayNpc(CYNTHIA, EternaCity.DontFeelObligated)
    ctx.setVar(SinnohVars.VAR_ETERNA_CITY_STATE, CYNTHIA_WAITING_WITH_EGG)
    return false
  }
  if (ctx.partyCount() >= FULL_PARTY) {
    ctx.setVar(SinnohVars.VAR_ETERNA_CITY_STATE, CYNTHIA_WAITING_WITH_EGG)
    ctx.sayNpc(CYNTHIA, EternaCity.NoRoomForEgg)
    return false
  }
  ctx.sayNpc(CYNTHIA, EternaCity.ThatsWonderful)
  ctx.sayNpc(CYNTHIA, EternaCity.KeepEggInYourParty)
  ctx.giveEgg(TOGEPI)
  ctx.setVar(SinnohVars.VAR_ETERNA_CITY_STATE, 5)
  return true
}

/** She stands in the bike shop's doorway until the egg is settled one way or the other. */
internal object EternaCity_CoordEvent_CynthiaBlockBikeShop : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(CYNTHIA, MovementStep.FACE_RIGHT)
    ctx.sayNpc(CYNTHIA, EternaCity.DontLeaveWithoutEgg)
    ctx.moveSelf(MovementStep.WALK_LEFT)
  }
}

/** The south exit, held until the Explorer Kit is in the bag. */
internal object EternaCity_CoordEvent_BlockExitSouth : Script {
  override suspend fun run(ctx: ScriptContext) {
    val eastward = ctx.playerX - BREEDER_F_2_COLUMN
    ctx.moveNpc(BREEDER_F_2, *List(eastward) { MovementStep.WALK_RIGHT }.toTypedArray())
    ctx.moveSelf(MovementStep.FACE_LEFT)
    ctx.say(EternaCity.YouDontHaveExplorerKit_ArrowPrompt)
    ctx.moveNpc(BREEDER_F_2, *List(eastward) { MovementStep.WALK_LEFT }.toTypedArray())
    ctx.moveSelf(MovementStep.WALK_UP)
  }
}

/** And the west exit, held until the Bicycle is. */
internal object EternaCity_CoordEvent_BlockExitWest : Script {
  override suspend fun run(ctx: ScriptContext) {
    val southward = ctx.playerY - BUG_CATCHER_2_ROW
    ctx.moveNpc(BUG_CATCHER_2, *List(southward) { MovementStep.WALK_DOWN }.toTypedArray())
    ctx.moveSelf(MovementStep.FACE_UP)
    ctx.say(EternaCity.YouGotABicycle_ArrowPrompt)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_RIGHT),
        BUG_CATCHER_2 to listOf(MovementStep.WALK_LEFT) + List(southward) { MovementStep.WALK_UP },
    )
  }
}

internal object EternaCity_BugCatcher2 : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(
        if (ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_BICYCLE) &&
            ctx.getVar(SinnohVars.VAR_ROUTE_207_COUNTERPART_TRIGGER_STATE) < 1)
            EternaCity.YouGotABicycle
        else EternaCity.FeelsGreatRidingABike)
    ctx.moveNpc(BUG_CATCHER_2, MovementStep.FACE_DOWN)
  }
}

/** Gardenia, who is out on the street until the player talks to her and she goes in to her gym. */
internal object EternaCity_Gardenia : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(EternaCity.ImThisTownsGymLeader)
    ctx.moveNpc(GARDENIA, MovementStep.FACE_UP, MovementStep.WALK_UP, MovementStep.SET_INVISIBLE)
    ctx.removeNpc(GARDENIA)
  }
}

internal object EternaCity_GruntM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCity.StayAwayFromStatue)
}

internal object EternaCity_GruntM2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCity.IllLetYouKeepPokemon)
}

internal object EternaCity_GruntM3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCity.HaveYouSeenOurBuilding)
}

internal object EternaCity_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCity.GetYourselfABicycle)
}

internal object EternaCity_PokemonBreederF1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_ETERNA_BUILDING))
              EternaCity.WhatWillHappenToGalacticBuilding
          else EternaCity.AtmosphereHasGottenCreepy)
}

internal object EternaCity_PokemonBreederF2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_EXPLORER_KIT))
              EternaCity.GoingUndergroundIsABlast
          else EternaCity.YouDontHaveExplorerKit)
}

internal object EternaCity_RatherFetching_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCity.PokemonAreRatherFetching)
}

internal object EternaCity_BugCatcher1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_ETERNA_BUILDING))
              EternaCity.DoYouUseKickstand
          else EternaCity.GalacticTookFavoritePokemon)
}

internal object EternaCity_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCity.TheySayThisIsAnOldCity)
}

internal object EternaCity_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCity.EternaCitysNotLikeBefore)
}

internal object EternaCity_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCity.AwesomePokemonFromLongAgo)
}

internal object EternaCity_Statue : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaCity.ItsEternaCitysPokemonStatue)
}

internal object EternaCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaCity.EternaCityHistoryLiving)
}

internal object EternaCity_GymSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaCity.SignPokemonGym)
}

internal object EternaCity_SignboardRadRickshawsCycleShop : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaCity.SignRadRickshawsCycleShop)
}

internal object EternaCity_SignboardTeamGalacticEternaBuilding : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaCity.SignTeamGalacticEternaBuilding)
}

internal object EternaCity_SignboardUndergroundMansHouse : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaCity.SignUndergroundMansHouse)
}

internal object EternaCity_SignboardEternaCondominiums : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(EternaCity.SignEternaCondominiums)
}

/** Script ids on `MAP_HEADER_ETERNA_CITY`, keyed `region:bank:map:id`. */
internal val EternaCityScripts: Map<String, Script> =
    mapOf(
        "3:0:65:1" to EternaCity_CoordEvent_CynthiaGiveCut,
        "3:0:65:2" to EternaCity_GruntM1,
        "3:0:65:3" to EternaCity_GruntM2,
        "3:0:65:4" to EternaCity_GruntM3,
        "3:0:65:5" to EternaCity_PokemonBreederM,
        "3:0:65:6" to EternaCity_PokemonBreederF1,
        "3:0:65:7" to EternaCity_RatherFetching_Unused,
        "3:0:65:8" to EternaCity_BugCatcher1,
        "3:0:65:9" to EternaCity_AceTrainerF,
        "3:0:65:10" to EternaCity_ExpertM,
        "3:0:65:11" to EternaCity_NinjaBoy,
        "3:0:65:12" to EternaCity_MapSignpost,
        "3:0:65:13" to EternaCity_GymSignpost,
        "3:0:65:14" to EternaCity_SignboardRadRickshawsCycleShop,
        "3:0:65:15" to EternaCity_SignboardTeamGalacticEternaBuilding,
        "3:0:65:16" to EternaCity_SignboardUndergroundMansHouse,
        "3:0:65:17" to EternaCity_SignboardEternaCondominiums,
        "3:0:65:18" to EternaCity_Statue,
        "3:0:65:19" to EternaCity_PokemonBreederF2,
        "3:0:65:20" to EternaCity_CoordEvent_BlockExitSouth,
        "3:0:65:21" to EternaCity_OnTransition,
        "3:0:65:22" to EternaCity_BugCatcher2,
        "3:0:65:23" to EternaCity_CoordEvent_BlockExitWest,
        "3:0:65:24" to EternaCity_Gardenia,
        "3:0:65:25" to EternaCity_CoordEvent_Rival,
        "3:0:65:26" to EternaCity_CoordEvent_CynthiaTryGiveEgg,
        "3:0:65:27" to EternaCity_CoordEvent_CynthiaBlockBikeShop,
        "3:0:65:28" to EternaCity_Cynthia,
    )

/** The map's object events, in the order its table lists them. */
private const val CYNTHIA = 12

private const val BREEDER_F_2 = 28

private const val BUG_CATCHER_2 = 30

private const val GARDENIA = 31

private const val CYRUS = 32

private const val RIVAL = 33

/** The statue trigger's top row, which is the only one she comes at from the side. */
private const val STATUE_TOP_ROW = 522

private const val CYNTHIA_TOP_ROW_OFFSET = 9

private const val CYNTHIA_TOP_ROW_ROW_OFFSET = 2

private const val CYNTHIA_COLUMN = 313

/** The west end of the statue trigger's top row, which is what her walk home is measured from. */
private const val STATUE_WEST_COLUMN = 304

/** Where she waits by the bike shop, one row below the trigger tile. */
private const val EGG_CYNTHIA_COLUMN = 304

private const val EGG_CYNTHIA_ROW_OFFSET = 8

/** Where the rival comes in from for the statue scene, and the top row of its trigger. */
private const val RIVAL_RUN_START_X = 299

private const val RIVAL_RUN_START_Y = 533

private const val STATUE_TRIGGER_TOP_ROW = 523

/** The two people at the exits stand on these lines. */
private const val BREEDER_F_2_COLUMN = 302

private const val BUG_CATCHER_2_ROW = 531

/** `VAR_ETERNA_CITY_STATE` while Cynthia is still holding the egg. */
private const val CYNTHIA_WAITING_WITH_EGG = 4

private const val FULL_PARTY = 6

private const val TOGEPI = 175
