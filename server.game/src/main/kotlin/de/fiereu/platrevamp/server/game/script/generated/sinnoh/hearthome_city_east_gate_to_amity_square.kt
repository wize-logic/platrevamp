package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCityEastGateToAmitySquare
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object HearthomeCityEastGateToAmitySquare_HearthomeCityEastGateToAmitySquare_Receptionist :
    Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityEastGateToAmitySquare.TakeCutePokemonForAStroll)
}

internal object HearthomeCityEastGateToAmitySquare_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityEastGateToAmitySquare.TheyRefusedEntryToMyPokemon)
}

/**
 * Not ported yet. Decomp `HearthomeCityEastGateToAmitySquare_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_AMITY_SQUARE_WATCH, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, HearthomeCityEastGateToAmitySquare_HideReporter
 * ClearFlag FLAG_HIDE_HEARTHOME_CITY_GATE_TO_AMITY_SQUARE_REPORTER
 * End
 * ```
 */
internal object HearthomeCityEastGateToAmitySquare_HearthomeCityEastGateToAmitySquare_OnTransition :
    Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityEastGateToAmitySquare_OnTransition")
}

/**
 * Script ids on `MAP_HEADER_HEARTHOME_CITY_EAST_GATE_TO_AMITY_SQUARE`, keyed `region:bank:map:id`.
 */
internal val HearthomeCityEastGateToAmitySquareScripts: Map<String, Script> =
    mapOf(
        "3:0:108:1" to
            HearthomeCityEastGateToAmitySquare_HearthomeCityEastGateToAmitySquare_Receptionist,
        "3:0:108:2" to HearthomeCityEastGateToAmitySquare_BlackBelt,
        "3:0:108:3" to
            HearthomeCityEastGateToAmitySquare_HearthomeCityEastGateToAmitySquare_OnTransition,
    )
