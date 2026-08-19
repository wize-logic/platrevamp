package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCity
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Looker and the counterpart are put where the story last left them. Changing the counterpart's
 * graphics to Dawn or Lucas is an object-event gfx var this server does not write, so they keep the
 * sprite the map already gave them.
 */
internal object VeilstoneCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_VEILSTONE_CITY_GRUNT_DROPPED_STORAGE_KEY)) {
      ctx.repositionNpc(LOOKER, LOOKER_AT_HQ_X, LOOKER_AT_HQ_Y)
    }
    if (ctx.getVar(SinnohVars.VAR_VEILSTONE_CITY_COUNTERPART_NEEDS_HELP_STATE) >= 2) {
      ctx.repositionNpc(COUNTERPART, COUNTERPART_AT_WAREHOUSE_X, COUNTERPART_AT_WAREHOUSE_Y)
    }
  }
}

internal object VeilstoneCity_Guitarist1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.GalacticHasHMInWarehouse)
}

internal object VeilstoneCity_Guitarist2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.AClownIsGivingAwayCoinCases)
}

internal object VeilstoneCity_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.GameCornerIsDangerous)
}

internal object VeilstoneCity_BattleGirl1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.IGotATMFromGameCorner)
}

internal object VeilstoneCity_Roughneck1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.MayleneIsVeilstonesGymLeader)
}

internal object VeilstoneCity_Roughneck2 : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_VEILSTONE_CITY_TM63)) {
      ctx.say(VeilstoneCity.VeilstoneIsTheCityOfStone)
      if (!ctx.giveItem(Items.TM63)) return
      ctx.setFlag(SinnohFlags.FLAG_RECEIVED_VEILSTONE_CITY_TM63)
    }
    ctx.say(VeilstoneCity.EmbargoMakesItemsUnusable)
  }
}

internal object VeilstoneCity_Lady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.ICameToShopAtDepartmentStore)
}

internal object VeilstoneCity_BattleGirl2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.IBoughtANewParasol)
}

internal object VeilstoneCity_CoordEvent_GruntBlockWarehouse : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GRUNT_NORTH, MovementStep.FACE_DOWN)
    ctx.moveSelf(MovementStep.FACE_UP)
    ctx.sayNpc(GRUNT_NORTH, VeilstoneCity.ThisIsGalacticsWarehouse)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_LEFT),
        GRUNT_NORTH to
            listOf(
                MovementStep.FAST_DOWN,
                MovementStep.FACE_LEFT,
                MovementStep.DELAY_8,
                MovementStep.DELAY_8,
                MovementStep.WALK_UP,
                MovementStep.FACE_LEFT,
            ),
    )
  }
}

internal object VeilstoneCity_GruntMWarehouseNorth : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.COBBLE)) VeilstoneCity.YouveBroughtYourBuddy
          else VeilstoneCity.ThisIsGalacticsWarehouse2)
}

internal object VeilstoneCity_GruntMWarehouseSouth : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.COBBLE)) VeilstoneCity.WellTakeYouOn
          else VeilstoneCity.ThisIsTheAwesomeWarehouse)
}

/**
 * He drops the Storage Key and Looker walks in. The key itself is a hide-flag object on this map;
 * Looker's walk is portable, and the dropped-key flag is what OnTransition uses to seat him at HQ.
 */
internal object VeilstoneCity_GruntMStorageKey : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(VeilstoneCity.LookAtThoseAntennae)
    ctx.say(VeilstoneCity.IKnowNothingAboutStorageKey)
    ctx.setFlag(SinnohFlags.FLAG_VEILSTONE_CITY_GRUNT_DROPPED_STORAGE_KEY)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_LOOKER)
    ctx.showNpcAt(LOOKER, LOOKER_AFTER_KEY_X, LOOKER_AFTER_KEY_Y)
    val leave =
        if (ctx.facingDirection == Direction.LEFT) {
          listOf(MovementStep.FAST_DOWN, MovementStep.FAST_DOWN) +
              List(2) { MovementStep.FAST_RIGHT } +
              List(9) { MovementStep.FAST_DOWN }
        } else {
          listOf(MovementStep.FAST_RIGHT) +
              List(2) { MovementStep.FAST_DOWN } +
              listOf(MovementStep.FAST_RIGHT) +
              List(9) { MovementStep.FAST_DOWN }
        }
    ctx.moveNpc(GRUNT_KEY, *leave.toTypedArray())
    ctx.removeNpc(GRUNT_KEY)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GRUNT_M_STORAGE_KEY)
  }
}

internal object VeilstoneCity_GruntMSoutheast : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.WeHaveHMFlyInWarehouse)
}

