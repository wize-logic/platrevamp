package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.dialog.generated.sinnoh.Route201
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The whole body is `SetVar VAR_OBJ_GFX_ID_0`, which picks whether Rowan's assistant is drawn as
 * Dawn or as Lucas — the opposite of the player. Sinnoh npc graphics are not modelled on this
 * server at all (`NpcDef.graphicsId` is 0 for every one of the region's 3,555), so there is nothing
 * for this to set and it is a deliberate no-op rather than a stub that throws on every arrival.
 */
internal object Route201_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * The first step out of Twinleaf, and the longest scene in the opening: the rival marches the
 * player up to the tall grass to prove a point, Rowan stops them, asks twice whether they love
 * Pokemon, and has his assistant bring the briefcase. It ends with the briefcase on the ground and
 * `VAR_FOLLOWER_RIVAL_STATE` at 1, which is what arms [Route201_Briefcase].
 *
 * The decomp writes the opening four times over, once per column of the four-tile coordinate
 * trigger; here the column is read with `GetPlayerMapPos` and the paths are the one path with it in
 * them. Everything the scene asks for that the client owns — the exclamation marks, the music, the
 * fanfare, `WaitTime`'s beats — is left out rather than faked.
 */
internal object Route201_CoordEvent_ChooseStarterScene : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN, MovementStep.DELAY_8)
    ctx.sayNpc(RIVAL, Route201.TooSlow)

    // He comes down off his tile and over to whichever column the player walked in on.
    ctx.moveNpc(RIVAL, *runToPlayerColumn(ctx.playerX).toTypedArray())
    ctx.sayNpc(RIVAL, Route201.LetsGetMoving)

    // Both of them walk up to the edge of the grass, meeting at the same pair of tiles.
    val eastward = (GRASS_EDGE_X - ctx.playerX).coerceIn(0, 4)
    ctx.moveSelfAndNpcs(
        buildList {
          repeat(2) { add(MovementStep.WALK_UP) }
          repeat(eastward) { add(MovementStep.WALK_RIGHT) }
          add(MovementStep.WALK_UP)
          add(MovementStep.FACE_RIGHT)
        },
        RIVAL to
            buildList {
              add(MovementStep.WALK_UP)
              repeat(eastward) { add(MovementStep.WALK_RIGHT) }
              repeat(2) { add(MovementStep.WALK_UP) }
              add(MovementStep.WALK_RIGHT)
              add(MovementStep.FACE_LEFT)
            },
    )
    ctx.sayNpc(RIVAL, Route201.IveGotAnIdea)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP),
        RIVAL to listOf(MovementStep.WALK_LEFT, MovementStep.FACE_DOWN),
    )
    ctx.sayNpc(RIVAL, Route201.JustKeepDashing)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_LEFT),
        RIVAL to
            listOf(
                MovementStep.WALK_LEFT,
                MovementStep.WALK_LEFT,
                MovementStep.WALK_LEFT,
                MovementStep.FACE_RIGHT,
            ),
    )
    ctx.sayNpc(RIVAL, Route201.HereGoes)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP),
        RIVAL to listOf(MovementStep.FAST_RIGHT, MovementStep.FAST_RIGHT, MovementStep.FAST_RIGHT),
    )
    // Rowan is still off the map when he shouts, so this box has no speaker.
    ctx.sign(Route201.HoldIt)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_16, MovementStep.FACE_LEFT),
        RIVAL to listOf(MovementStep.DELAY_16, MovementStep.FACE_LEFT),
    )

    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_201_PROF_ROWAN)
    ctx.showNpc(PROF_ROWAN)
    ctx.moveNpc(PROF_ROWAN, *List(8) { MovementStep.WALK_RIGHT }.toTypedArray())
    ctx.sayNpc(PROF_ROWAN, Route201.YouHaveNoPokemon)
    ctx.sayNpc(RIVAL, Route201.RivalEllipsis)
    ctx.sayNpc(PROF_ROWAN, Route201.ProfessorEllipsis)

    ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN)
    ctx.sayNpc(RIVAL, Route201.ThisIsProfRowan)
    ctx.moveNpcs(
        RIVAL to listOf(MovementStep.FACE_LEFT),
        PROF_ROWAN to List(3) { MovementStep.WALK_LEFT },
    )
    ctx.sayNpc(PROF_ROWAN, Route201.HmmWhatToDo)
    ctx.moveNpc(PROF_ROWAN, *List(3) { MovementStep.WALK_RIGHT }.toTypedArray())

    askUntilTheyLovePokemon(ctx)
    fetchTheBriefcase(ctx)
  }
}

