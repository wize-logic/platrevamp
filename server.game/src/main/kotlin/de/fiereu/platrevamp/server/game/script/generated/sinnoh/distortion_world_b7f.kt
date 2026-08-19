package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.DistortionWorldB7f
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object DistortionWorldB7F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object DistortionWorldB7F_CoordEvent_WarpToGiratinaRoom : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.warp(
        DistortionWorld.REGION,
        DistortionWorld.FLOOR_BANK,
        DistortionWorld.FLOOR_GIRATINA_ROOM,
        GIRATINA_ROOM_ENTRY_X,
        GIRATINA_ROOM_ENTRY_Y,
        DistortionWorld.NORTH,
    )
  }
}

internal object DistortionWorldB7F_OnFrame_FirstEntry : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.DELAY_16, MovementStep.FACE_UP)
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_GiratinaIsUpAhead)
    ctx.setVar(SinnohVars.VAR_DISTORTION_WORLD_PROGRESS, DistortionWorld.PROGRESS_ENTERED_B7F)
  }
}

internal object DistortionWorldB7F_CoordEvent_CynthiaCyrus : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_YouWereAlreadyHere)
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_WhyChangeTheWorld)
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_ThatIsMyJustice)
  }
}

/**
 * Cyrus. His DistWorld object is not a map npc, so the leave-walk is the
 * overlay's. A loss returns the way every other trainer scene does; the decomp
 * blacks out and sets `DIST_WORLD_PROGRESS_LISTENED_TO_CYNTHIA_CYRUS`.
 */
internal object DistortionWorldB7F_Cyrus : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_IWontLose)
    if (ctx.trainerBattle(DistortionWorld.CYRUS_TRAINER) != BattleResult.VICTORY) return
    ctx.setVar(SinnohVars.VAR_DISTORTION_WORLD_PROGRESS, DistortionWorld.PROGRESS_WON_CYRUS_BATTLE)
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_YoullDestroyThisWorld)
    if (ctx.playerX != CYRUS_LEAVE_X) ctx.moveSelf(MovementStep.WALK_RIGHT, MovementStep.FACE_LEFT)
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_DontBelieveHisLies)
    ctx.healParty()
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_CynthiaFullyHealedPokemon)
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_LetsGoMeetGiratina)
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_GiratinaIsEnraged)
  }
}

internal object DistortionWorldB7F_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_DISTORTION_WORLD_PROGRESS) >=
        DistortionWorld.PROGRESS_WON_CYRUS_BATTLE) {
      ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_YourBondIsStrong)
      return
    }
    ctx.say(DistortionWorldB7f.DistortionWorldB7F_Text_ThatsNoJustice)
  }
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_B7F`, keyed `region:bank:map:id`. */
internal val DistortionWorldB7fScripts: Map<String, Script> =
    mapOf(
        "3:2:69:1" to DistortionWorldB7F_OnTransition,
        "3:2:69:2" to DistortionWorldB7F_CoordEvent_WarpToGiratinaRoom,
        "3:2:69:3" to DistortionWorldB7F_OnFrame_FirstEntry,
        "3:2:69:4" to DistortionWorldB7F_CoordEvent_CynthiaCyrus,
        "3:2:69:5" to DistortionWorldB7F_Cyrus,
        "3:2:69:6" to DistortionWorldB7F_Cynthia,
    )

private const val GIRATINA_ROOM_ENTRY_X = 15
private const val GIRATINA_ROOM_ENTRY_Y = 25
private const val CYRUS_LEAVE_X = 86
