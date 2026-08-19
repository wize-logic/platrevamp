package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHqB2f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object GalacticHQB2F_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHqB2f.GalacticHQB2F_Text_ToGetIntoSpeech)
}

internal object GalacticHQB2F_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHqB2f.GalacticHQB2F_Text_FreeAllPokemon)
}

internal object GalacticHQB2F_Door : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.hasItem(Items.GALACTIC_KEY)) {
      ctx.say(GalacticHqB2f.GalacticHQB2F_Text_DoorIsLocked)
      return
    }
    if (!ctx.askYesNo(GalacticHqB2f.GalacticHQB2F_Text_UseGalacticKey)) return
    ctx.say(GalacticHqB2f.GalacticHQB2F_Text_DoorOpened)
    ctx.moveNpcs(
        DOOR_WEST to listOf(MovementStep.FAST_LEFT),
        DOOR_EAST to listOf(MovementStep.FAST_RIGHT),
    )
    ctx.setFlag(SinnohFlags.FLAG_HIDE_GALACTIC_HQ_B2F_DOOR)
    ctx.removeNpc(DOOR_WEST)
    ctx.removeNpc(DOOR_EAST)
  }
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_B2F`, keyed `region:bank:map:id`. */
internal val GalacticHqB2fScripts: Map<String, Script> =
    mapOf(
        "3:1:54:1" to GalacticHQB2F_GruntM,
        "3:1:54:2" to GalacticHQB2F_ScientistM,
        "3:1:54:3" to GalacticHQB2F_Door,
    )

private const val DOOR_WEST = 6
private const val DOOR_EAST = 7
