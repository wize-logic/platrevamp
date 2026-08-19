package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHqControlRoom
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Saturn's post-free placement is SetObjectEventPos. The containment-unit overlay is the client's.
 */
internal object GalacticHQControlRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_FREED_GALACTIC_HQ_POKEMON)) {
      ctx.repositionNpc(SATURN, SATURN_AFTER_X, SATURN_AFTER_Y)
    }
  }
}

internal object GalacticHQControlRoom_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object GalacticHQControlRoom_Saturn : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_FREED_GALACTIC_HQ_POKEMON)) {
      ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_BossCraftedRedChain)
      return
    }
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_GALACTIC_HQ_CONTROL_ROOM_SATURN)) {
      ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_PressButtonAndFreePokemon)
      return
    }
    ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_SaturnIntro)
    if (ctx.trainerBattle(SATURN_TRAINER) != BattleResult.VICTORY) return
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_GALACTIC_HQ_CONTROL_ROOM_SATURN)
    ctx.setVar(SinnohVars.VAR_GALACTIC_HQ_CONTROL_ROOM_STATE, 1)
    ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_WhatMakesYouSoTough)
    when (ctx.facingDirection) {
      Direction.UP -> ctx.moveNpc(SATURN, MovementStep.WALK_RIGHT, MovementStep.FACE_DOWN)
      Direction.LEFT -> ctx.moveNpc(SATURN, MovementStep.WALK_DOWN, MovementStep.FACE_UP)
      else -> ctx.moveNpc(SATURN, MovementStep.WALK_RIGHT, MovementStep.FACE_LEFT)
    }
  }
}

internal object GalacticHQControlRoom_MachineUxie : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_FREED_GALACTIC_HQ_POKEMON))
              GalacticHqControlRoom.GalacticHQControlRoom_Text_UxieWasSealedInside
          else GalacticHqControlRoom.GalacticHQControlRoom_Text_UxieIsSealedInside)
}

internal object GalacticHQControlRoom_MachineMesprit : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_FREED_GALACTIC_HQ_POKEMON))
              GalacticHqControlRoom.GalacticHQControlRoom_Text_MespritWasSealedInside
          else GalacticHqControlRoom.GalacticHQControlRoom_Text_MespritIsSealedInside)
}

internal object GalacticHQControlRoom_MachineAzelf : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_FREED_GALACTIC_HQ_POKEMON))
              GalacticHqControlRoom.GalacticHQControlRoom_Text_AzelfWasSealedInside
          else GalacticHqControlRoom.GalacticHQControlRoom_Text_AzelfIsSealedInside)
}

internal object GalacticHQControlRoom_Dummy7 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object GalacticHQControlRoom_Dummy8 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object GalacticHQControlRoom_Dummy9 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * The lake-guardian flicker and the containment overlay are the client's. The words, the hide
 * flags, and the walk off still land.
 */
internal object GalacticHQControlRoom_Button : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_FREED_GALACTIC_HQ_POKEMON)) {
      ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_AlreadyPressedButton)
      return
    }
    if (!ctx.askYesNo(GalacticHqControlRoom.GalacticHQControlRoom_Text_AskPressButton)) return
    ctx.setVar(SinnohVars.VAR_GALACTIC_HQ_CONTROL_ROOM_STATE, 0)
    ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_PlayerPressedButton)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_MT_CORONET_1F_NORTH_ROOM_1_GRUNT_F)
    ctx.setFlag(SinnohFlags.FLAG_FREED_GALACTIC_HQ_POKEMON)
    ctx.moveNpcs(
        MESPRIT to listOf(MovementStep.WALK_DOWN, MovementStep.WALK_DOWN),
        AZELF to listOf(MovementStep.WALK_DOWN, MovementStep.WALK_DOWN),
        UXIE to listOf(MovementStep.WALK_DOWN, MovementStep.WALK_DOWN),
    )
    ctx.removeNpc(MESPRIT)
    ctx.removeNpc(AZELF)
    ctx.removeNpc(UXIE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_CONTROL_ROOM_LAKE_GUARDIANS)
    when (ctx.facingDirection) {
      Direction.LEFT ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.FACE_DOWN),
              SATURN to listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
          )
      else ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.FACE_RIGHT),
              SATURN to listOf(MovementStep.DELAY_8, MovementStep.FACE_LEFT),
          )
    }
    ctx.sayNpc(SATURN, GalacticHqControlRoom.GalacticHQControlRoom_Text_BossCraftedRedChain)
    ctx.removeNpc(SATURN)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_MT_CORONET_2F_CAVE_PAINTING)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_MT_CORONET_2F_CAVE_PAINTING_SHARDS)
    ctx.setVar(SinnohVars.VAR_MT_CORONET_2F_STATE, 1)
  }
}

