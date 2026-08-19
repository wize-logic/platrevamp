package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.TimeOfDay
import de.fiereu.platrevamp.dialog.generated.sinnoh.TwinleafTownPlayerHouse1f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars
import kotlin.random.Random

/**
 * Nothing to do on a first arrival: both branches belong to story this server has not reached. The
 * mom-by-the-stairs placement is for the scene after the rival battle, and the rival's mother is
 * hidden once the parcel is delivered.
 */
internal object TwinleafTownPlayerHouse1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_PLAYER_HOUSE_STATE) == 3) {
      // SetObjectEventDir and SetObjectEventMovementType have no primitive; the tile is the half
      // that matters, since it is what the cutscene walks to. The same rule is in
      // NpcService.applyStoryPlacement, which is what the spawn and the A-press read — the decomp
      // runs this before the map's objects exist, so it is a placement rather than a walk, and this
      // call is only what moves a person the client has already drawn.
      ctx.repositionNpc(MOM, 2, 4)
    }
    if (ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_PARCEL)) {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_PLAYER_HOUSE_1F_RIVAL_MOM)
    }
  }
}

/**
 * Coming downstairs for the first time: mom gets up from the couch to say the rival has already
 * gone, and goes back to it. `WaitTime` is a frame count the server does not keep, so the pause it
 * asks for is the walk's own.
 */
internal object TwinleafTownPlayerHouse1F_OnFrame_RivalAlreadyLeft : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        MOM to
            listOf(
                MovementStep.FACE_UP,
                MovementStep.DELAY_8,
                MovementStep.WALK_UP,
                MovementStep.WALK_RIGHT,
                MovementStep.WALK_RIGHT,
                MovementStep.WALK_RIGHT,
                MovementStep.WALK_UP,
                MovementStep.WALK_UP,
                MovementStep.WALK_UP,
            ))
    ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_MOM)
    ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_RivalAlreadyLeft)
    ctx.moveNpc(
        MOM,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_LEFT,
        MovementStep.WALK_LEFT,
        MovementStep.WALK_LEFT,
        MovementStep.WALK_DOWN,
        MovementStep.WALK_DOWN,
        MovementStep.FACE_UP,
    )
    ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_STATE, 1)
  }
}

/**
 * Coming home after the first battle: mom brings the player over to the couch, hears the story and
 * hands over the running shoes.
 *
 * `GiveRunningShoes` is a save bit the engine reads to let the player dash, and dashing is the
 * client's own — so the words are here and the shoes are a state this server has nowhere to put.
 * `VAR_PLAYER_HOUSE_STATE` reaching 4 is what the rest of the ladder reads.
 */
internal object TwinleafTownPlayerHouse1F_OnFrame_CutsceneAfterRivalBattle : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        buildList {
          repeat(2) { add(MovementStep.DELAY_16) }
          add(MovementStep.FACE_RIGHT)
          repeat(2) { add(MovementStep.DELAY_16) }
          repeat(3) { add(MovementStep.WALK_RIGHT) }
          repeat(2) { add(MovementStep.WALK_DOWN) }
          add(MovementStep.WALK_RIGHT)
        },
        MOM to
            buildList {
              add(MovementStep.WALK_LEFT)
              add(MovementStep.FACE_UP)
              add(MovementStep.DELAY_16)
              repeat(3) { add(MovementStep.WALK_RIGHT) }
              repeat(2) { add(MovementStep.WALK_DOWN) }
              repeat(3) { add(MovementStep.WALK_RIGHT) }
              repeat(2) { add(MovementStep.WALK_DOWN) }
              add(MovementStep.FACE_LEFT)
            },
    )
    ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_WowThatHappenedToYou)
    ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_PutTheseOn)
    ctx.sayNpc(
        MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_PlayerReceivedRunningShoes)
    ctx.sayNpc(
        MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_LetMeReadTheInstructions)
    ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_STATE, 4)
  }
}

/**
 * Talking to mom, which is a ladder of story states read from the bottom up. The journal she
 * hands over with the Pokédex is a bag item; the rest picks its line from the server clock.
 */