/**
 * Rowan will not take no for an answer and neither will the decomp: both refusals loop back to the
 * same question, so the only way out of this is yes, twice.
 */
private suspend fun askUntilTheyLovePokemon(ctx: ScriptContext) {
  var loved = ctx.askYesNoNpc(PROF_ROWAN, Route201.YouLovePokemonDoYou)
  while (!loved) {
    ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN)
    ctx.sayNpc(RIVAL, Route201.YoureNotMakingSense)
    ctx.moveNpc(RIVAL, MovementStep.FACE_LEFT)
    // He asks the shorter question from here on, not the first one again.
    loved = ctx.askYesNoNpc(PROF_ROWAN, Route201.IDidntCatchThat)
  }

  ctx.moveNpc(RIVAL, MovementStep.FACE_LEFT)
  ctx.sayNpc(RIVAL, Route201.ILovePokemonToo)
  ctx.sayNpc(PROF_ROWAN, Route201.IWillAskOnceAgain)

  while (true) {
    ctx.moveNpc(RIVAL, MovementStep.WALK_IN_PLACE_FAST_LEFT)
    ctx.sayNpc(PROF_ROWAN, Route201.TheAnswerWillNeverChange)
    ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN)
    ctx.moveSelf(MovementStep.FACE_UP)
    if (ctx.askYesNoNpc(RIVAL, Route201.RightPlayer)) return
    ctx.sayNpc(RIVAL, Route201.ThatJokesGettingOld)
  }
}

/** Rowan sends for his assistant, who has been carrying the briefcase all along. */
private suspend fun fetchTheBriefcase(ctx: ScriptContext) {
  ctx.sayNpc(PROF_ROWAN, Route201.ItWorriesMe)
  ctx.moveSelfAndNpcs(
      listOf(MovementStep.FACE_LEFT),
      RIVAL to listOf(MovementStep.WALK_IN_PLACE_FAST_LEFT),
  )
  ctx.sayNpc(RIVAL, Route201.GiveAPokemonToMyFriend)
  ctx.sayNpc(PROF_ROWAN, Route201.EntrustYouWithPokemon)
  ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_LEFT, MovementStep.DELAY_8, MovementStep.FACE_RIGHT)

  ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_201_COUNTERPART)
  ctx.showNpc(COUNTERPART)
  ctx.moveNpc(COUNTERPART, *List(7) { MovementStep.WALK_RIGHT }.toTypedArray())

  // The assistant is the counterpart of the player's own gender, and says so in her or his lines.
  val male = !ctx.isFemale
  ctx.sayNpc(
      COUNTERPART,
      if (male) Route201.DawnYouLeftYourBriefcase else Route201.LucasYouLeftYourBriefcase)
  ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_LEFT)
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_201_BRIEFCASE)
  ctx.showNpc(BRIEFCASE)
  ctx.sayNpc(COUNTERPART, if (male) Route201.OhIsSomethingWrong else Route201.IsSomethingWrong)
  ctx.sayNpc(PROF_ROWAN, if (male) Route201.NiceWorkDawn else Route201.NiceWorkLucas)
  ctx.moveNpc(COUNTERPART, MovementStep.FACE_RIGHT)
  ctx.sayNpc(
      COUNTERPART,
      if (male) Route201.DawnPokemonHardToReplace else Route201.LucasThosePokemonAreCrucial)

  ctx.sayNpc(PROF_ROWAN, Route201.PeopleShouldMeetPokemon)
  ctx.moveNpc(PROF_ROWAN, MovementStep.FACE_RIGHT)
  ctx.sayNpc(PROF_ROWAN, Route201.GoOnChooseAPokemon)
  ctx.moveNpc(RIVAL, MovementStep.FACE_LEFT)
  ctx.sayNpc(RIVAL, Route201.ICantBelieveIt)
  ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN)
  ctx.sayNpc(RIVAL, Route201.YouCanChooseFirst)
  ctx.setVar(SinnohVars.VAR_FOLLOWER_RIVAL_STATE, 1)
}

