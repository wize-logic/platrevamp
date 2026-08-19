package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCity
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** The rival, waiting outside the gym to say the leader is not in it. */
internal object OreburghCity_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_OREBURGH_CITY_RIVAL)) {
      ctx.say(OreburghCity.GymLeaderWentDownToTheMine)
      return
    }
    ctx.say(OreburghCity.GymLeadersGoneOffToTheMine)
    ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_OREBURGH_CITY_RIVAL)
  }
}

internal object OreburghCity_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          when {
            ctx.hasBadge(Badge.COAL) -> OreburghCity.CanISeeYourTrainerCase
            ctx.isFlagSet(SinnohFlags.FLAG_ROARK_RETURNED_TO_OREBURGH_GYM) ->
                OreburghCity.TheGymLeadersWaitingForYou
            else -> OreburghCity.IsThatGuyYourFriend
          })
}

/**
 * The first thing that happens in Oreburgh: the youngster by the north entrance walks the player
 * the length of the city to the gym door. Four rows of trigger, and he starts three tiles below the
 * top one, so how far north he comes is the row.
 */
internal object OreburghCity_CoordEvent_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) {
    val row = ctx.playerY
    val northward = SOUTH_ROW - row

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_DOWN),
        YOUNGSTER to
            (List(northward) { MovementStep.WALK_UP }.ifEmpty { listOf(MovementStep.FACE_UP) }),
    )
    ctx.sayNpc(YOUNGSTER, OreburghCity.IllTakeYouToTheGym)

    // South down the west side, then east along the row the gym door stands on.
    val southward = GYM_ROW_OFFSET - northward
    ctx.moveSelfAndNpcs(
        buildList {
          add(MovementStep.WALK_DOWN)
          add(MovementStep.WALK_RIGHT)
          repeat(southward) { add(MovementStep.WALK_DOWN) }
          repeat(12) { add(MovementStep.WALK_RIGHT) }
        },
        YOUNGSTER to
            buildList {
              add(MovementStep.WALK_RIGHT)
              repeat(southward) { add(MovementStep.WALK_DOWN) }
              repeat(13) { add(MovementStep.WALK_RIGHT) }
              add(MovementStep.FACE_LEFT)
            },
    )
    ctx.sayNpc(YOUNGSTER, OreburghCity.HuhTheresSomeoneThere)
    ctx.setVar(SinnohVars.VAR_OREBURGH_CITY_STATE, 1)
  }
}

/**
 * Coming back out of the gym with the Coal Badge: the rival runs the width of the city into the
 * player, says Eterna is next and that Route 207 needs a bicycle, and goes.
 */
internal object OreburghCity_CoordEvent_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_OREBURGH_CITY_RIVAL)
    ctx.showNpcAt(RIVAL, RIVAL_RUN_START_X, ctx.playerY)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_16, MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
        RIVAL to List(9) { MovementStep.FAST_LEFT },
    )
    ctx.sign(OreburghCity.BigThud)

    ctx.sayNpc(RIVAL, OreburghCity.EternaCityNextPlaceWithAGym)
    ctx.moveNpc(RIVAL, MovementStep.FACE_RIGHT)
    ctx.sayNpc(RIVAL, OreburghCity.CantGoToRoute207WithoutBicycle)
    ctx.moveNpc(RIVAL, MovementStep.FACE_LEFT)
    ctx.sayNpc(RIVAL, OreburghCity.NextStopTheEternaGymBadge)

    // He leaves along the row above or below the player's, whichever his own row lets him take.
    val southFirst = ctx.playerY <= RIVAL_LEAVE_SOUTH_ROW
    ctx.moveSelfAndNpcs(
        listOf(
            if (southFirst) MovementStep.FACE_DOWN else MovementStep.FACE_UP,
            MovementStep.FACE_LEFT,
        ),
        RIVAL to
            buildList {
              add(if (southFirst) MovementStep.FAST_DOWN else MovementStep.FAST_UP)
              repeat(4) { add(MovementStep.FAST_LEFT) }
              add(MovementStep.FACE_LEFT)
            },
    )
    ctx.removeNpc(RIVAL)
    ctx.setVar(SinnohVars.VAR_OREBURGH_CITY_STATE, 3)
  }
}

