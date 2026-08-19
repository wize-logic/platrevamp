package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCityNorthwestHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object VeilstoneCityNorthwestHouse_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneCityNorthwestHouse.MtCoronetPartedSinnoh)
}

internal object VeilstoneCityNorthwestHouse_OldWoman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneCityNorthwestHouse.PokemonAppearInManyGuises)
}

/**
 * Not ported yet. Decomp `VeilstoneCityNorthwestHouse_Buneary`:
 * ```
 * PokemonCryAndMessage SPECIES_BUNEARY, VeilstoneCityNorthwestHouse_Text_BunearyCry
 * End
 * ```
 */
internal object VeilstoneCityNorthwestHouse_Buneary : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCityNorthwestHouse_Buneary")
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_NORTHWEST_HOUSE`, keyed `region:bank:map:id`. */
internal val VeilstoneCityNorthwestHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:146:1" to VeilstoneCityNorthwestHouse_AceTrainerF,
        "3:0:146:2" to VeilstoneCityNorthwestHouse_OldWoman,
        "3:0:146:3" to VeilstoneCityNorthwestHouse_Buneary,
    )