/**
 * The rival stands the player back in front of the briefcase if they wander off it. The trigger is
 * two tiles east of the case and one north of it, and the walk back is the one step that undoes
 * whichever of them was stepped on.
 */
internal object Route201_CoordEvent_PickAPokemon : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN)
    ctx.sayNpc(RIVAL, Route201.PickAPokemon)
    ctx.moveSelf(
        if (ctx.facingDirection == Direction.RIGHT) MovementStep.WALK_LEFT
        else MovementStep.WALK_UP)
  }
}

/**
 * The scene the whole opening has been walking towards: the briefcase opens, the player takes a
 * Pokemon out of it, and the rival takes the one that beats it and asks for a battle on the spot.
 *
 * Two things here are not the decomp's. The starter picker is a client scene the server drives over
 * the dialog wire rather than a scene the client runs on its own, which is what
 * [ScriptContext.chooseSinnohStarter] is. And the rival's battle is `StartFirstBattle
 * TRAINER_RIVAL_ROUTE_201_*`, which needs a Platinum trainer table nothing has generated yet
 * (14.8); it is fought here as the single level 5 starter that trainer's party holds, which is the
 * same fight with the trainer's name and messages missing.
 */
internal object Route201_Briefcase : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_201_BRIEFCASE)
    ctx.removeNpc(BRIEFCASE)

    val starter = ctx.chooseSinnohStarter()
    // Where the cartridge writes it too: `GetPlayerStarterSpecies` reads
    // `SystemVars_GetPlayerStarter`, and every later scene that branches on which starter the
    // player took — the Route 203 rival, the counterpart's team in Jubilife — reads it back.
    ctx.setVar(SinnohVars.VAR_PLAYER_STARTER, starter)
    checkNotNull(ctx.givePokemon(starter, level = 5, *STARTER_MOVES.getValue(starter).toIntArray()))

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP),
        PROF_ROWAN to listOf(MovementStep.FACE_DOWN),
        RIVAL to listOf(MovementStep.FACE_LEFT),
    )
    ctx.sayNpc(RIVAL, Route201.ImPickingThisStarter)
    ctx.sayNpc(PROF_ROWAN, Route201.IHopeYoullDoWell)
    ctx.sayNpc(PROF_ROWAN, Route201.ComeSeeMeInSandgemTown)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
        PROF_ROWAN to listOf(MovementStep.DELAY_8) + List(9) { MovementStep.WALK_RIGHT },
        RIVAL to
            listOf(
                MovementStep.WALK_UP,
                MovementStep.FACE_DOWN,
                MovementStep.DELAY_8,
                MovementStep.FACE_RIGHT,
            ),
    )
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_201_PROF_ROWAN)
    ctx.removeNpc(PROF_ROWAN)

    val male = !ctx.isFemale
    ctx.sayNpc(COUNTERPART, if (male) Route201.DawnWaitForMe else Route201.LucasWaitForMe)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP),
        COUNTERPART to listOf(MovementStep.WALK_RIGHT),
    )
    ctx.sayNpc(COUNTERPART, if (male) Route201.DawnPleaseLetMePass else Route201.LucasSorryFolks)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
        COUNTERPART to List(9) { MovementStep.WALK_RIGHT },
    )
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_201_COUNTERPART)
    ctx.removeNpc(COUNTERPART)

    ctx.sayNpc(RIVAL, Route201.ProfRowansReallyNice)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
        RIVAL to
            listOf(
                MovementStep.FACE_DOWN,
                MovementStep.DELAY_8,
                MovementStep.FAST_LEFT,
                MovementStep.FAST_DOWN,
            ),
    )

    while (!ctx.askYesNoNpc(RIVAL, Route201.OnlyOneThingToDo)) {
      ctx.sayNpc(RIVAL, Route201.DontBeThatWay)
    }
    ctx.sayNpc(RIVAL, Route201.IChallengeYouToABattle)

    val won = ctx.trainerBattle(RIVAL_TRAINER.getValue(starter)) == BattleResult.VICTORY
    ctx.sayNpc(RIVAL, if (won) Route201.WhewLetsGoHome else Route201.IWonLetsGoHome)

    ctx.setVar(SinnohVars.VAR_FOLLOWER_RIVAL_STATE, 2)
    ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_STATE, 3)
    ctx.healParty()
    ctx.warp(
        Region.SINNOH.wireValue.toInt(),
        PLAYER_HOUSE_BANK,
        PLAYER_HOUSE_1F_MAP,
        PLAYER_HOUSE_ENTRY_X,
        PLAYER_HOUSE_ENTRY_Y,
        Direction.UP,
    )
  }
}

