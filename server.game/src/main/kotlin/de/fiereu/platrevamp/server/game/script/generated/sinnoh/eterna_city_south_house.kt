package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCitySouthHouse_ProfOak`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_CAUGHT_ROAMING_LEGENDARY_BIRDS, EternaCitySouthHouse_PokedexRatingsCheckOak2
 * Call EternaCitySouthHouse_CheckCaughtAllRoamingLegendaryBirds
 * GoToIfEq VAR_RESULT, TRUE, EternaCitySouthHouse_CaughtAllRoamingLegendaryBirds
 * GoToIfSet FLAG_ACTIVATED_ROAMING_LEGENDARY_BIRDS, EternaCitySouthHouse_TryReactivateRoamingLegendaryBirds
 * GoToIfSet FLAG_RECEIVED_ETERNA_CITY_SOUTH_HOUSE_UPGRADE, EternaCitySouthHouse_PokedexRatingsCheckOak
 * BufferPlayerName 0
 * Message EternaCitySouthHouse_Text_HowIsYourPokedex
 * CloseMessage
 * ApplyMovement LOCALID_PROF_OAK, EternaCitySouthHouse_Movement_EmoteExclamationMark
 * WaitMovement
 * Message EternaCitySouthHouse_Text_AcquaintanceSentSomething
 * SetVar VAR_0x8004, ITEM_UPGRADE
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, EternaCitySouthHouse_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_ETERNA_CITY_SOUTH_HOUSE_UPGRADE
 * Message EternaCitySouthHouse_Text_PokemonThatEvolvesTradingWithUpgrade
 * GoTo EternaCitySouthHouse_ActivateRoamingLegendaryBirds
 * End
 * ```
 */
internal object EternaCitySouthHouse_ProfOak : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCitySouthHouse_ProfOak")
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_SOUTH_HOUSE`, keyed `region:bank:map:id`. */
internal val EternaCitySouthHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:82:1" to EternaCitySouthHouse_ProfOak,
    )
