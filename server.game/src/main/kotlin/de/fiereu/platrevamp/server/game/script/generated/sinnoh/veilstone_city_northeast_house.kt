package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCityNortheastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneCityNortheastHouse_PokefanM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_VEILSTONE_CITY_NORTHEAST_HOUSE_PORYGON, VeilstoneCityNortheastHouse_GalacticsBuildingBugsMe
 * GoToIfSet FLAG_TALKED_TO_VEILSTONE_CITY_NORTHEAST_HOUSE_POKEFAN_M, VeilstoneCityNortheastHouse_CanYouTakePoryon
 * SetFlag FLAG_TALKED_TO_VEILSTONE_CITY_NORTHEAST_HOUSE_POKEFAN_M
 * Message VeilstoneCityNortheastHouse_Text_ImNoTrainerTakePorygon
 * GoTo VeilstoneCityNortheastHouse_AcceptPorygonYesNo
 * End
 * ```
 */
internal object VeilstoneCityNortheastHouse_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCityNortheastHouse_PokefanM")
}

internal object VeilstoneCityNortheastHouse_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneCityNortheastHouse.IDontUnderstandTheirIdea)
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_NORTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val VeilstoneCityNortheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:147:1" to VeilstoneCityNortheastHouse_PokefanM,
        "3:0:147:2" to VeilstoneCityNortheastHouse_PokefanF,
    )
