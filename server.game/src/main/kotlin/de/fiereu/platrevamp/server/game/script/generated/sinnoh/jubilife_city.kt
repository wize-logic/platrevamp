package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCity
import de.fiereu.platrevamp.dialog.generated.sinnoh.MenuEntries
import de.fiereu.platrevamp.items.ItemDef
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.PoketchApp
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Two placements, both of which the arrival scenes then walk away from: the Looker waits north of
 * the road on a first arrival, and the counterpart stands by Rowan once the Coal Badge is earned.
 * The rest of the body picks the counterpart's sprite, which this server does not model.
 */
internal object JubilifeCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    when {
      ctx.getVar(SinnohVars.VAR_JUBILIFE_CITY_STATE) == 0 ->
          ctx.repositionNpc(LOOKER, LOOKER_WAIT_X, LOOKER_WAIT_Y)
      ctx.getVar(SinnohVars.VAR_JUBILIFE_CITY_STATE) >= 3 ->
          ctx.repositionNpc(COUNTERPART, 176, 739)
    }
  }
}

/**
 * Walking into Jubilife for the first time: the counterpart catches the player up, marches them
 * north past a man in a trench coat who is very obviously watching them, and the man turns out to
 * be the International Police and hands over the Vs. Recorder before leaving.
 *
 * The trigger is three columns wide and the decomp writes the whole scene out once per column; the
 * column is read here instead. The Vs. Recorder is given because the bag is real; the recorder
 * itself records nothing yet.
 */
internal object JubilifeCity_CoordEvent_FirstArrival : Script {
  override suspend fun run(ctx: ScriptContext) {
    val column = ctx.playerX

    ctx.clearFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_CITY_COUNTERPART)
    ctx.showNpcAt(COUNTERPART, column, COUNTERPART_START_Y)
    ctx.moveNpc(
        COUNTERPART, *(List(4) { MovementStep.WALK_DOWN } + MovementStep.DELAY_16).toTypedArray())
    ctx.moveNpc(COUNTERPART, *List(3) { MovementStep.WALK_DOWN }.toTypedArray())

    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) JubilifeCity.LucasHowManyPokemon
        else JubilifeCity.DawnAreYouCatchingPokemon)
    ctx.sayNpc(
        COUNTERPART,
        when {
          ctx.isFemale && ctx.partyCount() >= FULL_ENOUGH_PARTY ->
              JubilifeCity.LucasYouAlreadyHaveXPokemon
          ctx.isFemale -> JubilifeCity.LucasYouShouldCatchMore
          ctx.partyCount() >= FULL_ENOUGH_PARTY -> JubilifeCity.DawnWowAlreadyGotXPokemon
          else -> JubilifeCity.DawnSaferIfYouCatchMore
        })
    ctx.sayNpc(
        COUNTERPART, if (ctx.isFemale) JubilifeCity.LucasFollowMe else JubilifeCity.DawnFollowMe)

    // Up the length of the city to the tile the Looker is pacing beside.
    val toMiddle = MIDDLE_COLUMN - column
    ctx.moveSelfAndNpcs(
        buildList {
          add(MovementStep.WALK_UP)
          addAll(sideways(toMiddle))
          repeat(17) { add(MovementStep.WALK_UP) }
        },
        COUNTERPART to
            buildList {
              addAll(sideways(toMiddle))
              repeat(18) { add(MovementStep.WALK_UP) }
            },
    )
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) JubilifeCity.LucasWhatsHeDoing else JubilifeCity.DawnWhatIsHeDoing)

    lookerPacesAndIsCaught(ctx)

    ctx.sayNpc(COUNTERPART, if (ctx.isFemale) JubilifeCity.LucasUhExcuse else JubilifeCity.DawnUm)
    ctx.moveNpc(LOOKER, MovementStep.FACE_DOWN)
    ctx.say(JubilifeCity.WHAAAT)
    ctx.say(JubilifeCity.HowDidYouUnmaskMe)
    ctx.moveNpc(COUNTERPART, MovementStep.FACE_UP)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) JubilifeCity.LucasJustMakingSmallTalk
        else JubilifeCity.DawnJustMakingConversation)

    ctx.say(JubilifeCity.IKnowBetter)
    ctx.say(
        if (ctx.askYesNo(JubilifeCity.IsSayingFamiliarToYou)) JubilifeCity.TakingFromOthersIsWrong
        else JubilifeCity.YouClaimToNotKnowIt)

    ctx.say(JubilifeCity.PerhapsYouCanUseThis)
    ctx.giveItem(Items.VS_RECORDER)
    ctx.say(JubilifeCity.DeviceForRecordingAMatch)
    ctx.moveNpc(LOOKER, MovementStep.FACE_LEFT, MovementStep.FACE_RIGHT, MovementStep.FACE_DOWN)
    ctx.say(JubilifeCity.InformMeOfAnyHappenings)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT, MovementStep.FACE_UP),
        COUNTERPART to listOf(MovementStep.FACE_RIGHT, MovementStep.DELAY_8, MovementStep.FACE_UP),
        LOOKER to
            buildList {
              repeat(3) { add(MovementStep.FAST_RIGHT) }
              add(MovementStep.FACE_LEFT)
              repeat(8) { add(MovementStep.FAST_UP) }
            },
    )
    // `SetPosition` puts him back on the corner he stands on for the rest of the game.
    ctx.repositionNpc(LOOKER, LOOKER_CORNER_X, LOOKER_CORNER_Y)

    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) JubilifeCity.LucasInternationPoliceSoundsHard
        else JubilifeCity.DawnInternationPoliceMustBeHard)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT),
        COUNTERPART to
            listOf(MovementStep.WALK_DOWN, MovementStep.WALK_LEFT, MovementStep.WALK_LEFT),
    )
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) JubilifeCity.LucasThisIsTheTrainersSchool
        else JubilifeCity.DawnHereIsTheTrainersSchool)
    ctx.moveNpc(COUNTERPART, MovementStep.WALK_UP, MovementStep.WALK_RIGHT, MovementStep.WALK_RIGHT)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) JubilifeCity.LucasRivalWentInEarier
        else JubilifeCity.DawnRivalWentInEarlier)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        COUNTERPART to List(9) { MovementStep.WALK_DOWN },
    )
    ctx.removeNpc(COUNTERPART)
    ctx.setVar(SinnohVars.VAR_JUBILIFE_CITY_STATE, 1)
  }
}

