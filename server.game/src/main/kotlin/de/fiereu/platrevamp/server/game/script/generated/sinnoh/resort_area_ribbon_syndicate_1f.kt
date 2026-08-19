package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ResortAreaRibbonSyndicate1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicate1F_Beauty`:
 * ```
 * BufferPlayerName 0
 * NPCMessage ResortAreaRibbonSyndicate1F_Text_LookedForwardSeeingYou
 * End
 * ```
 */
internal object ResortAreaRibbonSyndicate1F_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaRibbonSyndicate1F_Beauty")
}

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicate1F_CashierF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFirstNonEggInParty VAR_0x8000
 * BufferPlayerName 0
 * BufferPartyMonSpecies 2, VAR_0x8000
 * GetPartyMonRibbon VAR_RESULT, VAR_0x8000, RIBBON_GORGEOUS_ROYAL
 * GoToIfEq VAR_RESULT, TRUE, ResortAreaRibbonSyndicate1F_ThatsGorgeousRoyalRibbon
 * GetPartyMonRibbon VAR_RESULT, VAR_0x8000, RIBBON_ROYAL
 * GoToIfEq VAR_RESULT, TRUE, ResortAreaRibbonSyndicate1F_OfferGorgeousRoyalRibbon
 * GetPartyMonRibbon VAR_RESULT, VAR_0x8000, RIBBON_GORGEOUS
 * GoToIfEq VAR_RESULT, TRUE, ResortAreaRibbonSyndicate1F_OfferRoyalRibbon
 * GoTo ResortAreaRibbonSyndicate1F_OfferGorgeousRibbon
 * ```
 */
internal object ResortAreaRibbonSyndicate1F_CashierF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaRibbonSyndicate1F_CashierF")
}

internal object ResortAreaRibbonSyndicate1F_MiddleAgedWoman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ResortAreaRibbonSyndicate1f.ResortAreaRibbonSyndicate1F_Text_SignOfStatus)
}

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicate1F_Lady`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerGender VAR_RESULT
 * GoToIfEq VAR_RESULT, GENDER_MALE, ResortAreaRibbonSyndicate1F_WishMenPayAttention
 * GoToIfEq VAR_RESULT, GENDER_FEMALE, ResortAreaRibbonSyndicate1F_WomenWorthyBeingSeen
 * End
 * ```
 */
internal object ResortAreaRibbonSyndicate1F_Lady : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaRibbonSyndicate1F_Lady")
}

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicate1F_Skitty`:
 * ```
 * PokemonCryAndMessage SPECIES_SKITTY, ResortAreaRibbonSyndicate1F_Text_SkittyCry
 * End
 * ```
 */
internal object ResortAreaRibbonSyndicate1F_Skitty : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaRibbonSyndicate1F_Skitty")
}

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicate1F_Psyduck`:
 * ```
 * PokemonCryAndMessage SPECIES_PSYDUCK, ResortAreaRibbonSyndicate1F_Text_PsyduckCry
 * End
 * ```
 */
internal object ResortAreaRibbonSyndicate1F_Psyduck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaRibbonSyndicate1F_Psyduck")
}

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicate1F_OnFrame_CheckEntry`:
 * ```
 * LockAll
 * WaitTime 20, VAR_RESULT
 * CountPartyRibbons VAR_0x8004
 * GoToIfLt VAR_0x8004, 10, ResortAreaRibbonSyndicate1F_DenyEntry
 * SetVar VAR_RESORT_AREA_RIBBON_SYNDICATE_1F_STATE, 1
 * SetFlag FLAG_JOINED_RIBBON_SYNDICATE
 * BufferPlayerName 0
 * Message ResortAreaRibbonSyndicate1F_Text_YouMustJoinUs
 * CloseMessage
 * ApplyMovement LOCALID_BEAUTY, ResortAreaRibbonSyndicate1F_Movement_BeautyMoveAside
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object ResortAreaRibbonSyndicate1F_OnFrame_CheckEntry : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port ResortAreaRibbonSyndicate1F_OnFrame_CheckEntry")
}

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicate1F_OnTransition`:
 * ```
 * GoToIfSet FLAG_JOINED_RIBBON_SYNDICATE, ResortAreaRibbonSyndicate1F_SetBeautyPositionAwayFromDoor
 * End
 * ```
 */
internal object ResortAreaRibbonSyndicate1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port ResortAreaRibbonSyndicate1F_OnTransition")
}

/** Script ids on `MAP_HEADER_RESORT_AREA_RIBBON_SYNDICATE_1F`, keyed `region:bank:map:id`. */
internal val ResortAreaRibbonSyndicate1fScripts: Map<String, Script> =
    mapOf(
        "3:1:205:1" to ResortAreaRibbonSyndicate1F_Beauty,
        "3:1:205:2" to ResortAreaRibbonSyndicate1F_CashierF,
        "3:1:205:3" to ResortAreaRibbonSyndicate1F_MiddleAgedWoman,
        "3:1:205:4" to ResortAreaRibbonSyndicate1F_Lady,
        "3:1:205:5" to ResortAreaRibbonSyndicate1F_Skitty,
        "3:1:205:6" to ResortAreaRibbonSyndicate1F_Psyduck,
        "3:1:205:7" to ResortAreaRibbonSyndicate1F_OnFrame_CheckEntry,
        "3:1:205:8" to ResortAreaRibbonSyndicate1F_OnTransition,
    )
