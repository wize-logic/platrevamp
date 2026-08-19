package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCitySouthwestHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PastoriaCitySouthwestHouse_PokemonBreederF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_RECEIVED_PASTORIA_CITY_SOUTHWEST_HOUSE_RANDOM_BERRY, PastoriaCitySouthwestHouse_PlantingIsGood
 * Message PastoriaCitySouthwestHouse_Text_PlantThisBerry
 * GetRandom VAR_0x8004, 17
 * AddVar VAR_0x8004, ITEM_OCCA_BERRY / * Random type berry * /
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, PastoriaCitySouthwestHouse_BagIsFull
 * SetFlag FLAG_DAILY_RECEIVED_PASTORIA_CITY_SOUTHWEST_HOUSE_RANDOM_BERRY
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object PastoriaCitySouthwestHouse_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PastoriaCitySouthwestHouse_PokemonBreederF")
}

internal object PastoriaCitySouthwestHouse_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCitySouthwestHouse.SisterGathersBerries)
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_SOUTHWEST_HOUSE`, keyed `region:bank:map:id`. */
internal val PastoriaCitySouthwestHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:127:1" to PastoriaCitySouthwestHouse_PokemonBreederF,
        "3:0:127:2" to PastoriaCitySouthwestHouse_Twin,
    )
