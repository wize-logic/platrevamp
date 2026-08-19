package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SpearPillarDistorted
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Arrival after Cyrus's warp. The free-camera pan, the Mesprit hide and the fade
 * are refused (`SCRIPTS.md`). Cynthia's words and the yes/no into the Distortion
 * World are ours. `DoDWWarp` is a fade application, not the warp; the warp is
 * [enterDistortionWorld].
 */
internal object SpearPillarDistorted_OnFrame_AfterWarp : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_DISTORTED_MESPRIT)
    ctx.repositionNpc(LOCALID_CYNTHIA, CYNTHIA_X, CYNTHIA_Y)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SPEAR_PILLAR_DISTORTED_CYNTHIA)
    ctx.showNpc(LOCALID_CYNTHIA)
    ctx.setVar(SinnohVars.VAR_SPEAR_PILLAR_DISTORTED_STATE, 2)
    ctx.moveNpc(LOCALID_CYNTHIA, *List(4) { MovementStep.WALK_UP }.toTypedArray())
    ctx.sayNpc(LOCALID_CYNTHIA, SpearPillarDistorted.No)
    ctx.removeNpc(LOCALID_MESPRIT)
    ctx.moveSelf(MovementStep.FACE_RIGHT)
    ctx.moveNpc(LOCALID_CYNTHIA, MovementStep.FACE_LEFT)
    ctx.sayNpc(LOCALID_CYNTHIA, SpearPillarDistorted.SorryITookSoLong)
    ctx.sayNpc(LOCALID_CYNTHIA, SpearPillarDistorted.WorldWillBeDestroyed)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_CONTROL_ROOM_CHARON)
    askEnterDistortionWorld(ctx)
  }
}

internal object SpearPillarDistorted_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) = askEnterDistortionWorld(ctx)
}

internal object SpearPillarDistorted_Jupiter : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SpearPillarDistorted.WhatWasIt)
}

internal object SpearPillarDistorted_Mars : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SpearPillarDistorted.WhereDidHeGo)
}

internal object SpearPillarDistorted_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SpearPillarDistorted.CanOnlyPanicAimlessly)
}

internal object SpearPillarDistorted_GruntF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SpearPillarDistorted.CanOnlyPanicAimlessly)
}

internal object SpearPillarDistorted_RiftDialga : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(SpearPillarDistorted.TimeEmanatesFromRift)
}

internal object SpearPillarDistorted_RiftPalkia : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(SpearPillarDistorted.SpaceEmanatesFromRift)
}

/** Script ids on `MAP_HEADER_SPEAR_PILLAR_DISTORTED`, keyed `region:bank:map:id`. */
internal val SpearPillarDistortedScripts: Map<String, Script> =
    mapOf(
        "3:0:221:1" to SpearPillarDistorted_OnFrame_AfterWarp,
        "3:0:221:2" to SpearPillarDistorted_Cynthia,
        "3:0:221:3" to SpearPillarDistorted_Jupiter,
        "3:0:221:4" to SpearPillarDistorted_Mars,
        "3:0:221:5" to SpearPillarDistorted_GruntM,
        "3:0:221:6" to SpearPillarDistorted_GruntF,
        "3:0:221:7" to SpearPillarDistorted_RiftDialga,
        "3:0:221:8" to SpearPillarDistorted_RiftPalkia,
    )

private suspend fun askEnterDistortionWorld(ctx: ScriptContext) {
  if (!ctx.askYesNoNpc(LOCALID_CYNTHIA, SpearPillarDistorted.AreYouReady)) {
    ctx.sayNpc(LOCALID_CYNTHIA, SpearPillarDistorted.IllWaitHere)
    return
  }
  ctx.sayNpc(LOCALID_CYNTHIA, SpearPillarDistorted.WeHaveToHurry)
  enterDistortionWorld(ctx)
}

/**
 * Origin forme, then Distortion World 1F. The decomp's `DoDWWarp` is a child
 * fade; the destination is this warp.
 */
private suspend fun enterDistortionWorld(ctx: ScriptContext) {
  ctx.setPartyGiratinaForm(DistortionWorld.FORM_ORIGIN)
  ctx.warp(
      DistortionWorld.REGION,
      DistortionWorld.FLOOR_BANK,
      DistortionWorld.FLOOR_1F,
      DW_1F_ENTRY_X,
      DW_1F_ENTRY_Y,
      DistortionWorld.SOUTH,
  )
}

private const val LOCALID_CYNTHIA = 0
private const val LOCALID_MESPRIT = 1
private const val CYNTHIA_X = 32
private const val CYNTHIA_Y = 34
private const val DW_1F_ENTRY_X = 55
private const val DW_1F_ENTRY_Y = 40
