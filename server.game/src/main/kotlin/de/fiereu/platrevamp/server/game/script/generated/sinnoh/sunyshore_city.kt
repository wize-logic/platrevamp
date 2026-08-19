package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SunyshoreCity
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreCity_OnFrame_Flint`:
 * ```
 * LockAll
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * GoToIfEq VAR_0x8005, 790, SunyshoreCity_FlintWalkToPlayerZ790
 * GoToIfEq VAR_0x8005, 791, SunyshoreCity_FlintWalkToPlayerZ791
 * End
 * ```
 */
internal object SunyshoreCity_OnFrame_Flint : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_OnFrame_Flint")
}

internal object SunyshoreCity_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCity.Dummy14)
}

internal object SunyshoreCity_Sailor2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCity.PeopleAndPokemonAdapt)
}

internal object SunyshoreCity_Sailor1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCity.ThatGiantRock)
}

internal object SunyshoreCity_Worker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCity.GymUsesTooMuchElectricity)
}

internal object SunyshoreCity_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCity.CityUsesALotOfElectricity)
}

internal object SunyshoreCity_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCity.MajorPortTown)
}

/**
 * Not ported yet. Decomp `SunyshoreCity_CoordEvent_RivalAndJasmine`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_JASMINE, SunyshoreCity_Movement_JasmineNoticePlayer
 * WaitMovement
 * ClearFlag FLAG_HIDE_SUNYSHORE_CITY_RIVAL
 * AddObject LOCALID_RIVAL
 * LockObject LOCALID_RIVAL
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * GoToIfEq VAR_0x8004, 853, SunyshoreCity_RivalEnterX853
 * GoToIfEq VAR_0x8004, 854, SunyshoreCity_RivalEnterX854
 * GoToIfEq VAR_0x8004, 855, SunyshoreCity_RivalEnterX855
 * GoToIfEq VAR_0x8004, 856, SunyshoreCity_RivalEnterX856
 * GoToIfEq VAR_0x8004, 857, SunyshoreCity_RivalEnterX857
 * End
 * ```
 */
internal object SunyshoreCity_CoordEvent_RivalAndJasmine : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port SunyshoreCity_CoordEvent_RivalAndJasmine")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_Jasmine`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_SUNYSHORE_CITY_HM07, SunyshoreCity_ICameToGetStronger
 * Message SunyshoreCity_Text_FeelAtHome
 * CheckBadgeAcquired BADGE_ID_BEACON, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, SunyshoreCity_ForcedToTurnBack
 * GoTo SunyshoreCity_ICameToGetStronger
 * End
 * ```
 */
internal object SunyshoreCity_Jasmine : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_Jasmine")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_MapSignpost`:
 * ```
 * ShowMapSign SunyshoreCity_Text_MapSign
 * End
 * ```
 */
internal object SunyshoreCity_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_MapSignpost")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_GymSignpost`:
 * ```
 * ShowScrollingSign SunyshoreCity_Text_SignPokemonGym
 * End
 * ```
 */
internal object SunyshoreCity_GymSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_GymSignpost")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_SignboardVistaLighthouse`:
 * ```
 * ShowLandmarkSign SunyshoreCity_Text_SignVistaLighthouse
 * End
 * ```
 */
internal object SunyshoreCity_SignboardVistaLighthouse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_SignboardVistaLighthouse")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_SignboardSunyshoreMarket`:
 * ```
 * ShowLandmarkSign SunyshoreCity_Text_SignSunyshoreMarket
 * End
 * ```
 */
internal object SunyshoreCity_SignboardSunyshoreMarket : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_SignboardSunyshoreMarket")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_SignboardJuliasHouse`:
 * ```
 * ShowLandmarkSign SunyshoreCity_Text_SignJuliasHouse
 * End
 * ```
 */
internal object SunyshoreCity_SignboardJuliasHouse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_SignboardJuliasHouse")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_SignboardBlank`:
 * ```
 * ShowLandmarkSign SunyshoreCity_Text_SignBlank
 * End
 * ```
 */
