package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.MtCoronet2f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object MtCoronet2F_CavePainting : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(MtCoronet2f.MtCoronet2F_Text_CavePaintingFromAncientTime)
}

internal object MtCoronet2F_CoordEvent_Looker : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setVar(SinnohVars.VAR_MT_CORONET_2F_STATE, 2)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_MT_CORONET_2F_LOOKER)
    ctx.showNpcAt(LOOKER, LOOKER_ENTER_X, LOOKER_ENTER_Y)
    ctx.moveNpc(
        LOOKER,
        MovementStep.FAST_LEFT,
        MovementStep.FAST_LEFT,
        MovementStep.FAST_LEFT,
        MovementStep.FAST_LEFT,
        MovementStep.DELAY_8,
        MovementStep.DELAY_8,
    )
    when (ctx.playerY) {
      PLAYER_NORTH_Y ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
              LOOKER to
                  listOf(
                      MovementStep.FAST_LEFT,
                      MovementStep.FAST_LEFT,
                      MovementStep.FAST_LEFT,
                      MovementStep.FAST_LEFT,
                      MovementStep.FAST_UP,
                      MovementStep.FACE_LEFT,
                  ),
          )
      PLAYER_SOUTH_Y ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
              LOOKER to
                  listOf(
                      MovementStep.FAST_LEFT,
                      MovementStep.FAST_LEFT,
                      MovementStep.FAST_LEFT,
                      MovementStep.FAST_LEFT,
                      MovementStep.FAST_DOWN,
                      MovementStep.FACE_LEFT,
                  ),
          )
      else ->
          ctx.moveSelfAndNpcs(
              listOf(MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.DELAY_8, MovementStep.FACE_RIGHT),
              LOOKER to List(4) { MovementStep.FAST_LEFT },
          )
    }
    ctx.sayNpc(LOOKER, MtCoronet2f.MtCoronet2F_Text_ObserveThatHole)
    ctx.moveNpc(LOOKER, MovementStep.FACE_DOWN)
    ctx.sayNpc(LOOKER, MtCoronet2f.MtCoronet2F_Text_AreYouEnoughToAdvance)
    ctx.moveNpc(LOOKER, MovementStep.FACE_LEFT)
    ctx.sayNpc(LOOKER, MtCoronet2f.MtCoronet2F_Text_YouAreFarSuperiorToMe)
    giveBlackFlute(ctx)
  }
}

internal object MtCoronet2F_Looker : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_MT_CORONET_2F_BLACK_FLUTE)) {
      ctx.say(MtCoronet2f.MtCoronet2F_Text_AllICanDoIsGiveThis)
      giveBlackFlute(ctx)
      return
    }
    ctx.say(MtCoronet2f.MtCoronet2F_Text_YouMustStopTeamGalactic)
  }
}

internal object MtCoronet2F_CavePaintingShards : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(MtCoronet2f.MtCoronet2F_Text_ShardsAreAllThatRemain)
}

private suspend fun giveBlackFlute(ctx: ScriptContext) {
  if (!ctx.giveItem(Items.BLACK_FLUTE)) {
    ctx.say(MtCoronet2f.MtCoronet2F_Text_YourBagItIsFull)
    return
  }
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_MT_CORONET_2F_BLACK_FLUTE)
  ctx.say(MtCoronet2f.MtCoronet2F_Text_YouMustStopTeamGalactic)
}

/** Script ids on `MAP_HEADER_MT_CORONET_2F`, keyed `region:bank:map:id`. */
internal val MtCoronet2fScripts: Map<String, Script> =
    mapOf(
        "3:0:208:1" to MtCoronet2F_CavePainting,
        "3:0:208:2" to MtCoronet2F_CoordEvent_Looker,
        "3:0:208:3" to MtCoronet2F_Looker,
        "3:0:208:4" to MtCoronet2F_CavePaintingShards,
    )

private const val LOOKER = 5
private const val LOOKER_ENTER_X = 20
private const val LOOKER_ENTER_Y = 25
private const val PLAYER_NORTH_Y = 24
private const val PLAYER_SOUTH_Y = 26
