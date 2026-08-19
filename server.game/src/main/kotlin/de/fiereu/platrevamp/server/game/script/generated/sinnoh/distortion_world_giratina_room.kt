package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.DistortionWorldGiratinaRoom
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object DistortionWorldGiratinaRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object DistortionWorldGiratinaRoom_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)) return
    ctx.setVar(
        SinnohVars.VAR_DISTORTION_WORLD_PROGRESS, DistortionWorld.PROGRESS_BATTLED_GIRATINA)
  }
}

internal object DistortionWorldGiratinaRoom_Portal : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(DistortionWorldGiratinaRoom.LeapIntoPortal)) return
    ctx.say(DistortionWorldGiratinaRoom.PlayerLeaptIntoPortal)
    ctx.setVar(SinnohVars.VAR_EXITED_DISTORTION_WORLD_STATE, 1)
    ctx.warp(
        DistortionWorld.REGION,
        DistortionWorld.SENDOFF_BANK,
        DistortionWorld.SENDOFF_MAP,
        SENDOFF_ENTRY_X,
        SENDOFF_ENTRY_Y,
        DistortionWorld.SOUTH,
    )
  }
}

internal object DistortionWorldGiratinaRoom_CoordEvent_WarpToB7F : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.warp(
        DistortionWorld.REGION,
        DistortionWorld.FLOOR_BANK,
        DistortionWorld.FLOOR_B7F,
        B7F_RETURN_X,
        B7F_RETURN_Y,
        DistortionWorld.SOUTH,
    )
  }
}

/**
 * Giratina. The decomp's `StartGiratinaOriginBattle` can be caught or fled; this
 * side has one story battle, so a win is a defeat and catch/flee are not
 * offered. Cyrus and Cynthia arriving are DistWorld objects. The camera pan
 * south onto Cyrus after the fight is refused (`SCRIPTS.md`).
 */
internal object DistortionWorldGiratinaRoom_Giratina : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(DistortionWorldGiratinaRoom.GiratinaCryGiygogagohgwooh)
    ctx.setFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
    val result =
        ctx.battle(DistortionWorld.GIRATINA_SPECIES, DistortionWorld.GIRATINA_LEVEL)
    ctx.clearFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
    if (result != BattleResult.VICTORY) return
    ctx.setVar(
        SinnohVars.VAR_DISTORTION_WORLD_PROGRESS, DistortionWorld.PROGRESS_BATTLED_GIRATINA)
    ctx.say(DistortionWorldGiratinaRoom.GiratinaUnderstoodUs)
    ctx.say(DistortionWorldGiratinaRoom.ThatPokemonWasDefeated)
    ctx.say(DistortionWorldGiratinaRoom.NewWorldCantBeMade)
    ctx.say(DistortionWorldGiratinaRoom.PokemonUniteUs)
    ctx.say(DistortionWorldGiratinaRoom.BigSilence)
    ctx.say(DistortionWorldGiratinaRoom.EnoughBlathering)
    ctx.say(DistortionWorldGiratinaRoom.WeCanFeelJoy)
    ctx.say(DistortionWorldGiratinaRoom.LetsGoBackHome)
  }
}

internal object DistortionWorldGiratinaRoom_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(DistortionWorldGiratinaRoom.LetsGoBackHome)
}

internal object DistortionWorldGiratinaRoom_CoordEvent_FirstShadow : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(DistortionWorldGiratinaRoom.GiratinaCryGiygogagogwoh)
}

internal object DistortionWorldGiratinaRoom_CoordEvent_GiratinaArrival : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(DistortionWorldGiratinaRoom.GiratinaIsEyeingPlayer)
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_GIRATINA_ROOM`, keyed `region:bank:map:id`. */
internal val DistortionWorldGiratinaRoomScripts: Map<String, Script> =
    mapOf(
        "3:2:70:1" to DistortionWorldGiratinaRoom_OnTransition,
        "3:2:70:2" to DistortionWorldGiratinaRoom_OnLoad,
        "3:2:70:3" to DistortionWorldGiratinaRoom_Portal,
        "3:2:70:4" to DistortionWorldGiratinaRoom_CoordEvent_WarpToB7F,
        "3:2:70:5" to DistortionWorldGiratinaRoom_Giratina,
        "3:2:70:6" to DistortionWorldGiratinaRoom_Cynthia,
        "3:2:70:7" to DistortionWorldGiratinaRoom_CoordEvent_FirstShadow,
        "3:2:70:8" to DistortionWorldGiratinaRoom_CoordEvent_GiratinaArrival,
    )

private const val SENDOFF_ENTRY_X = 32
private const val SENDOFF_ENTRY_Y = 17
private const val B7F_RETURN_X = 89
private const val B7F_RETURN_Y = 57