/**
 * The step back onto Route 201 after the first battle: the rival wants to go and catch the
 * legendary at the lake, and from here he is meant to walk behind the player the whole way.
 *
 * The rival walks behind the player to Lake Verity. `setHasPartner` is
 * `SetHasPartner` plus `MOVEMENT_TYPE_FOLLOW_PLAYER`; the hide flag stops a
 * second copy when the player comes back this way.
 */
internal object Route201_CoordEvent_RivalStartFollowing : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN, MovementStep.DELAY_8)
    ctx.sayNpc(RIVAL, Route201.LetsCatchThatLegendary)
    ctx.moveNpc(RIVAL, *runToPlayerColumn(ctx.playerX).toTypedArray())
    ctx.sayNpc(RIVAL, Route201.NothingToFear)
    ctx.setVar(SinnohVars.VAR_FOLLOWER_RIVAL_STATE, 3)
    ctx.setHasPartner(RIVAL)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_201_RIVAL)
  }
}

/**
 * Walking back south towards Twinleaf while the rival is waiting to be taken to the lake: he says
 * the lake is the other way and walks the player back north. The decomp only walks them back from
 * the four columns the road is on, which is what the range check is.
 */
internal object Route201_CoordEvent_FollowingRivalStopPlayerSouth : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.FACE_UP)
    ctx.sign(Route201.TheLakesNotThatWay)
    if (ctx.playerX in ROAD_WEST_X..ROAD_EAST_X) ctx.moveSelf(MovementStep.WALK_UP)
  }
}

/** The same block on the east side, where the player is either walking east or north out of it. */
internal object Route201_CoordEvent_FollowingRivalStopPlayerEast : Script {
  override suspend fun run(ctx: ScriptContext) {
    val goingEast = ctx.facingDirection == Direction.RIGHT
    ctx.moveSelf(if (goingEast) MovementStep.WALK_IN_PLACE_FAST_LEFT else MovementStep.FACE_DOWN)
    ctx.sign(Route201.ISaidTheLakesNotThatWay)
    ctx.moveSelf(if (goingEast) MovementStep.WALK_LEFT else MovementStep.WALK_DOWN)
  }
}

internal object Route201_ArrowSignpostTwinleafTown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route201.SignTwinleafTown)
}

internal object Route201_ArrowSignpostSandgemTown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route201.SignSandgemTown)
}

internal object Route201_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route201.TrainerTipsTalkToAnyone)
}

internal object Route201_BreederM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route201.PokemonLurkInGrass)
}

/** He hands out one free Potion, and afterwards tells you where to buy the next one. */
internal object Route201_Cashier : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_ROUTE_201_POTION)) {
      ctx.say(Route201.FindMartsInCitiesAndTowns)
      return
    }
    ctx.say(Route201.PotionAsFreeSample)
    if (!ctx.giveItem(Items.POTION)) return
    ctx.setFlag(SinnohFlags.FLAG_RECEIVED_ROUTE_201_POTION)
  }
}