/** He paces the pavement, they walk up behind him, and he does not hear them coming. */
private suspend fun lookerPacesAndIsCaught(ctx: ScriptContext) {
  ctx.moveNpc(
      LOOKER,
      MovementStep.WALK_IN_PLACE_FAST_LEFT,
      MovementStep.DELAY_16,
      MovementStep.FACE_DOWN,
      MovementStep.DELAY_8,
      MovementStep.FAST_LEFT,
      MovementStep.FAST_LEFT,
      MovementStep.FAST_LEFT,
      MovementStep.FAST_LEFT,
      MovementStep.FAST_LEFT,
      MovementStep.FAST_LEFT,
      MovementStep.WALK_IN_PLACE_FAST_RIGHT,
      MovementStep.DELAY_8,
      MovementStep.FACE_UP,
      MovementStep.DELAY_8,
  )
  ctx.moveSelfAndNpcs(
      listOf(
          MovementStep.WALK_UP,
          MovementStep.WALK_UP,
          MovementStep.WALK_RIGHT,
          MovementStep.WALK_UP),
      COUNTERPART to listOf(MovementStep.WALK_UP, MovementStep.WALK_UP),
      LOOKER to List(3) { MovementStep.FAST_RIGHT },
  )
}

/**
 * The road east to Route 203, and the reason a new trainer cannot simply walk out of Jubilife: the
 * Looker steps into the gap and walks the player back off it, with a different excuse at each stage
 * of what they have not done yet.
 */
internal object JubilifeCity_CoordEvent_LookerBlockRoute203 : Script {
  override suspend fun run(ctx: ScriptContext) {
    val row = ctx.playerY
    val southward = row - LOOKER_CORNER_Y

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_16, MovementStep.DELAY_16, MovementStep.FACE_LEFT),
        LOOKER to
            buildList {
              add(MovementStep.FACE_DOWN)
              add(MovementStep.DELAY_16)
              repeat(southward) { add(MovementStep.WALK_DOWN) }
              add(MovementStep.WALK_RIGHT)
            },
    )
    ctx.say(lookerExcuse(ctx))
    ctx.moveSelfAndNpcs(listOf(MovementStep.WALK_LEFT), LOOKER to listOf(MovementStep.WALK_LEFT))
    ctx.moveNpc(
        LOOKER, *(List(southward) { MovementStep.WALK_UP } + MovementStep.FACE_DOWN).toTypedArray())
  }
}

