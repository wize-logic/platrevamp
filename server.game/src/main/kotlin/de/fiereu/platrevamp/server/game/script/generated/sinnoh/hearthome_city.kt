package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCity
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object HearthomeCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object HearthomeCity_PokefanM2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.FoundAnEggAtDayCare)
}

internal object HearthomeCity_Hiker2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.EggsInJohtoToo)
}

internal object HearthomeCity_Hiker3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.SometimesEggsAtDayCare)
}

internal object HearthomeCity_PokefanM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.EitherTheGymOrAContest)
}

internal object HearthomeCity_PokemonBreederM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.PeopleUnburdenThemselves)
}

internal object HearthomeCity_BattleGirl1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.ICantDecideWhatAccessories)
}

internal object HearthomeCity_BattleGirl2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.UsedFireStoneToEvolve)
}

internal object HearthomeCity_Hiker1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.StrollWithPachirisu)
}

/** The cry is the client's; the line is the same one the decomp shows. */
internal object HearthomeCity_Pachirisu : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.PachirisuCryKyukyuuh)
}

/**
 * He walks the player to the Contest Hall door. After that a map-local flag keeps the offer from
 * firing again until the player leaves the map.
 */
internal object HearthomeCity_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_MAP_LOCAL_0x01)) {
      ctx.say(HearthomeCity.ItMakesMeHappy)
      return
    }
    if (!ctx.askYesNo(HearthomeCity.ShowYouToContestHall)) {
      ctx.say(HearthomeCity.IDoApologize)
      return
    }
    ctx.say(HearthomeCity.PleaseFollowMe)
    val (his, yours) =
        when (ctx.facingDirection) {
          Direction.UP -> FISHERMAN_TO_HALL to PLAYER_TO_HALL_FACING_NORTH
          Direction.DOWN -> FISHERMAN_TO_HALL to PLAYER_TO_HALL_FACING_SOUTH
          Direction.LEFT -> FISHERMAN_TO_HALL to PLAYER_TO_HALL_FACING_WEST
          else -> FISHERMAN_TO_HALL_FROM_EAST to PLAYER_TO_HALL_FACING_EAST
        }
    ctx.moveSelfAndNpcs(yours, FISHERMAN to his)
    ctx.setFlag(SinnohFlags.FLAG_MAP_LOCAL_0x01)
    ctx.say(HearthomeCity.ThisIsTheContestHall)
  }
}

internal object HearthomeCity_PokemonBreederF1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.INoticeThingsLikeStairs)
}

internal object HearthomeCity_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.HowManyPokemonAreThere)
}

internal object HearthomeCity_BabyInPram1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.Apapapu)
}

/**
 * Mr. Goods hands out Underground decorations for Wi-Fi, eight badges, contest ranks and four
 * Underground counters. None of those have a primitive, and the gift itself is an Underground PC
 * this server does not keep, so a player who has none of it hears the come-back-later line.
 */
internal object HearthomeCity_MrGoods : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(HearthomeCity.TheyCallMeMrGoods)
    ctx.say(HearthomeCity.Hmhmhmhm)
    ctx.say(HearthomeCity.TalkToMeSomeOtherTime2)
  }
}

internal object HearthomeCity_Artist : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.ThisPlaceIsBeautiful)
}

internal object HearthomeCity_PokemonBreederM2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.WhatWillMyChildBefriend)
}

internal object HearthomeCity_BabyInPram2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.PapaMama)
}

internal object HearthomeCity_BlackBelt1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.ILivedInTotalSeclusion)
}

internal object HearthomeCity_PokemonBreederF2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.IdLikeToLiveInHearthome)
}

/**
 * Keira and her Buneary run in from the east of the trigger (x=461, five tiles of z) and she
 * introduces the Contest Hall. The exclamation mark and the cry are the client's.
 */
internal object HearthomeCity_CoordEvent_BunearyAndKeira : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_HEARTHOME_CITY_KEIRA)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_HEARTHOME_CITY_BUNEARY)
    ctx.showNpcAt(BUNEARY, KEIRA_COLUMN, ctx.playerY)
    ctx.showNpcAt(KEIRA, KEIRA_COLUMN, ctx.playerY)
    ctx.moveNpc(BUNEARY, *List(9) { MovementStep.FAST_LEFT }.toTypedArray())
    ctx.moveNpc(KEIRA, *List(8) { MovementStep.FAST_LEFT }.toTypedArray())
    ctx.sayNpc(KEIRA, HearthomeCity.ThankGoodnessYoureHere)
    ctx.sayNpc(KEIRA, HearthomeCity.BackIntoThePokeBall)
    ctx.removeNpc(BUNEARY)
    ctx.sayNpc(KEIRA, HearthomeCity.ImKeira)
    ctx.moveNpc(KEIRA, *List(8) { MovementStep.WALK_RIGHT }.toTypedArray())
    ctx.removeNpc(KEIRA)
    ctx.setVar(SinnohVars.VAR_HEARTHOME_CITY_STATE, 1)
  }
}

internal object HearthomeCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.MapSign)
}

internal object HearthomeCity_GymSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.SignPokemonGym)
}

internal object HearthomeCity_SignboardPokemonContestHall : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.SignPokemonContestHall)
}

internal object HearthomeCity_SignboardPokemonFanClub : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.SignPokemonFanClub)
}

internal object HearthomeCity_ArrowSignpostWest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.SignRt208Rt212)
}

internal object HearthomeCity_ArrowSignpostEast : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.SignRt209SolaceonTown)
}