internal object TwinleafTownPlayerHouse1F_Mom : Script {
  override suspend fun run(ctx: ScriptContext) {
    val state = ctx.getVar(SinnohVars.VAR_PLAYER_HOUSE_STATE)
    when {
      ctx.isFlagSet(SinnohFlags.FLAG_MAP_LOCAL_0x02) -> smallTalk(ctx)
      state >= 7 -> takeAQuickRest(ctx)
      state == 6 ->
          ctx.say(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_EnjoyYourAdventure2)
      ctx.isFlagSet(SinnohFlags.FLAG_HAS_POKEDEX) &&
          !ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_PARCEL) -> momGivesTheJournal(ctx)
      ctx.isFlagSet(SinnohFlags.FLAG_HAS_POKEDEX) -> takeAQuickRest(ctx)
      state >= 5 -> takeAQuickRest(ctx)
      state >= 4 ->
          ctx.say(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_IllReadTheInstructions)
      ctx.isFlagSet(SinnohFlags.FLAG_MOM_WARNED_PLAYER) ->
          ctx.say(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_IsntRivalWaiting)
      state >= 2 -> {
        ctx.setFlag(SinnohFlags.FLAG_MOM_WARNED_PLAYER)
        ctx.say(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_YouTakeCareNow)
      }
      ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_MOM) ->
          ctx.say(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_KnowHowImpatientRivalIs)
      else -> {
        ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_MOM)
        ctx.say(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_RivalAlreadyLeft)
      }
    }
  }
}

/** She offers a rest, which heals the party. The line is the hour the server clock is in. */
private suspend fun takeAQuickRest(ctx: ScriptContext) {
  ctx.say(
      when (ctx.timeOfDay()) {
        TimeOfDay.MORNING ->
            TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_MorningTakeAQuickRest
        TimeOfDay.NIGHT ->
            TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_NightTakeAQuickRest
        TimeOfDay.LATE_NIGHT ->
            TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_LateNightTakeAQuickRest
        TimeOfDay.DAY,
        TimeOfDay.TWILIGHT ->
            TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_DayTakeAQuickRest
      })
  ctx.healParty()
  ctx.setFlag(SinnohFlags.FLAG_MAP_LOCAL_0x02)
}

/**
 * The Pokedex is in hand, so she rests the party, gives the journal, and the rival's mother comes
 * in behind her with the parcel that is the errand to Jubilife.
 *
 * `GiveJournal` is the adventure log the client keeps; the item beside it is a real bag entry and
 * is what this port carries. The parcel it ends with is the gate on Route 202.
 */
private suspend fun momGivesTheJournal(ctx: ScriptContext) {
  takeAQuickRest(ctx)
  ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_YourMomsGotYourBack)
  ctx.giveItem(Items.JOURNAL)
  ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_ThatsAJournal)
  ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_IWishICouldGoInstead)
  ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_GoEnjoyYourAdventure)

  ctx.clearFlag(SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_PLAYER_HOUSE_1F_RIVAL_MOM)
  ctx.showNpc(RIVAL_MOM)
  ctx.moveNpcs(
      MOM to listOf(MovementStep.FACE_DOWN),
      RIVAL_MOM to listOf(MovementStep.WALK_UP, MovementStep.FACE_RIGHT),
  )
  ctx.sayNpc(RIVAL_MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_AskIsRivalHere)
  ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_NoHesNot)
  ctx.sayNpc(
      RIVAL_MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_HeMustHaveLeftAlready)
  ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_PlayerWillDeliverThat)
  ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_WontYouPlayer)

  ctx.sayNpc(
      RIVAL_MOM,
      if (ctx.isFemale)
          TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_TakeThisToRivalFemale
      else TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_TakeThisToRivalMale)
  ctx.giveItem(Items.PARCEL)
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_PARCEL)
  ctx.sayNpc(RIVAL_MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_EnjoyYourAdventure)
  ctx.sayNpc(
      RIVAL_MOM,
      TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_ProbablyStraightToJubilife)

  ctx.moveNpc(RIVAL_MOM, MovementStep.WALK_DOWN, MovementStep.FACE_DOWN)
  ctx.removeNpc(RIVAL_MOM)
  ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_STATE, 6)
}

