package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CanalaveLibrary3f
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** Counterpart Dawn/Lucas graphics are an object-event gfx var this server does not write. */
internal object CanalaveLibrary3F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Rowan assigns the lakes, then the explosion. The free-camera pan and the TV
 * overlay are refused (`SCRIPTS.md`); the words and the story vars still land.
 */
internal object CanalaveLibrary3F_OnFrame_Explosion : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sayNpc(RIVAL, CanalaveLibrary3f.CanalaveLibrary3F_Text_OverHere)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_DOWN) +
            List(2) { MovementStep.WALK_DOWN } +
            listOf(MovementStep.WALK_RIGHT, MovementStep.WALK_DOWN) +
            List(2) { MovementStep.WALK_RIGHT } +
            listOf(MovementStep.WALK_DOWN),
        RIVAL to
            listOf(MovementStep.WALK_DOWN) +
                List(2) { MovementStep.WALK_RIGHT } +
                listOf(
                    MovementStep.FACE_UP,
                    MovementStep.WALK_DOWN,
                    MovementStep.WALK_RIGHT,
                    MovementStep.WALK_DOWN) +
                List(3) { MovementStep.WALK_RIGHT } +
                listOf(MovementStep.WALK_DOWN),
    )
    ctx.sayNpc(RIVAL, CanalaveLibrary3f.CanalaveLibrary3F_Text_IllBeOuttahere)
    ctx.moveNpc(RIVAL, MovementStep.FAST_UP, MovementStep.FACE_DOWN)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_Ellipses)
    ctx.sayNpc(RIVAL, CanalaveLibrary3f.CanalaveLibrary3F_Text_OKIGetIt)
    ctx.moveNpc(RIVAL, MovementStep.WALK_DOWN)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_EveryonesHereFinally)
    ctx.moveNpc(PROF_ROWAN, MovementStep.WALK_RIGHT, MovementStep.FACE_DOWN)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_MoreIStudyMoreMysteries)
    ctx.moveNpc(PROF_ROWAN, MovementStep.WALK_LEFT, MovementStep.FACE_UP)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_HelpMeFindLakePokemon)
    ctx.sayNpc(RIVAL, CanalaveLibrary3f.CanalaveLibrary3F_Text_IDidntGetPokedex)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_BoltedFromLab)
    ctx.sayNpc(
        COUNTERPART,
        if (ctx.isFemale) CanalaveLibrary3f.CanalaveLibrary3F_Text_LucasYouBet
        else CanalaveLibrary3f.CanalaveLibrary3F_Text_DawnCountOnMe)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_InvestigateLakesIndividually)
    ctx.moveSelfAndNpcs(
        emptyList(),
        PROF_ROWAN to listOf(MovementStep.FACE_LEFT),
        COUNTERPART to listOf(MovementStep.FACE_RIGHT),
    )
    if (ctx.isFemale) {
      ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_LucasToLakeVerity)
      ctx.sayNpc(COUNTERPART, CanalaveLibrary3f.CanalaveLibrary3F_Text_LucasYesSir)
    } else {
      ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_DawnToLakeVerity)
      ctx.sayNpc(COUNTERPART, CanalaveLibrary3f.CanalaveLibrary3F_Text_DawnWillDo)
    }
    ctx.moveSelfAndNpcs(
        emptyList(),
        PROF_ROWAN to listOf(MovementStep.FACE_UP),
        COUNTERPART to listOf(MovementStep.FACE_UP),
    )
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_RivalToLakeAcuity)
    ctx.moveNpc(RIVAL, MovementStep.WALK_IN_PLACE_FAST_RIGHT)
    ctx.sayNpc(RIVAL, CanalaveLibrary3f.CanalaveLibrary3F_Text_YeahOfCourse)
    ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_ThatLeavesLakeValor)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_BigExplosion)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_AreYouUnharmed)
    ctx.sayNpc(RIVAL, CanalaveLibrary3f.CanalaveLibrary3F_Text_WhatWasThatAbout)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP),
        RIVAL to listOf(MovementStep.FAST_UP),
    )
    ctx.sayNpc(RIVAL, CanalaveLibrary3f.CanalaveLibrary3F_Text_NewsExplosion)
    ctx.moveNpc(RIVAL, MovementStep.FACE_DOWN)
    ctx.sayNpc(RIVAL, CanalaveLibrary3f.CanalaveLibrary3F_Text_TheySaidExplosion)
    ctx.moveSelf(MovementStep.FACE_DOWN)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_LetsGetOutside)
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.FACE_UP),
        COUNTERPART to
            listOf(MovementStep.WALK_LEFT) +
                List(5) { MovementStep.WALK_UP } +
                List(2) { MovementStep.WALK_LEFT } +
                List(2) { MovementStep.WALK_UP } +
                listOf(MovementStep.WALK_RIGHT, MovementStep.SET_INVISIBLE),
        RIVAL to
            List(4) { MovementStep.FAST_LEFT } +
                List(3) { MovementStep.FAST_UP } +
                listOf(MovementStep.FAST_RIGHT, MovementStep.SET_INVISIBLE),
        PROF_ROWAN to
            listOf(MovementStep.WALK_RIGHT) +
                List(4) { MovementStep.WALK_UP } +
                List(5) { MovementStep.WALK_LEFT } +
                List(3) { MovementStep.WALK_UP } +
                listOf(MovementStep.FACE_DOWN),
    )
    ctx.removeNpc(RIVAL)
    ctx.removeNpc(COUNTERPART)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_LIBRARY_RIVAL)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_LIBRARY_COUNTERPART)
    ctx.moveSelf(MovementStep.FACE_UP)
    ctx.sayNpc(PROF_ROWAN, CanalaveLibrary3f.CanalaveLibrary3F_Text_LeaveNowToo)
    ctx.moveNpc(PROF_ROWAN, MovementStep.WALK_RIGHT)
    ctx.removeNpc(PROF_ROWAN)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_CANALAVE_LIBRARY_ROWAN)
    ctx.setVar(SinnohVars.VAR_CANALAVE_CITY_STATE, 4)
    ctx.setVar(SinnohVars.VAR_CANALAVE_LIBRARY_STATE, 2)
    ctx.setFlag(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VALOR_LAKEFRONT_CAMERAMEN)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_PROF_ROWAN)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_COUNTERPART)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_CITY_RIVAL_BRIDGE)
  }
}