internal object OreburghCity_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.UpAheadTheresAHugeMountain)
}

internal object OreburghCity_Worker1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCity.TheseVentsExchangeAirDownBelow)
}

/** The one Super Potion in the city, handed over once. */
internal object OreburghCity_Worker2 : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_OREBURGH_CITY_SUPER_POTION)) {
      ctx.say(OreburghCity.HereTakeOneOfThese)
      if (!ctx.giveItem(Items.SUPER_POTION)) return
      ctx.setFlag(SinnohFlags.FLAG_RECEIVED_OREBURGH_CITY_SUPER_POTION)
    }
    ctx.say(OreburghCity.PutsASmileOnMyFace)
  }
}

internal object OreburghCity_Worker3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.ThisPileIsCalledASlagHeap)
}

internal object OreburghCity_Worker4 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.ChopChopAwayOnRocks)
}

internal object OreburghCity_BattleGirl1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.TMsSingleUseHMsOverAndOver)
}

internal object OreburghCity_BattleGirl2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.ThatsWhatFossilsAre)
}

internal object OreburghCity_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_ROARK_RETURNED_TO_OREBURGH_GYM))
              OreburghCity.GymLeaderIsSafetySupervisor
          else OreburghCity.GymLeaderWentOffToWork)
}

internal object OreburghCity_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.HaveYouSeenTheVents)
}

internal object OreburghCity_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.EveryonesProudOfTheMine)
}

internal object OreburghCity_Camper : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.ImTheCenterOfAttention)
}

internal object OreburghCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(OreburghCity.MapSign)
}

internal object OreburghCity_GymSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(OreburghCity.SignPokemonGym)
}

internal object OreburghCity_SignboardOreburghMiningMuseum : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(OreburghCity.SignOreburghMiningMuseum)
}

internal object OreburghCity_SignboardOreburghMine : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(OreburghCity.SignOreburghMine)
}

internal object OreburghCity_Machop1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.MachopCryMachoChopo)
}

internal object OreburghCity_Machop2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.MachopCryGwoohGogogooh)
}

internal object OreburghCity_Machop3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCity.MachopCryPigyooh)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY`, keyed `region:bank:map:id`. */
internal val OreburghCityScripts: Map<String, Script> =
    mapOf(
        "3:0:45:1" to OreburghCity_Rival,
        "3:0:45:2" to OreburghCity_Youngster,
        "3:0:45:3" to OreburghCity_CoordEvent_Youngster,
        "3:0:45:4" to OreburghCity_CoordEvent_Rival,
        "3:0:45:5" to OreburghCity_Hiker,
        "3:0:45:6" to OreburghCity_Worker1,
        "3:0:45:7" to OreburghCity_Worker2,
        "3:0:45:8" to OreburghCity_Worker3,
        "3:0:45:9" to OreburghCity_Worker4,
        "3:0:45:10" to OreburghCity_BattleGirl1,
        "3:0:45:11" to OreburghCity_SchoolKidF,
        "3:0:45:12" to OreburghCity_Guitarist,
        "3:0:45:13" to OreburghCity_PokefanF,
        "3:0:45:14" to OreburghCity_Camper,
        "3:0:45:15" to OreburghCity_MapSignpost,
        "3:0:45:16" to OreburghCity_GymSignpost,
        "3:0:45:17" to OreburghCity_SignboardOreburghMiningMuseum,
        "3:0:45:18" to OreburghCity_SignboardOreburghMine,
        "3:0:45:19" to OreburghCity_Machop1,
        "3:0:45:20" to OreburghCity_BattleGirl2,
        "3:0:45:21" to OreburghCity_Machop3,
        "3:0:45:22" to OreburghCity_Machop2,
    )

/** `LOCALID_RIVAL` and `LOCALID_YOUNGSTER`. */
private const val RIVAL = 3

private const val YOUNGSTER = 4

/** The youngster stands on this row; the trigger's four rows are the three above it and it. */
private const val SOUTH_ROW = 751

/** How far south of the trigger's south row the gym's own row is. */
private const val GYM_ROW_OFFSET = 7

/** He comes in nine tiles east of the trigger the badge-winner walks back onto. */
private const val RIVAL_RUN_START_X = 271

private const val RIVAL_LEAVE_SOUTH_ROW = 749