/**
 * Dawn or Lucas at the gym door, then Crasher Wake walks out of it. The door animation is the
 * client's. After he leaves, the counterpart is hidden so they do not stand on the doorstep
 * forever.
 */
internal object VeilstoneCity_CoordEvent_CrasherWake : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(COUNTERPART, MovementStep.DELAY_8, MovementStep.FACE_DOWN, MovementStep.DELAY_8)
    ctx.moveNpc(COUNTERPART, *counterpartWalkToPlayer(ctx.playerX).toTypedArray())
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) VeilstoneCity.LucasWillYouTakeOnTheGymLeader
        else VeilstoneCity.DawnWillYouTakeTheGymChallenge)

    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CRASHER_WAKE)
    ctx.showNpcAt(CRASHER_WAKE, CRASHER_WAKE_DOOR_X, CRASHER_WAKE_DOOR_Y)
    ctx.moveNpc(CRASHER_WAKE, MovementStep.WALK_DOWN)
    ctx.moveNpc(COUNTERPART, MovementStep.FACE_UP)
    ctx.sayNpc(CRASHER_WAKE, VeilstoneCity.CrashCrashCrasherWake)
    ctx.moveSelfAndNpcs(
        crasherWatchSelf(ctx.playerX),
        CRASHER_WAKE to crasherWalkToPlayer(ctx.playerX),
        COUNTERPART to crasherWatchCounterpart(ctx.playerX),
    )
    ctx.sayNpc(CRASHER_WAKE, VeilstoneCity.YoureChallengingTheGymLeader)
    ctx.sayNpc(CRASHER_WAKE, VeilstoneCity.ImCrasherWakeOfPastoriaGym)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        CRASHER_WAKE to List(8) { MovementStep.WALK_DOWN },
        COUNTERPART to listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
    )
    ctx.removeNpc(CRASHER_WAKE)

    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) VeilstoneCity.LucasDotDotDot else VeilstoneCity.DawnDotDotDot)
    ctx.moveSelf(MovementStep.FACE_UP)
    ctx.sayNpc(
        COUNTERPART, if (ctx.isFemale) VeilstoneCity.LucasGoodLuck else VeilstoneCity.DawnGoodLuck)
    val leaveEast = ctx.playerX >= COUNTERPART_LEAVE_EAST_COLUMN
    ctx.moveSelfAndNpcs(
        listOf(
            MovementStep.DELAY_8,
            MovementStep.DELAY_8,
            if (leaveEast) MovementStep.FACE_LEFT else MovementStep.FACE_RIGHT,
            MovementStep.FACE_DOWN,
        ),
        COUNTERPART to
            listOf(if (leaveEast) MovementStep.WALK_LEFT else MovementStep.WALK_RIGHT) +
                List(9) { MovementStep.WALK_DOWN },
    )
    ctx.removeNpc(COUNTERPART)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_COUNTERPART)
    ctx.setVar(SinnohVars.VAR_VEILSTONE_CITY_CRASHER_WAKE_STATE, 1)
  }
}

internal object VeilstoneCity_Counterpart : Script {
  override suspend fun run(ctx: ScriptContext) {
    val ask = if (ctx.isFemale) VeilstoneCity.LucasAskForHelp else VeilstoneCity.DawnAskForHelp
    val accept = if (ctx.isFemale) VeilstoneCity.LucasTeamUp else VeilstoneCity.DawnTeamUp
    val decline =
        if (ctx.isFemale) VeilstoneCity.LucasIllBeWaiting else VeilstoneCity.DawnIllBeWaiting
    if (!ctx.askYesNo(ask)) {
      ctx.say(decline)
      return
    }
    ctx.say(accept)
    // StartTagBattle is two trainerBattle calls, the same landing as Jubilife and Spear Pillar.
    if (ctx.trainerBattle(GRUNT_TRAINER_1) != BattleResult.VICTORY) return
    if (ctx.trainerBattle(GRUNT_TRAINER_2) != BattleResult.VICTORY) return
    ctx.say(VeilstoneCity.AwwThatStinks)
    ctx.say(VeilstoneCity.TakeYourPokedex)
    ctx.say(VeilstoneCity.WeWillRunLikeGrunts)
    ctx.removeNpc(GRUNT_NORTH)
    ctx.removeNpc(GRUNT_SOUTH)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_GALACTIC_GRUNTS)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_COUNTERPART)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_LOOKER)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_CITY_GALACTIC_WAREHOUSE_LOOKER)
    ctx.setVar(SinnohVars.VAR_VEILSTONE_CITY_GALACTIC_WAREHOUSE_STATE, 1)
    ctx.warp(
        Region.SINNOH.wireValue.toInt(),
        WAREHOUSE_BANK,
        WAREHOUSE_MAP,
        WAREHOUSE_ENTRY_X,
        WAREHOUSE_ENTRY_Y,
        Direction.UP,
    )
  }
}

