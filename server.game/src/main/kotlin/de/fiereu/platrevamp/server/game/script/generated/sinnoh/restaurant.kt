package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Restaurant
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Restaurant_Waiter : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Restaurant.PartakeInBattles)
}

/**
 * Not ported yet. Decomp `Restaurant_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_VALOR_LAKEFRONT_RESTAURANT
 * GetHour VAR_MAP_LOCAL_0x00
 * GoToIfLt VAR_MAP_LOCAL_0x00, 9, Restaurant_SetClosed
 * GoToIfGe VAR_MAP_LOCAL_0x00, 23, Restaurant_SetClosed
 * GoToIfUnset FLAG_DAILY_SET_RESTAURANT_TRAINERS, Restaurant_ResetTrainers
 * End
 * ```
 */
internal object Restaurant_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_OnTransition")
}

/**
 * Not ported yet. Decomp `Restaurant_OnFrame_Closed`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, Restaurant_Movement_FaceEast
 * WaitMovement
 * WaitTime 20, VAR_RESULT
 * Message Restaurant_Text_WeAreNowClosed
 * CloseMessage
 * ReleaseAll
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_VALOR_LAKEFRONT, 706, 791, DIR_SOUTH
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object Restaurant_OnFrame_Closed : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_OnFrame_Closed")
}

/**
 * Not ported yet. Decomp `Restaurant_ArtistIsmael`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_ARTIST_ISMAEL
 * GoToIfDefeated TRAINER_ARTIST_ISMAEL, Restaurant_IsmaelDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_IsmaelNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_ISMAEL_HARLEY
 * GoToIfEq VAR_0x8008, 0, Restaurant_IsmaelAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_IsmaelAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_IsmaelAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_ArtistIsmael : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_ArtistIsmael")
}

/**
 * Not ported yet. Decomp `Restaurant_BeautyHarley`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_BEAUTY_HARLEY
 * GoToIfDefeated TRAINER_BEAUTY_HARLEY, Restaurant_HarleyDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_HarleyNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_ISMAEL_HARLEY
 * GoToIfEq VAR_0x8008, 0, Restaurant_HarleyAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_HarleyAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_HarleyAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_BeautyHarley : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_BeautyHarley")
}

/**
 * Not ported yet. Decomp `Restaurant_RichBoyRoman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_RICH_BOY_ROMAN
 * GoToIfDefeated TRAINER_RICH_BOY_ROMAN, Restaurant_RomanDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_RomanNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_ROMAN_KYLIE
 * GoToIfEq VAR_0x8008, 0, Restaurant_RomanAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_RomanAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_RomanAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_RichBoyRoman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_RichBoyRoman")
}

/**
 * Not ported yet. Decomp `Restaurant_LadyKylie`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_LADY_KYLIE
 * GoToIfDefeated TRAINER_LADY_KYLIE, Restaurant_KylieDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_KylieNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_ROMAN_KYLIE
 * GoToIfEq VAR_0x8008, 0, Restaurant_KylieAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_KylieAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_KylieAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_LadyKylie : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_LadyKylie")
}

/**
 * Not ported yet. Decomp `Restaurant_GentlemanLeonardo`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_GENTLEMAN_LEONARDO
 * GoToIfDefeated TRAINER_GENTLEMAN_LEONARDO, Restaurant_LeonardoDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_LeonardoNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_LEONARDO_REBECCA
 * GoToIfEq VAR_0x8008, 0, Restaurant_LeonardoAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_LeonardoAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_LeonardoAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_GentlemanLeonardo : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_GentlemanLeonardo")
}

/**
 * Not ported yet. Decomp `Restaurant_SocialiteRebecca`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_SOCIALITE_REBECCA
 * GoToIfDefeated TRAINER_SOCIALITE_REBECCA, Restaurant_RebeccaDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_RebeccaNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_LEONARDO_REBECCA
 * GoToIfEq VAR_0x8008, 0, Restaurant_RebeccaAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_RebeccaAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_RebeccaAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_SocialiteRebecca : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_SocialiteRebecca")
}

/**
 * Not ported yet. Decomp `Restaurant_CollectorEugene`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_COLLECTOR_EUGENE
 * GoToIfDefeated TRAINER_COLLECTOR_EUGENE, Restaurant_EugeneDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_EugeneNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_EUGENE_ALISON
 * GoToIfEq VAR_0x8008, 0, Restaurant_EugeneAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_EugeneAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_EugeneAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_CollectorEugene : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_CollectorEugene")
}

/**
 * Not ported yet. Decomp `Restaurant_AromaLadyAlison`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_AROMA_LADY_ALISON
 * GoToIfDefeated TRAINER_AROMA_LADY_ALISON, Restaurant_AlisonDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_AlisonNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_EUGENE_ALISON
 * GoToIfEq VAR_0x8008, 0, Restaurant_AlisonAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_AlisonAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_AlisonAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_AromaLadyAlison : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_AromaLadyAlison")
}

/**
 * Not ported yet. Decomp `Restaurant_SchoolKidEsteban`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_SCHOOL_KID_ESTEBAN
 * GoToIfDefeated TRAINER_SCHOOL_KID_ESTEBAN, Restaurant_EstebanDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_EstebanNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_ESTEBAN_MEREDITH
 * GoToIfEq VAR_0x8008, 0, Restaurant_EstebanAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_EstebanAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_EstebanAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_SchoolKidEsteban : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_SchoolKidEsteban")
}

/**
 * Not ported yet. Decomp `Restaurant_PokefanMeredith`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_POKEFAN_MEREDITH
 * GoToIfDefeated TRAINER_POKEFAN_MEREDITH, Restaurant_MeredithDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_MeredithNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_ESTEBAN_MEREDITH
 * GoToIfEq VAR_0x8008, 0, Restaurant_MeredithAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_MeredithAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_MeredithAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_PokefanMeredith : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_PokefanMeredith")
}

/**
 * Not ported yet. Decomp `Restaurant_VeteranEmanuel`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_VETERAN_EMANUEL
 * GoToIfDefeated TRAINER_VETERAN_EMANUEL, Restaurant_EmanuelDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_EmanuelNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_EMANUEL_BLYTHE
 * GoToIfEq VAR_0x8008, 0, Restaurant_EmanuelAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_EmanuelAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_EmanuelAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_VeteranEmanuel : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_VeteranEmanuel")
}

/**
 * Not ported yet. Decomp `Restaurant_LassBlythe`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_LASS_BLYTHE
 * GoToIfDefeated TRAINER_LASS_BLYTHE, Restaurant_BlytheDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_BlytheNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_EMANUEL_BLYTHE
 * GoToIfEq VAR_0x8008, 0, Restaurant_BlytheAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_BlytheAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_BlytheAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_LassBlythe : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_LassBlythe")
}

/**
 * Not ported yet. Decomp `Restaurant_CameramanDarryl`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_CAMERAMAN_DARRYL
 * GoToIfDefeated TRAINER_CAMERAMAN_DARRYL, Restaurant_DarrylDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_DarrylNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_DARRYL_VALERIE
 * GoToIfEq VAR_0x8008, 0, Restaurant_DarrylAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_DarrylAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_DarrylAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_CameramanDarryl : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_CameramanDarryl")
}

/**
 * Not ported yet. Decomp `Restaurant_ReporterValerie`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_REPORTER_VALERIE
 * GoToIfDefeated TRAINER_REPORTER_VALERIE, Restaurant_ValerieDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_ValerieNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_DARRYL_VALERIE
 * GoToIfEq VAR_0x8008, 0, Restaurant_ValerieAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_ValerieAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_ValerieAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_ReporterValerie : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_ReporterValerie")
}

/**
 * Not ported yet. Decomp `Restaurant_PIKendrick`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_PI_KENDRICK
 * GoToIfDefeated TRAINER_PI_KENDRICK, Restaurant_KendrickDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_KendrickNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_KENDRICK_GABRIELLA
 * GoToIfEq VAR_0x8008, 0, Restaurant_KendrickAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_KendrickAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_KendrickAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_PIKendrick : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_PIKendrick")
}

/**
 * Not ported yet. Decomp `Restaurant_BeautyGabriella`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_BEAUTY_GABRIELLA
 * GoToIfDefeated TRAINER_BEAUTY_GABRIELLA, Restaurant_GabriellaDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_GabriellaNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_KENDRICK_GABRIELLA
 * GoToIfEq VAR_0x8008, 0, Restaurant_GabriellaAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_GabriellaAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_GabriellaAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_BeautyGabriella : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_BeautyGabriella")
}

/**
 * Not ported yet. Decomp `Restaurant_ScientistEmilio`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_SCIENTIST_EMILIO
 * GoToIfDefeated TRAINER_SCIENTIST_EMILIO, Restaurant_EmilioDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_EmilioNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_EMILIO_KAYLEE
 * GoToIfEq VAR_0x8008, 0, Restaurant_EmilioAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_EmilioAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_EmilioAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_ScientistEmilio : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_ScientistEmilio")
}

/**
 * Not ported yet. Decomp `Restaurant_BreederKaylee`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * CheckTrainerFlag TRAINER_BREEDER_KAYLEE
 * GoToIfDefeated TRAINER_BREEDER_KAYLEE, Restaurant_KayleeDefeated
 * CountAliveMonsExcept VAR_RESULT, 6
 * GoToIfEq VAR_RESULT, 1, Restaurant_KayleeNeedMultiplePokemon
 * SetVar VAR_0x8008, VAR_RESTAURANT_RANDOM_MESSAGE_EMILIO_KAYLEE
 * GoToIfEq VAR_0x8008, 0, Restaurant_KayleeAskBattle0
 * GoToIfEq VAR_0x8008, 1, Restaurant_KayleeAskBattle1
 * GoToIfEq VAR_0x8008, 2, Restaurant_KayleeAskBattle2
 * ReleaseAll
 * End
 * ```
 */