internal object Route201_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route201.ThatLedgeIsOneWay)
}

internal object Route201_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_HAS_POKEDEX)) Route201.IfHPIsLowGoToAPokemonCenter
          else Route201.IfHPIsLowGoHome)
}

internal object Route201_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route201.RowanGoOnChooseAPokemon)
}

/**
 * Not ported. Diamond and Pearl's version of the briefcase scene, which Platinum keeps in the file
 * and no map, coordinate trigger or object event points at. Porting a scene nothing can reach would
 * be inventing story rather than carrying it over.
 */
internal object Route201_DPProfRowanScene_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_ROUTE_201`, keyed `region:bank:map:id`. */
internal val Route201Scripts: Map<String, Script> =
    mapOf(
        "3:1:86:1" to Route201_OnTransition,
        "3:1:86:2" to Route201_CoordEvent_ChooseStarterScene,
        "3:1:86:3" to Route201_CoordEvent_FollowingRivalStopPlayerSouth,
        "3:1:86:4" to Route201_CoordEvent_PickAPokemon,
        "3:1:86:5" to Route201_DPProfRowanScene_Unused,
        "3:1:86:6" to Route201_ArrowSignpostTwinleafTown,
        "3:1:86:7" to Route201_ArrowSignpostSandgemTown,
        "3:1:86:8" to Route201_TrainerTipsSignpost,
        "3:1:86:9" to Route201_BreederM,
        "3:1:86:10" to Route201_Cashier,
        "3:1:86:11" to Route201_SchoolKidM,
        "3:1:86:12" to Route201_Lass,
        "3:1:86:13" to Route201_Briefcase,
        "3:1:86:14" to Route201_CoordEvent_FollowingRivalStopPlayerEast,
        "3:1:86:15" to Route201_ProfRowan,
        "3:1:86:16" to Route201_CoordEvent_RivalStartFollowing,
    )

/**
 * He is standing one tile north of the road when both of his scenes start, so both of them bring
 * him down onto it and across to the player's column.
 */
private fun runToPlayerColumn(playerX: Int): List<MovementStep> = buildList {
  add(MovementStep.FAST_DOWN)
  val sideways = playerX - RIVAL_X
  repeat(kotlin.math.abs(sideways)) {
    add(if (sideways < 0) MovementStep.FAST_LEFT else MovementStep.FAST_RIGHT)
  }
  add(MovementStep.FACE_DOWN)
}

/** `LOCALID_RIVAL`, the map's third object event, and the column he waits on. */
private const val RIVAL = 2

private const val RIVAL_X = 112

/** `LOCALID_PROF_ROWAN`, `LOCALID_COUNTERPART` and `LOCALID_BRIEFCASE`. */
private const val PROF_ROWAN = 5

private const val COUNTERPART = 6

private const val BRIEFCASE = 12

/** The column both of them walk to before the rival runs at the grass. */
private const val GRASS_EDGE_X = 114

/** The four columns the road out of Twinleaf runs on. */
private const val ROAD_WEST_X = 110

private const val ROAD_EAST_X = 113

private const val PLAYER_HOUSE_BANK = 1
private const val PLAYER_HOUSE_1F_MAP = 158
private const val PLAYER_HOUSE_ENTRY_X = 2
private const val PLAYER_HOUSE_ENTRY_Y = 6

/** Turtwig, Chimchar and Piplup, and what each of them knows at level 5. */
private val STARTER_MOVES =
    mapOf(
        387 to listOf(33, 110), // Turtwig: Tackle, Withdraw
        390 to listOf(10, 43), // Chimchar: Scratch, Leer
        393 to listOf(1, 45), // Piplup: Pound, Growl
    )

/**
 * `TRAINER_RIVAL_ROUTE_201_*`, named after the starter the *player* took: each of the three holds
 * the one that beats it, which is what makes this the only battle in the game whose opponent the
 * player chooses.
 */
private val RIVAL_TRAINER = mapOf(387 to 851, 390 to 852, 393 to 850)
