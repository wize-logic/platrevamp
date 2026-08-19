package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SandgemTownPokemonResearchLab
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * From the second visit onwards Rowan and the counterpart stand at the back of the room rather than
 * wherever the last scene left them, which is a placement rather than a walk.
 */
internal object SandgemTownLab_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    val state = ctx.getVar(SinnohVars.VAR_SANDGEM_TOWN_LAB_STATE)
    if (state != 2 && state != 3) return
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_LAB_PROF_ROWAN)
    ctx.repositionNpc(PROF_ROWAN, 7, 14)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_LAB_COUNTERPART)
    ctx.repositionNpc(COUNTERPART, 6, 14)
  }
}

/**
 * The Pokedex, and the end of the opening: Rowan looks the starter over, offers a nickname, and
 * hands the player the thing the rest of the game is measured against.
 *
 * Three of the decomp's beats have nowhere to land here and are left out rather than faked. **The
 * naming screen** is a client screen with no wire (the lobby has one, the field does not), so the
 * yes/no is asked and a yes leaves the species name in place. **The give-and-receive animation** is
 * `PLAYER_TRANSITION_HEALING` on the avatar, which is the same told-not-asked hole as the mount
 * (SETTLED §96). **The Pokedex itself** is `GivePokedex`, a save structure this server does not
 * keep; `FLAG_HAS_POKEDEX` is what every script actually branches on and it is set here.
 */
internal object SandgemTownLab_OnFrame_GetPokedex : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        List(9) { MovementStep.WALK_UP },
        COUNTERPART to
            buildList {
              add(MovementStep.DELAY_16)
              repeat(8) { add(MovementStep.WALK_UP) }
              add(MovementStep.WALK_RIGHT)
              add(MovementStep.FACE_LEFT)
            },
    )
    ctx.sayNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_LookAtYourPokemon)
    // The starter is still the starter at this point in the story; the evolved branch is the one
    // for a player who took long enough over the walk back, and neither changes what follows.
    ctx.sayNpc(
        PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_PokemonSeemsRatherHappy)
    ctx.sayNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_EntrustingWasNoMistake)
    ctx.askYesNoNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_GiveItANickname)
    ctx.sayNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_CherishThatStarter)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT), COUNTERPART to listOf(MovementStep.FACE_LEFT))
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTownPokemonResearchLab.SandgemTownLab_Text_LucasImGladYourKind
        else SandgemTownPokemonResearchLab.SandgemTownLab_Text_DawnImGladYourKind)

    ctx.moveSelfAndNpcs(listOf(MovementStep.FACE_UP), PROF_ROWAN to listOf(MovementStep.FACE_DOWN))
    ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_ROWANS_LAB)
    ctx.sayNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_SomethingIWantYouToDo)
    // He will not take no for an answer: the refusal loops back onto the same question.
    while (!ctx.askYesNoNpc(
        PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_RecordDataOnAllPokemon)) {
      if (ctx.askYesNoNpc(
          PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_LetMeAskYouAgain)) {
        break
      }
    }

    ctx.sayNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_GoodAnswer)
    ctx.setFlag(SinnohFlags.FLAG_HAS_POKEDEX)
    ctx.sayNpc(
        PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_PlayerObtainedThePokedex)
    ctx.sayNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_MeetEveryKindOfPokemon)

    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale)
            SandgemTownPokemonResearchLab.SandgemTownLab_Text_LucasIveGotTheSamePokedex
        else SandgemTownPokemonResearchLab.SandgemTownLab_Text_DawnIveGotOneToo)
    ctx.sayNpc(
        PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_GrandAdventureBeginsNow)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_RIGHT), COUNTERPART to listOf(MovementStep.FACE_LEFT))
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTownPokemonResearchLab.SandgemTownLab_Text_LucasIllTeachYouStuff
        else SandgemTownPokemonResearchLab.SandgemTownLab_Text_DawnHappyToTeachYou)

    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_DOWN),
        COUNTERPART to List(10) { MovementStep.WALK_DOWN },
    )
    ctx.removeNpc(COUNTERPART)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_COUNTERPART)
    ctx.setVar(SinnohVars.VAR_SANDGEM_TOWN_LAB_STATE, 1)
  }
}

/**
 * Rowan afterwards. The national upgrade is Oak's scene, reduced to the words and the flag: the
 * walking and the Pal Park announcement are the client's. A partial-dex rating is still
 * `CallCommonScript 0x26DE`, which this server does not run.
 */
internal object SandgemTownLab_ProfRowan : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (arrivedInSunyshore(ctx)) {
      ctx.say(SandgemTownPokemonResearchLab.SandgemTownLab_Text_GiveCynthiaMyBestRegards)
      return
    }
    if (ctx.isNationalDexEnabled()) {
      ctx.say(SandgemTownPokemonResearchLab.SandgemTownLab_Text_ManyMorePokemon)
      return
    }
    if (ctx.isFlagSet(SinnohFlags.FLAG_FIRST_ARRIVAL_ETERNA_CITY) && ctx.isLocalDexCompleted()) {
      ctx.say(SandgemTownPokemonResearchLab.SandgemTownLab_Text_LetMeUpgradeYourPokedex)
      ctx.setNationalDexEnabled()
      ctx.say(SandgemTownPokemonResearchLab.SandgemTownLab_Text_PokedexUpgradedWithNationalMode)
      ctx.say(SandgemTownPokemonResearchLab.SandgemTownLab_Text_WontBeEasyToComplete)
      return
    }
    ctx.say(SandgemTownPokemonResearchLab.SandgemTownLab_Text_GrandAdventureAwaitsYou)
  }
}