internal object HearthomeCity_SignboardAmitySquareWestGate : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.SignAmitySquareWestGate)
}

internal object HearthomeCity_SignboardAmitySquareEastGate : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.SignAmitySquareEastGate)
}

internal object HearthomeCity_SignboardPoffinHouse : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(HearthomeCity.SignPoffinHouse)
}

internal object HearthomeCity_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.ComeBackAnotherTime)
}

internal object HearthomeCity_BlackBelt2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(HearthomeCity.UsedVsSeekerALot)
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY`, keyed `region:bank:map:id`. */
internal val HearthomeCityScripts: Map<String, Script> =
    mapOf(
        "3:0:86:1" to HearthomeCity_OnTransition,
        "3:0:86:2" to HearthomeCity_PokefanM2,
        "3:0:86:3" to HearthomeCity_Hiker2,
        "3:0:86:4" to HearthomeCity_Hiker3,
        "3:0:86:5" to HearthomeCity_PokefanM1,
        "3:0:86:6" to HearthomeCity_PokemonBreederM1,
        "3:0:86:7" to HearthomeCity_BattleGirl1,
        "3:0:86:8" to HearthomeCity_BattleGirl2,
        "3:0:86:9" to HearthomeCity_Hiker1,
        "3:0:86:10" to HearthomeCity_Pachirisu,
        "3:0:86:11" to HearthomeCity_Fisherman,
        "3:0:86:12" to HearthomeCity_PokemonBreederF1,
        "3:0:86:13" to HearthomeCity_PokefanF,
        "3:0:86:14" to HearthomeCity_BabyInPram1,
        "3:0:86:15" to HearthomeCity_MrGoods,
        "3:0:86:16" to HearthomeCity_Artist,
        "3:0:86:17" to HearthomeCity_PokemonBreederM2,
        "3:0:86:18" to HearthomeCity_BabyInPram2,
        "3:0:86:19" to HearthomeCity_BlackBelt1,
        "3:0:86:20" to HearthomeCity_PokemonBreederF2,
        "3:0:86:21" to HearthomeCity_CoordEvent_BunearyAndKeira,
        "3:0:86:22" to HearthomeCity_MapSignpost,
        "3:0:86:23" to HearthomeCity_GymSignpost,
        "3:0:86:24" to HearthomeCity_SignboardPokemonContestHall,
        "3:0:86:25" to HearthomeCity_SignboardPokemonFanClub,
        "3:0:86:26" to HearthomeCity_ArrowSignpostWest,
        "3:0:86:27" to HearthomeCity_ArrowSignpostEast,
        "3:0:86:28" to HearthomeCity_SignboardAmitySquareWestGate,
        "3:0:86:29" to HearthomeCity_SignboardAmitySquareEastGate,
        "3:0:86:30" to HearthomeCity_SignboardPoffinHouse,
        "3:0:86:31" to HearthomeCity_GymGuide,
        "3:0:86:32" to HearthomeCity_BlackBelt2,
    )

/** `LOCALID_FISHERMAN`, the map's first object event. */
private const val FISHERMAN = 0

/** `LOCALID_BUNEARY` / `LOCALID_KEIRA`, the two hidden cutscene objects. */
private const val BUNEARY = 31

private const val KEIRA = 32

/** Column they are placed on, one tile east of the trigger at x=461. */
private const val KEIRA_COLUMN = 471

private val FISHERMAN_TO_HALL =
    List(20) { MovementStep.WALK_LEFT } +
        List(13) { MovementStep.WALK_UP } +
        List(12) { MovementStep.WALK_RIGHT } +
        List(4) { MovementStep.WALK_UP } +
        MovementStep.FACE_DOWN

private val FISHERMAN_TO_HALL_FROM_EAST =
    listOf(
        MovementStep.WALK_UP,
        MovementStep.WALK_LEFT,
        MovementStep.WALK_LEFT,
        MovementStep.WALK_DOWN) +
        List(18) { MovementStep.WALK_LEFT } +
        List(13) { MovementStep.WALK_UP } +
        List(12) { MovementStep.WALK_RIGHT } +
        List(4) { MovementStep.WALK_UP } +
        MovementStep.FACE_DOWN

private val PLAYER_TO_HALL_FACING_NORTH =
    listOf(MovementStep.WALK_UP) +
        List(20) { MovementStep.WALK_LEFT } +
        List(13) { MovementStep.WALK_UP } +
        List(12) { MovementStep.WALK_RIGHT } +
        List(3) { MovementStep.WALK_UP }

private val PLAYER_TO_HALL_FACING_SOUTH =
    listOf(MovementStep.WALK_DOWN) +
        List(20) { MovementStep.WALK_LEFT } +
        List(13) { MovementStep.WALK_UP } +
        List(12) { MovementStep.WALK_RIGHT } +
        List(3) { MovementStep.WALK_UP }

private val PLAYER_TO_HALL_FACING_WEST =
    listOf(MovementStep.WALK_LEFT) +
        List(20) { MovementStep.WALK_LEFT } +
        List(13) { MovementStep.WALK_UP } +
        List(12) { MovementStep.WALK_RIGHT } +
        List(3) { MovementStep.WALK_UP }

private val PLAYER_TO_HALL_FACING_EAST =
    listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_LEFT) +
        List(19) { MovementStep.WALK_LEFT } +
        List(13) { MovementStep.WALK_UP } +
        List(12) { MovementStep.WALK_RIGHT } +
        List(3) { MovementStep.WALK_UP }