/** The same ladder the A-press on him reads, in the same order. */
private fun lookerExcuse(ctx: ScriptContext) =
    when {
      !ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_TRAINERS_SCHOOL_RIVAL) ->
          JubilifeCity.HelloHaveYouVisitedTrainersSchool
      !ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_POKETCH) ->
          JubilifeCity.TellMeHaveYouNotObtainedAPoketch
      else -> JubilifeCity.HaveYouNotObtainedAGymBadge
    }

internal object JubilifeCity_Looker : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(
        when {
          ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_POKETCH) ->
              JubilifeCity.HaveYouNotObtainedAGymBadge
          !ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_TRAINERS_SCHOOL_RIVAL) ->
              JubilifeCity.ItIsYouHaveYouVisitedTrainersSchool
          else -> JubilifeCity.ItIsYouHaveYouNotObtainedAPoketch
        })
    ctx.moveNpc(LOOKER, MovementStep.FACE_DOWN)
  }
}

/**
 * The Looker's last scene on this map: he is waiting on the Route 203 corner once the Coal Badge is
 * won, asks whether the player has a Pal Pad, and takes his investigation somewhere else either
 * way.
 */
internal object JubilifeCity_CoordEvent_LookerPalPad : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_CITY_LOOKER)
    ctx.showNpcAt(LOOKER, PAL_PAD_LOOKER_X, ctx.playerY)
    ctx.moveNpc(LOOKER, MovementStep.WALK_RIGHT, MovementStep.WALK_RIGHT)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_16, MovementStep.FACE_LEFT),
        LOOKER to List(6) { MovementStep.FAST_RIGHT },
    )

    ctx.say(
        if (ctx.hasItem(Items.PAL_PAD)) JubilifeCity.YouObtainedPalPad
        else JubilifeCity.HaveYouNotObtainedAPalPad)
    ctx.moveNpc(LOOKER, MovementStep.FACE_LEFT, MovementStep.DELAY_16, MovementStep.FACE_RIGHT)
    ctx.say(JubilifeCity.TakeInvestigationElsewhere)

    ctx.moveNpc(LOOKER, *List(9) { MovementStep.WALK_LEFT }.toTypedArray())
    ctx.removeNpc(LOOKER)
    ctx.setVar(SinnohVars.VAR_JUBILIFE_LOOKER_PAL_PAD_STATE, 2)
  }
}

/**
 * Team Galactic's first appearance, on the road north out of Jubilife once the Coal Badge is won:
 * two grunts are shouting at Rowan about his research and the counterpart pulls the player into the
 * fight.
 *
 * **The fight is two battles here, not one.** The decomp's `StartTagBattle` puts the counterpart
 * beside the player against both grunts at once. Both grunts are fought one after the other with
 * nobody helping: the words either side are the decomp's and the state it writes is unchanged.
 */