/**
 * The scene waiting in the lab after the Distortion World, which is what opens the three lake
 * caverns and the road to Sunyshore. Its own text asks for a dex count; the state it writes is what
 * the rest of the region reads.
 */
internal object SandgemTownLab_OnFrame_ReturnedFromDistortionWorld : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_EXITED_DISTORTION_WORLD_STATE) == 2) {
      ctx.setVar(SinnohVars.VAR_EXITED_DISTORTION_WORLD_STATE, 3)
    }
    ctx.sayNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_YouReallyHaveDoneIt)
    ctx.moveNpc(COUNTERPART, MovementStep.FACE_LEFT)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) SandgemTownPokemonResearchLab.SandgemTownLab_Text_LucasGladToSeeYouSafe
        else SandgemTownPokemonResearchLab.SandgemTownLab_Text_DawnGladToSeeYouSafe)
    ctx.sayNpc(PROF_ROWAN, SandgemTownPokemonResearchLab.SandgemTownLab_Text_ObtainSunyshoresBadge)

    ctx.setFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_COLLECTOR)
    ctx.setVar(SinnohVars.VAR_VALOR_LAKEFRONT_BLOCK_SUNYSHORE_STATE, 1)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VERITY_CAVERN_MESPRIT)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALOR_CAVERN_AZELF)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ACUITY_CAVERN_UXIE)
    ctx.setVar(SinnohVars.VAR_SANDGEM_TOWN_LAB_STATE, 3)
  }
}

/** `SandgemTownLab_SetVarIfArrivedInSunyshoreCity`, which both assistants ask as well. */
private fun arrivedInSunyshore(ctx: ScriptContext): Boolean =
    ctx.getVar(SinnohVars.VAR_SANDGEM_TOWN_LAB_STATE) == 3 &&
        !ctx.isFlagSet(SinnohFlags.FLAG_FIRST_ARRIVAL_SUNYSHORE_CITY)

/** The counterpart's father, whose middle branch is the national dex. */
internal object SandgemTownLab_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          when {
            arrivedInSunyshore(ctx) ->
                SandgemTownPokemonResearchLab.SandgemTownLab_Text_StunnedByGreatness
            ctx.isNationalDexEnabled() ->
                SandgemTownPokemonResearchLab.SandgemTownLab_Text_YouveBeenGreatForResearch
            else -> SandgemTownPokemonResearchLab.SandgemTownLab_Text_ImCounterpartsFather
          })
}

internal object SandgemTownLab_ScientistF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          when {
            arrivedInSunyshore(ctx) ->
                SandgemTownPokemonResearchLab.SandgemTownLab_Text_GaveMeShivers
            ctx.isNationalDexEnabled() ->
                SandgemTownPokemonResearchLab.SandgemTownLab_Text_StudyingPokedexSystems
            else -> SandgemTownPokemonResearchLab.SandgemTownLab_Text_HonorToBeAnAssistant
          })
}

/** `End` and nothing else: a slot the map's object table points at and the decomp left empty. */
internal object SandgemTownLab_Dummy4 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object SandgemTownLab_Dummy7 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object SandgemTownLab_BookshelfAdventureRuleNo1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SandgemTownPokemonResearchLab.SandgemTownLab_Text_AdventureRuleNo1)
}

internal object SandgemTownLab_BookshelfAdventureRuleNo2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SandgemTownPokemonResearchLab.SandgemTownLab_Text_AdventureRuleNo2)
}

internal object SandgemTownLab_BookshelfBooks : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SandgemTownPokemonResearchLab.SandgemTownLab_Text_CrammedFullOfBooks)
}

internal object SandgemTownLab_BookshelfReferenceMaterial : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SandgemTownPokemonResearchLab.SandgemTownLab_Text_ReferenceMaterial)
}

internal object SandgemTownLab_PC : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SandgemTownPokemonResearchLab.SandgemTownLab_Text_PlayerCheckedThePC)
}

internal object SandgemTownLab_ResearchMaterials_Unused : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SandgemTownPokemonResearchLab.SandgemTownLab_Text_ResearchMaterialsTuckedAway)
}

internal object SandgemTownLab_Refrigerator : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SandgemTownPokemonResearchLab.SandgemTownLab_Text_FilledWithTastySweets)
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN_POKEMON_RESEARCH_LAB`, keyed `region:bank:map:id`. */
internal val SandgemTownPokemonResearchLabScripts: Map<String, Script> =
    mapOf(
        "3:1:166:1" to SandgemTownLab_OnTransition,
        "3:1:166:2" to SandgemTownLab_OnFrame_GetPokedex,
        "3:1:166:3" to SandgemTownLab_ProfRowan,
        "3:1:166:4" to SandgemTownLab_Dummy4,
        "3:1:166:5" to SandgemTownLab_ScientistM,
        "3:1:166:6" to SandgemTownLab_ScientistF,
        "3:1:166:7" to SandgemTownLab_Dummy7,
        "3:1:166:8" to SandgemTownLab_BookshelfAdventureRuleNo1,
        "3:1:166:9" to SandgemTownLab_BookshelfAdventureRuleNo2,
        "3:1:166:10" to SandgemTownLab_BookshelfBooks,
        "3:1:166:11" to SandgemTownLab_BookshelfReferenceMaterial,
        "3:1:166:12" to SandgemTownLab_PC,
        "3:1:166:13" to SandgemTownLab_ResearchMaterials_Unused,
        "3:1:166:14" to SandgemTownLab_Refrigerator,
        "3:1:166:15" to SandgemTownLab_OnFrame_ReturnedFromDistortionWorld,
    )

/** `LOCALID_PROF_ROWAN` and `LOCALID_COUNTERPART`. */
private const val PROF_ROWAN = 0

private const val COUNTERPART = 3
