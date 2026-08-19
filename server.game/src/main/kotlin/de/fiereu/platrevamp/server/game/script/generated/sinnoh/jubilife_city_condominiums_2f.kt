package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCityCondominiums2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCityCondominiums2F_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCityCondominiums2f.JubilifeCityCondominiums2F_Text_ILikeHowPokemonAttack)
}

internal object JubilifeCityCondominiums2F_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeCityCondominiums2f.JubilifeCityCondominiums2F_Text_DidYouBuyHealBalls)
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_CONDOMINIUMS_2F`, keyed `region:bank:map:id`. */
internal val JubilifeCityCondominiums2fScripts: Map<String, Script> =
    mapOf(
        "3:0:25:1" to JubilifeCityCondominiums2F_BugCatcher,
        "3:0:25:2" to JubilifeCityCondominiums2F_PokemonBreederM,
    )
