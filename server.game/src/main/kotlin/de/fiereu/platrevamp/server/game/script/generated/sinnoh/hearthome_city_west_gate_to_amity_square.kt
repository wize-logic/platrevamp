package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCityWestGateToAmitySquare
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object HearthomeCityEastGateToAmitySquare_Receptionist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityWestGateToAmitySquare.GoForAStrollWithCutePokemon)
}

internal object HearthomeCityEastGateToAmitySquare_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityWestGateToAmitySquare.MyPikachuSeemsDelighted)
}

/**
 * Not ported yet. Decomp `HearthomeCityEastGateToAmitySquare_Pikachu`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, HearthomeCityWestGateToAmitySquare_Text_PikachuCryPikappi
 * End
 * ```
 */
internal object HearthomeCityEastGateToAmitySquare_Pikachu : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityEastGateToAmitySquare_Pikachu")
}

/**
 * Not ported yet. Decomp `HearthomeCityEastGateToAmitySquare_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_AMITY_SQUARE_WATCH, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, 0, HearthomeCityEastGateToAmitySquare_HideReporter
 * ClearFlag FLAG_HIDE_HEARTHOME_CITY_GATE_TO_AMITY_SQUARE_REPORTER
 * End
 * ```
 */
internal object HearthomeCityEastGateToAmitySquare_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityEastGateToAmitySquare_OnTransition")
}

/**
 * Script ids on `MAP_HEADER_HEARTHOME_CITY_WEST_GATE_TO_AMITY_SQUARE`, keyed `region:bank:map:id`.
 */
internal val HearthomeCityWestGateToAmitySquareScripts: Map<String, Script> =
    mapOf(
        "3:0:107:1" to HearthomeCityEastGateToAmitySquare_Receptionist,
        "3:0:107:2" to HearthomeCityEastGateToAmitySquare_Beauty,
        "3:0:107:3" to HearthomeCityEastGateToAmitySquare_Pikachu,
        "3:0:107:4" to HearthomeCityEastGateToAmitySquare_OnTransition,
    )
