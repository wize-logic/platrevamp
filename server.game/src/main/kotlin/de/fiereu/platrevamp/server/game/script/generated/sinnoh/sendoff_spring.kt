package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SendoffSpring
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Arrival from the Distortion World portal. `ScrCmd_2B5` is a map-name popup
 * this side does not have. Cynthia's look-around is a walk-in-place; the rest
 * is the decomp's flags and the Altered forme.
 */
internal object SendoffSpring_OnFrame_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setPartyGiratinaForm(DistortionWorld.FORM_ALTERED)
    ctx.sayNpc(LOCALID_CYNTHIA, SendoffSpring.ThisPlace)
    ctx.moveNpc(
        LOCALID_CYNTHIA,
        MovementStep.FACE_LEFT,
        MovementStep.DELAY_8,
        MovementStep.FACE_RIGHT,
        MovementStep.DELAY_8,
        MovementStep.FACE_UP,
    )
    ctx.moveSelf(MovementStep.FACE_LEFT)
    ctx.sayNpc(LOCALID_CYNTHIA, SendoffSpring.ItsTheSendoffSpring)
    ctx.moveNpc(LOCALID_CYNTHIA, MovementStep.FACE_RIGHT)
    ctx.sayNpc(LOCALID_CYNTHIA, SendoffSpring.YouShouldVisitProfRowan)
    ctx.setVar(SinnohVars.VAR_EXITED_DISTORTION_WORLD_STATE, 2)
    ctx.setVar(SinnohVars.VAR_SANDGEM_TOWN_LAB_STATE, 2)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_DISTORTED_TEAM_GALACTIC)
    ctx.clearFlag(SinnohFlags.FLAG_SPEAR_PILLAR_IS_DISTORTED)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_MT_CORONET_GALACTIC_GRUNTS)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_MT_CORONET_1F_NORTH_ROOM_1_GRUNT_F)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_MT_CORONET_2F_LOOKER)
    ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_GALACTIC_HQ_1F)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_1F_SATURN)
    ctx.setFlag(SinnohFlags.FLAG_GALACTIC_LEFT_LAKE_VALOR)
  }
}

internal object SendoffSpring_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_EXITED_DISTORTION_WORLD_STATE) >= 3) {
      ctx.say(SendoffSpring.IWishIBattledGiratina)
      return
    }
    ctx.say(SendoffSpring.GoTellProfRowan)
  }
}

internal object SendoffSpring_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_GIRATINA)) {
      ctx.clearFlag(SinnohFlags.FLAG_HIDE_TURNBACK_CAVE_GIRATINA_ROOM_ITEM)
    }
  }
}

/** Script ids on `MAP_HEADER_SENDOFF_SPRING`, keyed `region:bank:map:id`. */
internal val SendoffSpringScripts: Map<String, Script> =
    mapOf(
        "3:1:11:1" to SendoffSpring_OnFrame_Cynthia,
        "3:1:11:2" to SendoffSpring_Cynthia,
        "3:1:11:3" to SendoffSpring_OnTransition,
    )

private const val LOCALID_CYNTHIA = 0
