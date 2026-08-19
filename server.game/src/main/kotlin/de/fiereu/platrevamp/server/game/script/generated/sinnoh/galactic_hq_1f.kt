package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHq1f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object GalacticHQ1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_GALACTIC_HQ)
  }
}

internal object GalacticHQ1F_GruntF1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_GALACTIC_LEFT_LAKE_VALOR))
              GalacticHq1f.GalacticHQ1F_Text_WeHaveNoPlansNow
          else GalacticHq1f.GalacticHQ1F_Text_ThisIsGalacticVeilstoneBuilding)
}

internal object GalacticHQ1F_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_GALACTIC_LEFT_LAKE_VALOR))
              GalacticHq1f.GalacticHQ1F_Text_NothingLeftNow
          else GalacticHq1f.GalacticHQ1F_Text_WeWillTakeEverything)
}

internal object GalacticHQ1F_GruntF2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_GALACTIC_LEFT_LAKE_VALOR))
              GalacticHq1f.GalacticHQ1F_Text_IWonderWhereBossWent
          else GalacticHq1f.GalacticHQ1F_Text_YoureTooYoung)
}

internal object GalacticHQ1F_ScientistM1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_GALACTIC_LEFT_LAKE_VALOR))
              GalacticHq1f.GalacticHQ1F_Text_ThisIsWhereWeWork
          else GalacticHq1f.GalacticHQ1F_Text_GalacticConductsRnD)
}

internal object GalacticHQ1F_Door : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.hasItem(Items.GALACTIC_KEY)) {
      ctx.say(GalacticHq1f.GalacticHQ1F_Text_DoorIsLocked)
      return
    }
    if (!ctx.askYesNo(GalacticHq1f.GalacticHQ1F_Text_UseGalacticKey)) return
    ctx.say(GalacticHq1f.GalacticHQ1F_Text_TheDoorOpened)
    ctx.moveNpcs(
        DOOR_WEST to listOf(MovementStep.FAST_LEFT),
        DOOR_EAST to listOf(MovementStep.FAST_RIGHT),
    )
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_1F_DOOR)
    ctx.removeNpc(DOOR_WEST)
    ctx.removeNpc(DOOR_EAST)
  }
}

internal object GalacticHQ1F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHq1f.GalacticHQ1F_Text_TeamGalacticCredo)
}

internal object GalacticHQ1F_Saturn : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GalacticHq1f.GalacticHQ1F_Text_WhatToDo)
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_1F`, keyed `region:bank:map:id`. */
internal val GalacticHq1fScripts: Map<String, Script> =
    mapOf(
        "3:1:49:1" to GalacticHQ1F_OnTransition,
        "3:1:49:2" to GalacticHQ1F_GruntF1,
        "3:1:49:3" to GalacticHQ1F_GruntM,
        "3:1:49:4" to GalacticHQ1F_GruntF2,
        "3:1:49:5" to GalacticHQ1F_ScientistM1,
        "3:1:49:6" to GalacticHQ1F_Door,
        "3:1:49:7" to GalacticHQ1F_BgSign,
        "3:1:49:8" to GalacticHQ1F_Saturn,
    )

private const val DOOR_WEST = 5
private const val DOOR_EAST = 6
