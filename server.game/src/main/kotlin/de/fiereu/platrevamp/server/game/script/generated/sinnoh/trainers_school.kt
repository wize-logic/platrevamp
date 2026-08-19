package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.MenuEntries
import de.fiereu.platrevamp.dialog.generated.sinnoh.TrainersSchool
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The parcel the player's mother sent after them, and the errand that unlocks half of Jubilife: the
 * rival takes it, leaves the Town Map behind, and his going is what starts the Poketch campaign and
 * puts the clowns and the company president on the street.
 */
internal object TrainersSchool_Rival : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(TrainersSchool.GotSomethingForMe)
    ctx.say(TrainersSchool.PlayerDeliveredTheParcel)
    ctx.takeItem(Items.PARCEL)
    ctx.say(TrainersSchool.TakeTownMap)
    ctx.giveItem(Items.TOWN_MAP)
    ctx.say(TrainersSchool.OreburghCityNext)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        RIVAL to
            buildList {
              repeat(4) { add(MovementStep.FAST_DOWN) }
              add(MovementStep.FAST_RIGHT)
              repeat(4) { add(MovementStep.FAST_DOWN) }
              add(MovementStep.FACE_DOWN)
            },
    )
    ctx.removeNpc(RIVAL)

    ctx.setVar(SinnohVars.VAR_POKETCH_CAMPAIGN_STATE, 1)
    ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_TRAINERS_SCHOOL_RIVAL)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_CITY_POKETCH_CO_PRESIDENT)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_CITY_CLOWNS_1_AND_2)
  }
}

internal object TrainersSchool_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(TrainersSchool.DevelopAtOwnPace)
}

internal object TrainersSchool_Youngster1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(TrainersSchool.LearnedAboutPokemonTypes)
}

internal object TrainersSchool_Youngster2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(TrainersSchool.WroteAnEssay)
}

internal object TrainersSchool_Lass : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(TrainersSchool.PokemonUseItems)
}

/** `End` and nothing else, on a slot the object table points at. */
internal object TrainersSchool_Dummy3 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object TrainersSchool_Dummy7 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object TrainersSchool_Dummy8 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * The first pair of trainers in the game, who ask before they fight. Beating both of them is what
 * earns the Potion, so each one checks the other's flag when it wins.
 *
 * The decomp branches each battle three ways on the player's starter and then starts the same
 * trainer in all three, which is a table that was never filled in; one call is the same fight.
 */
internal object TrainersSchool_SchoolKidHarrison : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_TRAINERS_SCHOOL_POTION)) {
      ctx.say(TrainersSchool.PotionRestoresHP)
      return
    }
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_TRAINERS_SCHOOL_SCHOOL_KID_HARRISON)) {
      if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_TRAINERS_SCHOOL_SCHOOL_KID_CHRISTINE)) {
        givePotion(ctx)
      } else {
        ctx.say(TrainersSchool.HardToWin)
      }
      return
    }

    if (!ctx.askYesNo(TrainersSchool.CanWeBattleYou)) {
      ctx.say(TrainersSchool.ButBattlingIsTheBest)
      return
    }
    ctx.say(TrainersSchool.GoMyPokemonGo)
    if (ctx.trainerBattle(HARRISON) != BattleResult.VICTORY) return

    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINERS_SCHOOL_SCHOOL_KID_HARRISON)
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_TRAINERS_SCHOOL_SCHOOL_KID_CHRISTINE)) {
      givePotion(ctx)
    } else {
      ctx.say(TrainersSchool.HardToWin)
    }
  }
}

private suspend fun givePotion(ctx: ScriptContext) {
  ctx.say(TrainersSchool.UseThisPotion)
  if (!ctx.giveItem(Items.POTION)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_TRAINERS_SCHOOL_POTION)
  ctx.say(TrainersSchool.PotionRestoresHP)
}

internal object TrainersSchool_SchoolKidChristine : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_TRAINERS_SCHOOL_SCHOOL_KID_CHRISTINE)) {
      ctx.say(TrainersSchool.CouldHaveDoneBetter)
      return
    }
    if (!ctx.askYesNo(TrainersSchool.MayWeBattle)) {
      ctx.say(TrainersSchool.DontBeShy)
      return
    }
    ctx.say(TrainersSchool.TryThingsILearned)
    if (ctx.trainerBattle(CHRISTINE) != BattleResult.VICTORY) return

    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINERS_SCHOOL_SCHOOL_KID_CHRISTINE)
    ctx.say(
        when {
          !ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_TRAINERS_SCHOOL_SCHOOL_KID_HARRISON) ->
              TrainersSchool.CouldHaveDoneBetter
          ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_TRAINERS_SCHOOL_POTION) ->
              TrainersSchool.CouldHaveDoneBetter
          else -> TrainersSchool.TalkToMyFriend
        })
  }
}

/**
 * The status blackboard. The five statuses plus Exit are a list; picking one reads that page and
 * comes back to the board, the way the decomp's own loop does.
 */
internal object TrainersSchool_Blackboard : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sign(TrainersSchool.BlackboardListsStatusChanges)
    while (true) {
      when (
          ctx.askList(
              TrainersSchool.ReadAboutWhichStatus,
              MenuEntries.Status_Poisoned,
              MenuEntries.Status_Paralyzed,
              MenuEntries.Status_Asleep,
              MenuEntries.Status_Burned,
              MenuEntries.Status_Frozen,
              MenuEntries.Exit,
          )) {
        0 -> ctx.sign(TrainersSchool.StatusPoisoned)
        1 -> ctx.sign(TrainersSchool.StatusParalyzed)
        2 -> ctx.sign(TrainersSchool.StatusAsleep)
        3 -> ctx.sign(TrainersSchool.StatusBurned)
        4 -> ctx.sign(TrainersSchool.StatusFrozen)
        else -> return
      }
    }
  }
}

internal object TrainersSchool_Book : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(TrainersSchool.NotebookFilledWithWriting)
}

/** Script ids on `MAP_HEADER_TRAINERS_SCHOOL`, keyed `region:bank:map:id`. */
internal val TrainersSchoolScripts: Map<String, Script> =
    mapOf(
        "3:0:29:1" to TrainersSchool_Rival,
        "3:0:29:2" to TrainersSchool_AceTrainerF,
        "3:0:29:3" to TrainersSchool_Dummy3,
        "3:0:29:4" to TrainersSchool_Youngster1,
        "3:0:29:5" to TrainersSchool_Youngster2,
        "3:0:29:6" to TrainersSchool_Lass,
        "3:0:29:7" to TrainersSchool_Dummy7,
        "3:0:29:8" to TrainersSchool_Dummy8,
        "3:0:29:9" to TrainersSchool_SchoolKidHarrison,
        "3:0:29:10" to TrainersSchool_SchoolKidChristine,
        "3:0:29:11" to TrainersSchool_Blackboard,
        "3:0:29:12" to TrainersSchool_Book,
    )

/** `LOCALID_RIVAL`, the map's second object event. */
private const val RIVAL = 1

/** `TRAINER_SCHOOL_KID_HARRISON` and `TRAINER_SCHOOL_KID_CHRISTINE`. */
private const val HARRISON = 342

private const val CHRISTINE = 345
