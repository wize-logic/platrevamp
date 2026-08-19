package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route222
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route222_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route222.CatchingMadeMeHappy)
}

/**
 * Not ported yet. Decomp `Route222_RichBoy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ROUTE_222_TM56, Route222_ExplainFling
 * Message Route222_Text_IGiveTMFling
 * SetVar VAR_0x8004, ITEM_TM56
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route222_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_ROUTE_222_TM56
 * GoTo Route222_ExplainFling
 * ```
 */
internal object Route222_RichBoy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222_RichBoy")
}

/**
 * Not ported yet. Decomp `Route222_ArrowSignpostHotelGrandLake`:
 * ```
 * ShowArrowSign Route222_Text_SignHotelGrandLake
 * End
 * ```
 */
internal object Route222_ArrowSignpostHotelGrandLake : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222_ArrowSignpostHotelGrandLake")
}

/**
 * Not ported yet. Decomp `Route222_ArrowSignpostSunyshoreCity`:
 * ```
 * ShowArrowSign Route222_Text_SignSunyshoreCity
 * End
 * ```
 */
internal object Route222_ArrowSignpostSunyshoreCity : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222_ArrowSignpostSunyshoreCity")
}

/**
 * Not ported yet. Decomp `Route222_SignboardPikachuFanClub`:
 * ```
 * ShowLandmarkSign Route222_Text_SignPikachuFanClub
 * End
 * ```
 */
internal object Route222_SignboardPikachuFanClub : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222_SignboardPikachuFanClub")
}

/**
 * Not ported yet. Decomp `Route222_SignboardPokemonSizeContest`:
 * ```
 * ShowLandmarkSign Route222_Text_SignPokemonSizeContest
 * End
 * ```
 */
internal object Route222_SignboardPokemonSizeContest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222_SignboardPokemonSizeContest")
}

internal object Route222_PolicemanThomas : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route222.MoreAgitatedAtNight)
}

/**
 * Not ported yet. Decomp `Route222_OnTransition`:
 * ```
 * GetTimeOfDay VAR_MAP_LOCAL_0x00
 * GoToIfInRange VAR_MAP_LOCAL_0x00, TIMEOFDAY_MORNING, TIMEOFDAY_TWILIGHT, Route222_SetPolicemanThomasNoBattle
 * GoToIfInRange VAR_MAP_LOCAL_0x00, TIMEOFDAY_NIGHT, TIMEOFDAY_LATE_NIGHT, Route222_SetPolicemanThomasBattle
 * End
 * ```
 */
internal object Route222_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route222_OnTransition")
}

/** Script ids on `MAP_HEADER_ROUTE_222`, keyed `region:bank:map:id`. */
internal val Route222Scripts: Map<String, Script> =
    mapOf(
        "3:1:139:1" to Route222_Fisherman,
        "3:1:139:2" to Route222_RichBoy,
        "3:1:139:3" to Route222_ArrowSignpostHotelGrandLake,
        "3:1:139:4" to Route222_ArrowSignpostSunyshoreCity,
        "3:1:139:5" to Route222_SignboardPikachuFanClub,
        "3:1:139:6" to Route222_SignboardPokemonSizeContest,
        "3:1:139:7" to Route222_PolicemanThomas,
        "3:1:139:8" to Route222_OnTransition,
    )