internal object CanalaveLibrary3F_ScientistF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED))
              CanalaveLibrary3f.CanalaveLibrary3F_Text_WasThatAnEarthquake
          else CanalaveLibrary3f.CanalaveLibrary3F_Text_BooksContainMemories)
}

internal object CanalaveLibrary3F_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_LAKE_VALOR_EXPLODED))
              CanalaveLibrary3f.CanalaveLibrary3F_Text_ImFeelingWobbly
          else CanalaveLibrary3f.CanalaveLibrary3F_Text_BookAlwaysCheckedOut)
}

internal object CanalaveLibrary3F_SinnohMyth : Script {
  override suspend fun run(ctx: ScriptContext) =
      readBook(
          ctx,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_AskReadSinnohMyth,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_SinnohMyth,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_PutSinnohMythBack)
}

internal object CanalaveLibrary3F_SinnohRegionsMythology : Script {
  override suspend fun run(ctx: ScriptContext) =
      readBook(
          ctx,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_AskReadSinnohRegionsMythology,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_SinnohRegionsMythology,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_PutSinnohRegionsMythologyBack)
}

internal object CanalaveLibrary3F_SinnohsMyth : Script {
  override suspend fun run(ctx: ScriptContext) =
      readBook(
          ctx,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_AskReadSinnohsMyth,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_SinnohsMyth,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_PutSinnohsMythBack)
}

internal object CanalaveLibrary3F_VeilstonesMyth : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(CanalaveLibrary3f.CanalaveLibrary3F_Text_AskReadVeilstonesMyth)) {
      ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_PutVeilstonesMythBack)
      return
    }
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_VeilstonesMyth1)
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_VeilstonesMyth2)
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_VeilstonesMyth3)
  }
}

internal object CanalaveLibrary3F_TheOriginalStory : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(CanalaveLibrary3f.CanalaveLibrary3F_Text_AskReadTheOriginalStory)) {
      ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_PutTheOriginalStoryBack)
      return
    }
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_TheOriginalStory1)
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_TheOriginalStory2)
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_TheOriginalStory3)
  }
}

internal object CanalaveLibrary3F_HorrificMyth : Script {
  override suspend fun run(ctx: ScriptContext) =
      readBook(
          ctx,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_AskReadHorrificMyth,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_HorrificMyth,
          CanalaveLibrary3f.CanalaveLibrary3F_Text_PutHorrificMythBack)
}

/**
 * The three folk stories are a list menu. There is no list menu, so all three are read out in
 * order, the same landing as the Trainers' School blackboard.
 */
internal object CanalaveLibrary3F_SinnohFolkStories : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_SinnohFolkStories)
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_SinnohFolkStory1)
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_SinnohFolkStory2)
    ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_SinnohFolkStory3)
  }
}

internal object CanalaveLibrary3F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(CanalaveLibrary3f.CanalaveLibrary3F_Text_ManyMythsAndLegends)
}

/** Script ids on `MAP_HEADER_CANALAVE_LIBRARY_3F`, keyed `region:bank:map:id`. */
internal val CanalaveLibrary3fScripts: Map<String, Script> =
    mapOf(
        "3:0:40:1" to CanalaveLibrary3F_OnTransition,
        "3:0:40:2" to CanalaveLibrary3F_OnFrame_Explosion,
        "3:0:40:3" to CanalaveLibrary3F_ScientistF,
        "3:0:40:4" to CanalaveLibrary3F_Youngster,
        "3:0:40:5" to CanalaveLibrary3F_SinnohMyth,
        "3:0:40:6" to CanalaveLibrary3F_SinnohRegionsMythology,
        "3:0:40:7" to CanalaveLibrary3F_SinnohsMyth,
        "3:0:40:8" to CanalaveLibrary3F_VeilstonesMyth,
        "3:0:40:9" to CanalaveLibrary3F_TheOriginalStory,
        "3:0:40:10" to CanalaveLibrary3F_HorrificMyth,
        "3:0:40:11" to CanalaveLibrary3F_SinnohFolkStories,
        "3:0:40:12" to CanalaveLibrary3F_BgSign,
    )

private const val PROF_ROWAN = 2
private const val COUNTERPART = 3
private const val RIVAL = 4

private suspend fun readBook(
    ctx: ScriptContext,
    ask: CanalaveLibrary3f,
    text: CanalaveLibrary3f,
    putBack: CanalaveLibrary3f,
) {
  if (!ctx.askYesNo(ask)) {
    ctx.sign(putBack)
    return
  }
  ctx.sign(text)
}
