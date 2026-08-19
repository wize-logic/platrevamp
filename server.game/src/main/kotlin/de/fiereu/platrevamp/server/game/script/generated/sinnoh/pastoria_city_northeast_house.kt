package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityNortheastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PastoriaCityNortheastHouse_AceTrainerM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFirstNonEggInParty VAR_0x8000
 * GoToIfUnset FLAG_RECEIVED_PASTORIA_CITY_NORTHEAST_HOUSE_RED_SCARF, PastoriaCityNortheastHouse_ExaminePokemon
 * GoToIfUnset FLAG_RECEIVED_PASTORIA_CITY_NORTHEAST_HOUSE_BLUE_SCARF, PastoriaCityNortheastHouse_ExaminePokemon
 * GoToIfUnset FLAG_RECEIVED_PASTORIA_CITY_NORTHEAST_HOUSE_PINK_SCARF, PastoriaCityNortheastHouse_ExaminePokemon
 * GoToIfUnset FLAG_RECEIVED_PASTORIA_CITY_NORTHEAST_HOUSE_GREEN_SCARF, PastoriaCityNortheastHouse_ExaminePokemon
 * GoToIfUnset FLAG_RECEIVED_PASTORIA_CITY_NORTHEAST_HOUSE_YELLOW_SCARF, PastoriaCityNortheastHouse_ExaminePokemon
 * Message PastoriaCityNortheastHouse_Text_OutOfScarves
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object PastoriaCityNortheastHouse_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityNortheastHouse_AceTrainerM")
}

internal object PastoriaCityNortheastHouse_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityNortheastHouse.MyInLawIsMassageGirl)
}

/**
 * Not ported yet. Decomp `PastoriaCityNortheastHouse_Pachirisu`:
 * ```
 * PokemonCryAndMessage SPECIES_PACHIRISU, PastoriaCityNortheastHouse_Text_PachirisuCry
 * End
 * ```
 */
internal object PastoriaCityNortheastHouse_Pachirisu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityNortheastHouse_Pachirisu")
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_NORTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val PastoriaCityNortheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:131:1" to PastoriaCityNortheastHouse_AceTrainerM,
        "3:0:131:2" to PastoriaCityNortheastHouse_BattleGirl,
        "3:0:131:3" to PastoriaCityNortheastHouse_Pachirisu,
    )