internal object Restaurant_BreederKaylee : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Restaurant_BreederKaylee")
}

/** Script ids on `MAP_HEADER_RESTAURANT`, keyed `region:bank:map:id`. */
internal val RestaurantScripts: Map<String, Script> =
    mapOf(
        "3:1:81:1" to Restaurant_Waiter,
        "3:1:81:2" to Restaurant_OnTransition,
        "3:1:81:3" to Restaurant_OnFrame_Closed,
        "3:1:81:4" to Restaurant_ArtistIsmael,
        "3:1:81:5" to Restaurant_BeautyHarley,
        "3:1:81:6" to Restaurant_RichBoyRoman,
        "3:1:81:7" to Restaurant_LadyKylie,
        "3:1:81:8" to Restaurant_GentlemanLeonardo,
        "3:1:81:9" to Restaurant_SocialiteRebecca,
        "3:1:81:10" to Restaurant_CollectorEugene,
        "3:1:81:11" to Restaurant_AromaLadyAlison,
        "3:1:81:12" to Restaurant_SchoolKidEsteban,
        "3:1:81:13" to Restaurant_PokefanMeredith,
        "3:1:81:14" to Restaurant_VeteranEmanuel,
        "3:1:81:15" to Restaurant_LassBlythe,
        "3:1:81:16" to Restaurant_CameramanDarryl,
        "3:1:81:17" to Restaurant_ReporterValerie,
        "3:1:81:18" to Restaurant_PIKendrick,
        "3:1:81:19" to Restaurant_BeautyGabriella,
        "3:1:81:20" to Restaurant_ScientistEmilio,
        "3:1:81:21" to Restaurant_BreederKaylee,
    )