internal object GalacticHQControlRoom_Uxie : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_UxieIsSealedInside)
}

internal object GalacticHQControlRoom_Mesprit : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_MespritIsSealedInside)
}

internal object GalacticHQControlRoom_Azelf : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_AzelfIsSealedInside)
}

internal object GalacticHQControlRoom_CoordEvent_Saturn : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(SATURN, MovementStep.FACE_DOWN)
    ctx.sayNpc(SATURN, GalacticHqControlRoom.GalacticHQControlRoom_Text_PressButtonAndFreePokemon2)
    ctx.moveSelf(MovementStep.WALK_UP)
  }
}

internal object GalacticHQControlRoom_Charon : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_GALACTIC_HQ_CONTROL_ROOM_SATURN)) {
      ctx.say(GalacticHqControlRoom.GalacticHQControlRoom_Text_PerhapsAnotherOption)
      return
    }
    ctx.moveNpc(CHARON, MovementStep.FACE_UP)
    ctx.sayNpc(CHARON, GalacticHqControlRoom.GalacticHQControlRoom_Text_WhereWouldTheyGo)
    ctx.moveNpc(SATURN, MovementStep.FACE_LEFT)
    ctx.sayNpc(SATURN, GalacticHqControlRoom.GalacticHQControlRoom_Text_WhatAreYouSaying)
    ctx.sayNpc(CHARON, GalacticHqControlRoom.GalacticHQControlRoom_Text_ILookForwardToPlan)
    ctx.moveNpc(SATURN, MovementStep.FACE_UP)
    ctx.sayNpc(SATURN, GalacticHqControlRoom.GalacticHQControlRoom_Text_BossCanDoWithoutSupport)
  }
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_CONTROL_ROOM`, keyed `region:bank:map:id`. */
internal val GalacticHqControlRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:238:1" to GalacticHQControlRoom_OnTransition,
        "3:1:238:2" to GalacticHQControlRoom_OnResume,
        "3:1:238:3" to GalacticHQControlRoom_Saturn,
        "3:1:238:4" to GalacticHQControlRoom_MachineUxie,
        "3:1:238:5" to GalacticHQControlRoom_MachineMesprit,
        "3:1:238:6" to GalacticHQControlRoom_MachineAzelf,
        "3:1:238:7" to GalacticHQControlRoom_Dummy7,
        "3:1:238:8" to GalacticHQControlRoom_Dummy8,
        "3:1:238:9" to GalacticHQControlRoom_Dummy9,
        "3:1:238:10" to GalacticHQControlRoom_Button,
        "3:1:238:11" to GalacticHQControlRoom_Uxie,
        "3:1:238:12" to GalacticHQControlRoom_Mesprit,
        "3:1:238:13" to GalacticHQControlRoom_Azelf,
        "3:1:238:14" to GalacticHQControlRoom_CoordEvent_Saturn,
        "3:1:238:15" to GalacticHQControlRoom_Charon,
    )

private const val SATURN = 0
private const val AZELF = 1
private const val MESPRIT = 2
private const val UXIE = 3
private const val CHARON = 4
private const val SATURN_AFTER_X = 9
private const val SATURN_AFTER_Y = 6
private const val SATURN_TRAINER = 409