internal object JubilifeCity_CoordEvent_TeamGalactic : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GRUNT_2, MovementStep.FACE_RIGHT)
    ctx.say(JubilifeCity.HandOverResearchFindings)

    val toRowanColumn = MIDDLE_COLUMN - ctx.playerX
    ctx.moveSelfAndNpcs(
        buildList {
          add(MovementStep.DELAY_16)
          add(MovementStep.WALK_UP)
          addAll(sideways(toRowanColumn))
          add(MovementStep.WALK_UP)
        },
        PROF_ROWAN to listOf(MovementStep.FACE_DOWN),
    )

    ctx.sayNpc(PROF_ROWAN, JubilifeCity.ThatsOreburghsGymBadge)
    ctx.moveNpc(GRUNT_2, MovementStep.FACE_RIGHT)
    ctx.say(JubilifeCity.MustYouBeSoDifficult)
    ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_LEFT)
    ctx.sayNpc(PROF_ROWAN, JubilifeCity.WhyMustYouBeSuchANuisance)
    ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_DOWN)
    ctx.sayNpc(PROF_ROWAN, JubilifeCity.YouCallYourselvesAdults)
    ctx.moveNpcs(
        GRUNT_1 to listOf(MovementStep.WALK_IN_PLACE_FAST_RIGHT),
        GRUNT_2 to listOf(MovementStep.WALK_IN_PLACE_FAST_RIGHT),
    )
    ctx.say(JubilifeCity.RegretInsultingTeamGalactic)
    ctx.say(JubilifeCity.GiveThugsALessonInCivility)
    ctx.moveNpc(COUNTERPART, MovementStep.FACE_DOWN)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) JubilifeCity.LucasPlayerJoinMeAndBattleTheseGuys
        else JubilifeCity.DawnPlayerLetsBattleTogether)

    ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_LEFT)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_LEFT, MovementStep.FACE_UP),
        COUNTERPART to listOf(MovementStep.WALK_LEFT),
    )
    if (ctx.trainerBattle(GALACTIC_GRUNT_1) != BattleResult.VICTORY) return
    if (ctx.trainerBattle(GALACTIC_GRUNT_2) != BattleResult.VICTORY) return

    ctx.moveNpc(GRUNT_2, MovementStep.FACE_RIGHT)
    ctx.say(JubilifeCity.WeWillRetreatForNow)
    ctx.moveNpcs(
        GRUNT_1 to List(9) { MovementStep.FAST_UP },
        GRUNT_2 to List(10) { MovementStep.FAST_UP },
    )
    ctx.removeNpc(GRUNT_1)
    ctx.removeNpc(GRUNT_2)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_GALACTIC_GRUNTS)

    ctx.moveNpcs(
        PROF_ROWAN to listOf(MovementStep.FACE_DOWN),
        COUNTERPART to listOf(MovementStep.WALK_LEFT, MovementStep.WALK_DOWN),
    )
    ctx.sayNpc(PROF_ROWAN, JubilifeCity.CalledThemselvesTeamGalactic)
    ctx.moveNpc(COUNTERPART, MovementStep.FACE_DOWN)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) JubilifeCity.LucasProfessorStudiesEvolutionOfPokemon
        else JubilifeCity.DawnProfessorStudiesEvolutionOfPokemon)
    ctx.sayNpc(PROF_ROWAN, JubilifeCity.CollectAllGymBadges)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT, MovementStep.FACE_DOWN),
        COUNTERPART to listOf(MovementStep.WALK_RIGHT) + List(9) { MovementStep.WALK_DOWN },
        PROF_ROWAN to List(9) { MovementStep.WALK_DOWN },
    )
    ctx.removeNpc(COUNTERPART)
    ctx.removeNpc(PROF_ROWAN)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_LAB_PROF_ROWAN)
    ctx.setVar(SinnohVars.VAR_JUBILIFE_CITY_STATE, 4)
    ctx.setVar(SinnohVars.VAR_JUBILIFE_LOOKER_PAL_PAD_STATE, 2)
    ctx.setVar(SinnohVars.VAR_OREBURGH_CITY_STATE, 3)

    collectorHandsOverTheFashionCase(ctx)
  }
}

/**
 * The Fashion Case, which arrives the moment the grunts leave. The accessories that come with it
 * are ten rolls on two random tables and two contest backdrops — none of which this server keeps,
 * so the case is given and the rolls are not.
 */
private suspend fun collectorHandsOverTheFashionCase(ctx: ScriptContext) {
  ctx.removeNpc(CLOWN_1)
  ctx.removeNpc(CLOWN_2)
  ctx.removeNpc(CLOWN_3)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_CITY_COLLECTOR)
  ctx.showNpcAt(COLLECTOR, 174, 750)
  ctx.moveNpc(COLLECTOR, *List(8) { MovementStep.WALK_UP }.toTypedArray())
  ctx.sayNpc(COLLECTOR, JubilifeCity.OhThatWasVeryGood)
  ctx.giveItem(Items.FASHION_CASE)
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_FASHION_CASE)
  ctx.sayNpc(COLLECTOR, JubilifeCity.DressUpYourPokemon)
  ctx.moveNpc(COLLECTOR, *List(8) { MovementStep.WALK_DOWN }.toTypedArray())
  ctx.removeNpc(COLLECTOR)
}

/**
 * The Poketch campaign, which starts itself the moment the player walks past the company's door.
 * Five columns of trigger, and the president comes down from his doorway to whichever one.
 */
