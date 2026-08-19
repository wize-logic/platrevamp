package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VeilstoneCitySouthwestHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneCitySouthwestHouse_Beauty`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_GOT_MASSAGE_VEILSTONE_CITY_SOUTHWEST_HOUSE, VeilstoneCitySouthwestHouse_ComeBackTomorrow
 * Message VeilstoneCitySouthwestHouse_Text_ICanMassagePokemon
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, VeilstoneCitySouthwestHouse_ImNotShady
 * Message VeilstoneCitySouthwestHouse_Text_MassageWhichPokemon
 * CloseMessage
 * FadeScreenOut
 * WaitFadeScreen
 * SelectMoveTutorPokemon
 * GetSelectedPartySlot VAR_MAP_LOCAL_0x00
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * GoToIfEq VAR_MAP_LOCAL_0x00, PARTY_SLOT_NONE, VeilstoneCitySouthwestHouse_ImNotShady
 * GetPartyMonSpecies VAR_MAP_LOCAL_0x00, VAR_RESULT
 * GoToIfEq VAR_RESULT, SPECIES_NONE, VeilstoneCitySouthwestHouse_IdBreakThatEgg
 * Message VeilstoneCitySouthwestHouse_Text_LetsGetStarted
 * CloseMessage
 * FadeScreenOut
 * WaitFadeScreen
 * PlaySE SEQ_SE_DP_FW367_sseq
 * WaitSE SEQ_SE_DP_FW367_sseq
 * FadeScreenIn
 * WaitFadeScreen
 * BufferPartyMonNickname 0, VAR_MAP_LOCAL_0x00
 * Message VeilstoneCitySouthwestHouse_Text_PokemonLooksContent
 * SetFlag FLAG_DAILY_GOT_MASSAGE_VEILSTONE_CITY_SOUTHWEST_HOUSE
 * IncreasePartyMonFriendship 3, VAR_MAP_LOCAL_0x00
 * TryGetRandomMassageGirlAccessory VAR_0x8004
 * GoToIfEq VAR_0x8004, -1, VeilstoneCitySouthwestHouse_DropByAgainTomorrow
 * Message VeilstoneCitySouthwestHouse_Text_IFoundThis
 * SetVar VAR_0x8005, 1
 * Common_GiveAccessory
 * GoTo VeilstoneCitySouthwestHouse_DropByAgainTomorrow
 * ```
 */
internal object VeilstoneCitySouthwestHouse_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCitySouthwestHouse_Beauty")
}

internal object VeilstoneCitySouthwestHouse_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(VeilstoneCitySouthwestHouse.MyInLawIsScarfGuy)
}

/**
 * Not ported yet. Decomp `VeilstoneCitySouthwestHouse_Pachirisu`:
 * ```
 * PokemonCryAndMessage SPECIES_PACHIRISU, VeilstoneCitySouthwestHouse_Text_PachirisuCry
 * End
 * ```
 */
internal object VeilstoneCitySouthwestHouse_Pachirisu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCitySouthwestHouse_Pachirisu")
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_SOUTHWEST_HOUSE`, keyed `region:bank:map:id`. */
internal val VeilstoneCitySouthwestHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:148:1" to VeilstoneCitySouthwestHouse_Beauty,
        "3:0:148:2" to VeilstoneCitySouthwestHouse_Youngster,
        "3:0:148:3" to VeilstoneCitySouthwestHouse_Pachirisu,
    )
