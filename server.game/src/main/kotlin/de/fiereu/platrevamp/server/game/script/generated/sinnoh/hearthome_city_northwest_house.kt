package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityNorthwestHouse_Bebe`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_HEARTHOME_CITY_NORTHWEST_HOUSE_EEVEE, HearthomeCityNorthwestHouse_AlreadyReceivedEevee
 * GoToIfSet FLAG_MET_BEBE, HearthomeCityNorthwestHouse_SoDoYouWantEevee
 * SetFlag FLAG_MET_BEBE
 * Message HearthomeCityNorthwestHouse_Text_MyNamesBebeDoYouWantEevee
 * GoTo HearthomeCityNorthwestHouse_AcceptEeveeYesNoMenu
 * End
 * ```
 */
internal object HearthomeCityNorthwestHouse_Bebe : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityNorthwestHouse_Bebe")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_NORTHWEST_HOUSE`, keyed `region:bank:map:id`. */
internal val HearthomeCityNorthwestHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:115:1" to HearthomeCityNorthwestHouse_Bebe,
    )