internal object SunyshoreCity_SignboardBlank : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_SignboardBlank")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_SignboardPokemonRock`:
 * ```
 * ShowLandmarkSign SunyshoreCity_Text_SignPokemonRock
 * End
 * ```
 */
internal object SunyshoreCity_SignboardPokemonRock : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_SignboardPokemonRock")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_SealMerchant_Unused`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Common_VendorGreeting
 * CloseMessageWithoutErasing
 * GetDayOfWeek VAR_RESULT
 * SetVar VAR_0x8008, VAR_RESULT
 * GoToIfEq VAR_0x8008, DAY_OF_WEEK_SUNDAY, SunyshoreCity_SealMerchantSunday_Unused
 * GoToIfEq VAR_0x8008, DAY_OF_WEEK_MONDAY, SunyshoreCity_SealMerchantMonday_Unused
 * GoToIfEq VAR_0x8008, DAY_OF_WEEK_TUESDAY, SunyshoreCity_SealMerchantTuesday_Unused
 * GoToIfEq VAR_0x8008, DAY_OF_WEEK_WEDNESDAY, SunyshoreCity_SealMerchantWednesday_Unused
 * GoToIfEq VAR_0x8008, DAY_OF_WEEK_THURSDAY, SunyshoreCity_SealMerchantThursday_Unused
 * GoToIfEq VAR_0x8008, DAY_OF_WEEK_FRIDAY, SunyshoreCity_SealMerchantFriday_Unused
 * GoToIfEq VAR_0x8008, DAY_OF_WEEK_SATURDAY, SunyshoreCity_SealMerchantSaturday_Unused
 * End
 * ```
 */
internal object SunyshoreCity_SealMerchant_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_SealMerchant_Unused")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_Flint`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_VOLKNER_RETURNED_TO_GYM, SunyshoreCity_VolknerFinallyCameBack
 * Message SunyshoreCity_Text_VolknerNotBackYet
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SunyshoreCity_Flint : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_Flint")
}

/**
 * Not ported yet. Decomp `SunyshoreCity_OnTransition`:
 * ```
 * CallIfEq VAR_SANDGEM_TOWN_LAB_STATE, 2, SunyshoreCity_HideSandgemTownLabCounterpart
 * CallIfEq VAR_SANDGEM_TOWN_LAB_STATE, 3, SunyshoreCity_HideSandgemTownLabCounterpart
 * GoToIfEq VAR_SUNYSHORE_CITY_STATE, 0, SunyshoreCity_SetFlintPositionAtGate
 * End
 * ```
 */
internal object SunyshoreCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCity_OnTransition")
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY`, keyed `region:bank:map:id`. */
internal val SunyshoreCityScripts: Map<String, Script> =
    mapOf(
        "3:0:150:1" to SunyshoreCity_OnFrame_Flint,
        "3:0:150:2" to SunyshoreCity_Dummy2,
        "3:0:150:3" to SunyshoreCity_Sailor2,
        "3:0:150:4" to SunyshoreCity_Sailor1,
        "3:0:150:5" to SunyshoreCity_Worker,
        "3:0:150:6" to SunyshoreCity_PokefanF,
        "3:0:150:7" to SunyshoreCity_PokemonBreederF,
        "3:0:150:8" to SunyshoreCity_CoordEvent_RivalAndJasmine,
        "3:0:150:9" to SunyshoreCity_Jasmine,
        "3:0:150:10" to SunyshoreCity_MapSignpost,
        "3:0:150:11" to SunyshoreCity_GymSignpost,
        "3:0:150:12" to SunyshoreCity_SignboardVistaLighthouse,
        "3:0:150:13" to SunyshoreCity_SignboardSunyshoreMarket,
        "3:0:150:14" to SunyshoreCity_SignboardJuliasHouse,
        "3:0:150:15" to SunyshoreCity_SignboardBlank,
        "3:0:150:16" to SunyshoreCity_SignboardPokemonRock,
        "3:0:150:17" to SunyshoreCity_SealMerchant_Unused,
        "3:0:150:18" to SunyshoreCity_Flint,
        "3:0:150:19" to SunyshoreCity_OnTransition,
    )