internal object VeilstoneCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.MapSign)
}

internal object VeilstoneCity_GymSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.SignPokemonGym)
}

internal object VeilstoneCity_SignboardGalacticWarehouse : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.SignGalacticWarehouse)
}

internal object VeilstoneCity_SignboardGalacticBuilding : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneCity.SignGalacticVeilstoneBuilding)
}

internal object VeilstoneCity_SignboardDepartmentStore : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(VeilstoneCity.SignVeilstoneDepartmentStore)
}

internal object VeilstoneCity_SignboardGameCorner : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.SignVeilstoneGameCorner)
}

internal object VeilstoneCity_SignboardPrizeExchange : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.SignPrizeExchange)
}

internal object VeilstoneCity_SignboardLakeValor : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.SignLakeValor)
}

/**
 * Form-changing Deoxys is a species check and a form write this server does not have. A player who
 * has none of it hears the meteorite-from-the-stars line.
 */
internal object VeilstoneCity_DeoxysMeteoriteSpeed : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.MeteoriteFromTheStars)
}

internal object VeilstoneCity_DeoxysMeteoriteDefense : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.MeteoriteFromTheStars)
}

internal object VeilstoneCity_DeoxysMeteoriteAttack : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.MeteoriteFromTheStars)
}

internal object VeilstoneCity_DeoxysMeteoriteNormal : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(VeilstoneCity.MeteoriteFromTheStars)
}

/** After Maylene they run to the warehouse and wait there. */
internal object VeilstoneCity_OnFrame_CounterpartNeedsHelp : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(
        COUNTERPART,
        MovementStep.FACE_UP,
        MovementStep.WALK_RIGHT,
        MovementStep.WALK_RIGHT,
        MovementStep.WALK_UP,
    )
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) VeilstoneCity.LucasListenINeedYourHelp
        else VeilstoneCity.DawnPleaseCanYouHelpMe)
    ctx.moveNpc(COUNTERPART, *List(9) { MovementStep.WALK_DOWN }.toTypedArray())
    ctx.removeNpc(COUNTERPART)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_COUNTERPART)
    ctx.showNpcAt(COUNTERPART, COUNTERPART_AT_WAREHOUSE_X, COUNTERPART_AT_WAREHOUSE_Y)
    ctx.setVar(SinnohVars.VAR_VEILSTONE_CITY_COUNTERPART_NEEDS_HELP_STATE, 2)
  }
}

/**
 * Looker's hideout briefing. The yes/no that would register
 * `FLAG_AGREED_WITH_LOOKER_TO_ENTER_HIDEOUT` is the same scene the decomp runs; the hideout itself
 * is later.
 */
internal object VeilstoneCity_Looker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.Player)
}

internal object VeilstoneCity_Guitarist3 : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.askYesNo(VeilstoneCity.FrenchDoYouLikePokemon)) ctx.say(VeilstoneCity.FrenchMeToo)
    else ctx.say(VeilstoneCity.FrenchHardToBelieve)
  }
}

