package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SandgemTownPokecenter2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SandgemTownPokecenter2F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SandgemTownPokecenter2f.SandgemTownPokecenter2F_Text_WhatWillGetPeopleLaughing)
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val SandgemTownPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:1:165:1" to SandgemTownPokecenter2F_Lass,
    )