/** Once she has rested the party she has four things to say and picks one. */
private suspend fun smallTalk(ctx: ScriptContext) {
  if (ctx.getVar(SinnohVars.VAR_CANALAVE_LIBRARY_STATE) >= 2 &&
      ctx.getVar(SinnohVars.VAR_EXITED_DISTORTION_WORLD_STATE) < 2) {
    ctx.say(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_IsEverythingAllRight)
    return
  }
  ctx.say(
      when (Random.nextInt(4)) {
        0 -> TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_PokemonAreLookingGood
        1 -> TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_TreatPokemonWithKindness
        2 -> TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_RemindsMeOfYourFather
        else -> TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_IVisitRivalsMom
      })
}

/**
 * The tile in front of the door, once mom has spoken: she calls the player back to warn them off
 * the tall grass, which is what moves the house state on to 2.
 */
internal object TwinleafTownPlayerHouse1F_CoordEvent_DontGoIntoTallGrass : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_UP),
        MOM to listOf(MovementStep.FACE_DOWN))
    ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_STATE, 2)
    ctx.sayNpc(MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_DontGoIntoTallGrass)
  }
}

/** The rival's mother, waiting in the kitchen. */
internal object TwinleafTownPlayerHouse1F_RivalsMom : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_ProbablyStraightToJubilife)
}

/**
 * The television, which shows a different contest digest at each time of day. Nothing here can ask
 * the clock yet, so it shows the daytime one, the same choice [takeAQuickRest] makes.
 */
internal object TwinleafTownPlayerHouse1F_TV : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_SmartContestDigest)
}

internal object TwinleafTownPlayerHouse1F_Refrigerator : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_MomsFavoriteDessert)
}

internal object TwinleafTownPlayerHouse1F_KitchenSink : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_MomsKitchenIsSpotless)
}

internal object TwinleafTownPlayerHouse1F_KitchenCounter : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_WhereMomDoesDeliciousCooking)
}

/**
 * Mom, once the credits have run. The middle branch asks whether the national dex is on, which this
 * server has no dex to answer from, so she says the line she has for a player who has not finished
 * it — the one that leaves both flags where the next visit can still move them.
 */
internal object TwinleafTownPlayerHouse1F_OnFrame_Postgame : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_POSTGAME_STATE, 2)
    if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_MOM_ABOUT_RIVAL_SNOWPOINT_CITY)) return
    if (ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_MOM_ABOUT_NATIONAL_DEX_PROGRESS)) return
    ctx.moveSelfAndNpcs(listOf(MovementStep.FACE_DOWN), MOM to listOf(MovementStep.FACE_UP))
    ctx.setFlag(SinnohFlags.FLAG_TALKED_TO_MOM_ABOUT_NATIONAL_DEX_PROGRESS)
    ctx.sayNpc(
        MOM, TwinleafTownPlayerHouse1f.TwinleafTownPlayerHouse1F_Text_IsYourProjectComingAlong)
  }
}

/** Script ids on `MAP_HEADER_TWINLEAF_TOWN_PLAYER_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val TwinleafTownPlayerHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:1:158:1" to TwinleafTownPlayerHouse1F_OnTransition,
        "3:1:158:2" to TwinleafTownPlayerHouse1F_OnFrame_RivalAlreadyLeft,
        "3:1:158:3" to TwinleafTownPlayerHouse1F_OnFrame_CutsceneAfterRivalBattle,
        "3:1:158:4" to TwinleafTownPlayerHouse1F_Mom,
        "3:1:158:5" to TwinleafTownPlayerHouse1F_CoordEvent_DontGoIntoTallGrass,
        "3:1:158:6" to TwinleafTownPlayerHouse1F_RivalsMom,
        "3:1:158:7" to TwinleafTownPlayerHouse1F_TV,
        "3:1:158:8" to TwinleafTownPlayerHouse1F_Refrigerator,
        "3:1:158:9" to TwinleafTownPlayerHouse1F_KitchenSink,
        "3:1:158:10" to TwinleafTownPlayerHouse1F_KitchenCounter,
        "3:1:158:11" to TwinleafTownPlayerHouse1F_OnFrame_Postgame,
    )

/** `LOCALID_PLAYER_HOUSE_MOM`, the map's first object event. */
private const val MOM = 0

/** `LOCALID_RIVAL_MOM`, who comes in from the door with the parcel. */
private const val RIVAL_MOM = 1