internal object JubilifeCity_CoordEvent_PoketchCampaign : Script {
  override suspend fun run(ctx: ScriptContext) {
    val toPlayerColumn = ctx.playerX - PRESIDENT_X
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP),
        PRESIDENT to listOf(MovementStep.FACE_DOWN),
    )
    ctx.moveNpc(
        PRESIDENT,
        *buildList {
              repeat(2) { add(MovementStep.WALK_DOWN) }
              addAll(sideways(toPlayerColumn))
              repeat(2) { add(MovementStep.WALK_DOWN) }
            }
            .toTypedArray())
    ctx.say(JubilifeCity.YouHaveNoPoketch)
    ctx.setVar(SinnohVars.VAR_POKETCH_CAMPAIGN_STATE, 2)
    ctx.say(JubilifeCity.FindThreeClowns)
  }
}

/** Three coupons for a Pokemon Watch, and the Looker stops standing in the road once it is on. */
internal object JubilifeCity_PoketchCoPresident : Script {
  override suspend fun run(ctx: ScriptContext) {
    val coupons =
        listOf(
                SinnohFlags.FLAG_RECEIVED_COUPON_1,
                SinnohFlags.FLAG_RECEIVED_COUPON_2,
                SinnohFlags.FLAG_RECEIVED_COUPON_3,
            )
            .count(ctx::isFlagSet)
    if (coupons < COUPONS_FOR_A_POKETCH) {
      ctx.say(JubilifeCity.CollectCouponFromEachClown)
      return
    }

    ctx.say(JubilifeCity.PokemonWatchInReturnForCoupons)
    ctx.takeItem(Items.COUPON_1)
    ctx.takeItem(Items.COUPON_2)
    ctx.takeItem(Items.COUPON_3)
    ctx.setVar(SinnohVars.VAR_JUBILIFE_CITY_STATE, 2)
    ctx.registerPoketchApp(PoketchApp.DIGITALWATCH)
    ctx.registerPoketchApp(PoketchApp.CALCULATOR)
    ctx.registerPoketchApp(PoketchApp.PEDOMETER)
    ctx.registerPoketchApp(PoketchApp.PARTYSTATUS)
    ctx.say(JubilifeCity.PlayerReceivedAPoketch)
    ctx.say(JubilifeCity.AddAppsToPoketch)

    ctx.moveNpc(PRESIDENT, *List(9) { MovementStep.WALK_UP }.toTypedArray())
    ctx.removeNpc(PRESIDENT)
    ctx.setFlag(SinnohFlags.FLAG_RECEIVED_POKETCH)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKETCH_CO_1F_POKETCH_CO_PRESIDENT)
    ctx.removeNpc(LOOKER)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_CITY_LOOKER)
  }
}

/** Each clown asks one question everybody already knows the answer to, and pays for a right one. */
private suspend fun clownQuiz(
    ctx: ScriptContext,
    flag: String,
    coupon: ItemDef,
    question: JubilifeCity,
    correct: JubilifeCity,
    explanation: JubilifeCity,
    handover: JubilifeCity,
    wrong: JubilifeCity,
    afterwards: JubilifeCity,
) {
  if (ctx.isFlagSet(flag)) {
    ctx.say(afterwards)
    return
  }
  // Every one of the three is answered yes; a no is only the clown saying so and letting them
  // retry.
  if (!ctx.askYesNo(question)) {
    ctx.say(wrong)
    return
  }
  ctx.say(correct)
  ctx.say(explanation)
  ctx.say(handover)
  ctx.setFlag(flag)
  ctx.giveItem(coupon)
}

internal object JubilifeCity_Clown1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      clownQuiz(
          ctx,
          SinnohFlags.FLAG_RECEIVED_COUPON_1,
          Items.COUPON_1,
          JubilifeCity.DoPokemonGrowByDefeatingOthers,
          JubilifeCity.AbsolutelyCorrect1,
          JubilifeCity.GrowStrongerByDefeatingOthers,
          JubilifeCity.HeresPoketchCoupon1,
          JubilifeCity.WrongAnswer1,
          JubilifeCity.PokemonGrowStrongerThroughBattling,
      )
}

internal object JubilifeCity_Clown2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      clownQuiz(
          ctx,
          SinnohFlags.FLAG_RECEIVED_COUPON_2,
          Items.COUPON_2,
          JubilifeCity.DoMovesHaveTypes,
          JubilifeCity.AbsolutelyCorrect2,
          JubilifeCity.IfPokemonMatchTypeMoveMorePowerful,
          JubilifeCity.HeresPoketchCoupon2,
          JubilifeCity.WrongAnswer2,
          JubilifeCity.IfPokemonMatchTypeMoveMorePowerful2,
      )
}

