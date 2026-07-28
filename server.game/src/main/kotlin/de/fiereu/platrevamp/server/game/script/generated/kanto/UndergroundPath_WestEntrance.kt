package de.fiereu.platrevamp.server.game.script.generated.kanto

import de.fiereu.platrevamp.dialog.generated.kanto.UndergroundPath_WestEntrance
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object UndergroundPath_WestEntrance_EventScript_BaldingMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UndergroundPath_WestEntrance.SleepyMonNearCeladon)
}

internal val UndergroundPath_WestEntranceScripts: Map<String, Script> =
    mapOf(
        "UndergroundPath_WestEntrance_EventScript_BaldingMan" to
            UndergroundPath_WestEntrance_EventScript_BaldingMan,
    )
