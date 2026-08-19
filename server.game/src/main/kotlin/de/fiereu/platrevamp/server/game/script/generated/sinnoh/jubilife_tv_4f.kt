package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeTv4f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeTV4F_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv4f.JubilifeTV4F_Text_YourExploitsAreFantastic)
}

internal object JubilifeTV4F_Receptionist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv4f.JubilifeTV4F_Text_TVNetworksMotto)
}

internal object JubilifeTV4F_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv4f.JubilifeTV4F_Text_ThemeSmilesAreDreamy)
}

/** Script ids on `MAP_HEADER_JUBILIFE_TV_4F`, keyed `region:bank:map:id`. */
internal val JubilifeTv4fScripts: Map<String, Script> =
    mapOf(
        "3:0:14:1" to JubilifeTV4F_MiddleAgedMan,
        "3:0:14:2" to JubilifeTV4F_Receptionist,
        "3:0:14:3" to JubilifeTV4F_PokemonBreederF,
    )