/**
 * The third clown will not play until the campaign has been announced, and giving out his coupon is
 * what puts the president on the street corner the player hands all three in at.
 */
internal object JubilifeCity_Clown3 : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_POKETCH_CAMPAIGN_STATE) < POKETCH_CAMPAIGN_ANNOUNCED) {
      ctx.say(JubilifeCity.YouShouldStickAround)
      return
    }
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_COUPON_3)) {
      ctx.repositionNpc(PRESIDENT, PRESIDENT_X, PRESIDENT_DESK_Y)
    }
    clownQuiz(
        ctx,
        SinnohFlags.FLAG_RECEIVED_COUPON_3,
        Items.COUPON_3,
        JubilifeCity.CanAPokemonHoldAnItem,
        JubilifeCity.AbsolutelyCorrect3,
        JubilifeCity.PokemonMayHoldSingleItem,
        JubilifeCity.HeresPoketchCoupon3,
        JubilifeCity.WrongAnswer3,
        JubilifeCity.PokemonMayHoldSingleItem2,
    )
  }
}

/**
 * The Global Terminal's greeter, who steps into the path west and sends the player back until they
 * have a badge. `VAR_GTS_ACCESS_STATE` is what Roark sets, so this stops on its own.
 */
internal object JubilifeCity_CoordEvent_GTSGreeterBlockPlayer : Script {
  override suspend fun run(ctx: ScriptContext) {
    val southward = ctx.playerY - GTS_GREETER_Y
    ctx.moveNpc(
        ACE_TRAINER_M_3,
        *(List(southward) { MovementStep.WALK_DOWN } + MovementStep.FACE_RIGHT).toTypedArray())
    ctx.say(JubilifeCity.OffLimitsIfNoGymBadge)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.WALK_RIGHT),
        ACE_TRAINER_M_3 to
            buildList {
              add(MovementStep.WALK_RIGHT)
              add(MovementStep.DELAY_16)
              add(MovementStep.WALK_LEFT)
              repeat(southward) { add(MovementStep.WALK_UP) }
              add(MovementStep.FACE_DOWN)
            },
    )
  }
}

/**
 * The type-preference quiz. The three answers are a list menu; none of the branches writes
 * anything down, so the only thing the pick changes is the line that follows.
 */
internal object JubilifeCity_SchoolKidM1 : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(
        when (
            ctx.askList(
                JubilifeCity.CanYouTellTypePreference,
                MenuEntries.TypePreferenceFire,
                MenuEntries.TypePreferenceWater,
                MenuEntries.TypePreferenceGrass,
            )) {
          0 -> JubilifeCity.FireMustHaveFieryPersonality
          1 -> JubilifeCity.WaterMustBeCool
          else -> JubilifeCity.GrassNoWonderYouLookCalm
        })
  }
}

internal object JubilifeCity_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCity.DidYouSeeMeOnTV)
}

internal object JubilifeCity_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCity.GraduallyGrowFriendlier)
}

internal object JubilifeCity_SchoolKidM2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCity.AtMostSixPokemonWithYou)
}

internal object JubilifeCity_AceTrainerM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCity.WheredYouComeFrom)
}

internal object JubilifeCity_ExpertM1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.askYesNo(JubilifeCity.DoYouKnowMuchAboutPokemon)) JubilifeCity.YouAreKnowledgeable
          else JubilifeCity.YoureNotKnowledgeable)
}

internal object JubilifeCity_ExpertM2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.COAL)) JubilifeCity.HaveYouVisitedTVStation
          else JubilifeCity.CarvedOutOfAMountain)
}

internal object JubilifeCity_AceTrainerM3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCity.PastHereIsGlobalTerminal)
}

internal object JubilifeCity_KidWithNDS1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCity.ImTradingPokemon)
}

internal object JubilifeCity_KidWithNDS2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCity.IMadePokemonHoldItem)
}

internal object JubilifeCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(JubilifeCity.MapSign)
}

internal object JubilifeCity_SignboardJubilifeCondominiums : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(JubilifeCity.SignJubilifeCondominiums)
}

internal object JubilifeCity_SignboardPoketchCompany : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(JubilifeCity.SignPoketchCompany)
}

internal object JubilifeCity_SignboardTrainersSchool : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(JubilifeCity.SignTrainersSchool)
}

internal object JubilifeCity_SignboardJubilifeTV : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(JubilifeCity.SignJubilifeTV)
}