internal object VeilstoneCity_BattleGirl3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VeilstoneCity.AManSpokeInForeignLanguage)
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY`, keyed `region:bank:map:id`. */
internal val VeilstoneCityScripts: Map<String, Script> =
    mapOf(
        "3:0:132:1" to VeilstoneCity_OnTransition,
        "3:0:132:2" to VeilstoneCity_Guitarist1,
        "3:0:132:3" to VeilstoneCity_Guitarist2,
        "3:0:132:4" to VeilstoneCity_PokefanM,
        "3:0:132:5" to VeilstoneCity_BattleGirl1,
        "3:0:132:6" to VeilstoneCity_Roughneck1,
        "3:0:132:7" to VeilstoneCity_Roughneck2,
        "3:0:132:8" to VeilstoneCity_Lady,
        "3:0:132:9" to VeilstoneCity_BattleGirl2,
        "3:0:132:10" to VeilstoneCity_CoordEvent_GruntBlockWarehouse,
        "3:0:132:11" to VeilstoneCity_GruntMWarehouseNorth,
        "3:0:132:12" to VeilstoneCity_GruntMWarehouseSouth,
        "3:0:132:13" to VeilstoneCity_GruntMStorageKey,
        "3:0:132:14" to VeilstoneCity_GruntMSoutheast,
        "3:0:132:15" to VeilstoneCity_CoordEvent_CrasherWake,
        "3:0:132:16" to VeilstoneCity_Counterpart,
        "3:0:132:17" to VeilstoneCity_MapSignpost,
        "3:0:132:18" to VeilstoneCity_GymSignpost,
        "3:0:132:19" to VeilstoneCity_SignboardGalacticWarehouse,
        "3:0:132:20" to VeilstoneCity_SignboardGalacticBuilding,
        "3:0:132:21" to VeilstoneCity_SignboardDepartmentStore,
        "3:0:132:22" to VeilstoneCity_SignboardGameCorner,
        "3:0:132:23" to VeilstoneCity_SignboardPrizeExchange,
        "3:0:132:24" to VeilstoneCity_SignboardLakeValor,
        "3:0:132:25" to VeilstoneCity_DeoxysMeteoriteSpeed,
        "3:0:132:26" to VeilstoneCity_DeoxysMeteoriteDefense,
        "3:0:132:27" to VeilstoneCity_DeoxysMeteoriteAttack,
        "3:0:132:28" to VeilstoneCity_DeoxysMeteoriteNormal,
        "3:0:132:29" to VeilstoneCity_OnFrame_CounterpartNeedsHelp,
        "3:0:132:30" to VeilstoneCity_Looker,
        "3:0:132:31" to VeilstoneCity_Guitarist3,
        "3:0:132:32" to VeilstoneCity_BattleGirl3,
    )

private const val COUNTERPART = 6
private const val GRUNT_NORTH = 7
private const val GRUNT_SOUTH = 20
private const val GRUNT_KEY = 23
private const val CRASHER_WAKE = 25
private const val LOOKER = 26

private const val CRASHER_WAKE_DOOR_X = 684
private const val CRASHER_WAKE_DOOR_Y = 611
private const val COUNTERPART_AT_WAREHOUSE_X = 696
private const val COUNTERPART_AT_WAREHOUSE_Y = 596
private const val LOOKER_AT_HQ_X = 717
private const val LOOKER_AT_HQ_Y = 593
private const val LOOKER_AFTER_KEY_X = 723
private const val LOOKER_AFTER_KEY_Y = 601
private const val COUNTERPART_LEAVE_EAST_COLUMN = 683

private const val WAREHOUSE_BANK = 0
private const val WAREHOUSE_MAP = 143
private const val WAREHOUSE_ENTRY_X = 8
private const val WAREHOUSE_ENTRY_Y = 11

/** `TRAINER_GALACTIC_GRUNT_VEILSTONE_CITY_1` / `_2`. */
private const val GRUNT_TRAINER_1 = 848
private const val GRUNT_TRAINER_2 = 849

private fun counterpartWalkToPlayer(x: Int): List<MovementStep> =
    when (x) {
      681 -> listOf(MovementStep.WALK_LEFT, MovementStep.WALK_DOWN)
      682 -> listOf(MovementStep.WALK_DOWN)
      683 -> listOf(MovementStep.WALK_RIGHT, MovementStep.WALK_DOWN)
      else -> listOf(MovementStep.WALK_RIGHT, MovementStep.WALK_RIGHT, MovementStep.WALK_DOWN)
    }

private fun crasherWalkToPlayer(x: Int): List<MovementStep> =
    when (x) {
      681 -> List(4) { MovementStep.WALK_DOWN } + List(2) { MovementStep.WALK_LEFT }
      682 -> List(4) { MovementStep.WALK_DOWN } + MovementStep.WALK_LEFT
      683 -> List(4) { MovementStep.WALK_DOWN } + MovementStep.FACE_LEFT
      else ->
          listOf(MovementStep.WALK_DOWN, MovementStep.WALK_LEFT) +
              List(3) { MovementStep.WALK_DOWN } +
              MovementStep.FACE_RIGHT
    }

private fun crasherWatchCounterpart(x: Int): List<MovementStep> =
    when (x) {
      681 -> List(4) { MovementStep.DELAY_8 } + MovementStep.FACE_RIGHT
      682 -> List(3) { MovementStep.DELAY_8 } + MovementStep.FACE_RIGHT
      683 -> List(2) { MovementStep.DELAY_8 } + MovementStep.FACE_RIGHT
      else -> List(4) { MovementStep.DELAY_8 } + MovementStep.FACE_LEFT
    }

private fun crasherWatchSelf(x: Int): List<MovementStep> =
    List(if (x == 682) 3 else if (x == 683) 2 else 4) { MovementStep.DELAY_8 } +
        if (x >= 684) MovementStep.FACE_LEFT else MovementStep.FACE_RIGHT
