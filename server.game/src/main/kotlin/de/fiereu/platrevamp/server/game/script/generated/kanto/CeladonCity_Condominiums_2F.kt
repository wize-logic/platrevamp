package de.fiereu.platrevamp.server.game.script.generated.kanto

import de.fiereu.platrevamp.dialog.generated.kanto.CeladonCity_Condominiums_2F
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp body:
 * ```
 * lock
 * faceplayer
 * famechecker FAMECHECKER_ERIKA, 5
 * textcolor NPC_TEXT_COLOR_NEUTRAL
 * msgbox PokemonJournal_Text_SpecialFeatureErika
 * release
 * end
 * ```
 */
internal object CeladonCity_Condominiums_2F_EventScript_PokemonJournalErika : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port CeladonCity_Condominiums_2F_EventScript_PokemonJournalErika")
}

internal object CeladonCity_Condominiums_2F_EventScript_MeetingRoomSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(CeladonCity_Condominiums_2F.GameFreakMeetingRoom)
}

internal val CeladonCity_Condominiums_2FScripts: Map<String, Script> =
    mapOf(
        "CeladonCity_Condominiums_2F_EventScript_PokemonJournalErika" to
            CeladonCity_Condominiums_2F_EventScript_PokemonJournalErika,
        "CeladonCity_Condominiums_2F_EventScript_MeetingRoomSign" to
            CeladonCity_Condominiums_2F_EventScript_MeetingRoomSign,
    )