internal object JubilifeCity_SignboardGlobalTerminal : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(JubilifeCity.SignGlobalTerminal)
}

/** East for a positive count, west for a negative one. */
private fun sideways(steps: Int): List<MovementStep> =
    List(kotlin.math.abs(steps)) {
      if (steps > 0) MovementStep.WALK_RIGHT else MovementStep.WALK_LEFT
    }

/** Script ids on `MAP_HEADER_JUBILIFE_CITY`, keyed `region:bank:map:id`. */
internal val JubilifeCityScripts: Map<String, Script> =
    mapOf(
        "3:0:3:1" to JubilifeCity_OnTransition,
        "3:0:3:2" to JubilifeCity_CoordEvent_FirstArrival,
        "3:0:3:3" to JubilifeCity_CoordEvent_LookerBlockRoute203,
        "3:0:3:4" to JubilifeCity_CoordEvent_TeamGalactic,
        "3:0:3:5" to JubilifeCity_Looker,
        "3:0:3:6" to JubilifeCity_SchoolKidM1,
        "3:0:3:7" to JubilifeCity_Twin,
        "3:0:3:8" to JubilifeCity_AceTrainerF,
        "3:0:3:9" to JubilifeCity_SchoolKidM2,
        "3:0:3:10" to JubilifeCity_AceTrainerM1,
        "3:0:3:11" to JubilifeCity_ExpertM1,
        "3:0:3:12" to JubilifeCity_ExpertM2,
        "3:0:3:13" to JubilifeCity_AceTrainerM3,
        "3:0:3:14" to JubilifeCity_Clown1,
        "3:0:3:15" to JubilifeCity_Clown2,
        "3:0:3:16" to JubilifeCity_Clown3,
        "3:0:3:17" to JubilifeCity_CoordEvent_PoketchCampaign,
        "3:0:3:18" to JubilifeCity_PoketchCoPresident,
        "3:0:3:19" to JubilifeCity_CoordEvent_GTSGreeterBlockPlayer,
        "3:0:3:20" to JubilifeCity_KidWithNDS1,
        "3:0:3:21" to JubilifeCity_KidWithNDS2,
        "3:0:3:22" to JubilifeCity_MapSignpost,
        "3:0:3:23" to JubilifeCity_SignboardJubilifeCondominiums,
        "3:0:3:24" to JubilifeCity_SignboardPoketchCompany,
        "3:0:3:25" to JubilifeCity_SignboardTrainersSchool,
        "3:0:3:26" to JubilifeCity_SignboardJubilifeTV,
        "3:0:3:27" to JubilifeCity_SignboardGlobalTerminal,
        "3:0:3:28" to JubilifeCity_CoordEvent_LookerPalPad,
    )

/** The map's object events, in the order its table lists them. */
private const val COUNTERPART = 7

private const val PROF_ROWAN = 16

private const val GRUNT_1 = 17

private const val GRUNT_2 = 18

private const val ACE_TRAINER_M_3 = 26

private const val PRESIDENT = 23

private const val CLOWN_1 = 24

private const val CLOWN_2 = 25

private const val CLOWN_3 = 27

private const val COLLECTOR = 30

private const val LOOKER = 31

/**
 * Where the counterpart is dropped in for the first-arrival scene, and the road's middle column.
 */
private const val COUNTERPART_START_Y = 788

private const val MIDDLE_COLUMN = 174

/** The Looker's two spots: the pavement he paces on, and the Route 203 corner he moves to. */
private const val LOOKER_WAIT_X = 177

private const val LOOKER_WAIT_Y = 774

private const val LOOKER_CORNER_X = 186

private const val LOOKER_CORNER_Y = 756

/** He comes in from off the west edge of the Route 203 gate for the Pal Pad scene. */
private const val PAL_PAD_LOOKER_X = 179

/** The Poketch company's doorway, and the desk the president stands at once he has been asked. */
private const val PRESIDENT_X = 174

private const val PRESIDENT_DESK_Y = 771

private const val GTS_GREETER_Y = 778

private const val COUPONS_FOR_A_POKETCH = 3

private const val POKETCH_CAMPAIGN_ANNOUNCED = 2

private const val FULL_ENOUGH_PARTY = 4

/** `TRAINER_GALACTIC_GRUNT_JUBILIFE_CITY_1` and `_2`. */
private const val GALACTIC_GRUNT_1 = 414

private const val GALACTIC_GRUNT_2 = 415
