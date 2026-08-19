package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHq3f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object GalacticHQ3F_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHq3f.GalacticHQ3F_Text_DoorsOpenWithSpecialKey)
}

internal object GalacticHQ3F_Door : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.hasItem(Items.GALACTIC_KEY)) {
      ctx.say(GalacticHq3f.GalacticHQ3F_Text_DoorIsLocked)
      return
    }
    if (!ctx.askYesNo(GalacticHq3f.GalacticHQ3F_Text_UseGalacticKey)) return
    ctx.say(GalacticHq3f.GalacticHQ3F_Text_DoorOpened)
    ctx.moveNpcs(
        DOOR_WEST to listOf(MovementStep.FAST_LEFT),
        DOOR_EAST to listOf(MovementStep.FAST_RIGHT),
    )
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_3F_DOOR)
    ctx.removeNpc(DOOR_WEST)
    ctx.removeNpc(DOOR_EAST)
  }
}

internal object GalacticHQ3F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GalacticHq3f.GalacticHQ3F_Text_TeamGalacticCredo)
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_3F`, keyed `region:bank:map:id`. */
internal val GalacticHq3fScripts: Map<String, Script> =
    mapOf(
        "3:1:51:1" to GalacticHQ3F_GruntM,
        "3:1:51:2" to GalacticHQ3F_Door,
        "3:1:51:3" to GalacticHQ3F_BgSign,
    )

private const val DOOR_WEST = 5
private const val DOOR_EAST = 6
