package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route208House_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_BERRY_MASTERS_HOUSE
 * End
 * ```
 */
internal object Route208House_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route208House_OnTransition")
}

/**
 * Not ported yet. Decomp `Route208House_OldMan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_DAILY_RECEIVED_ROUTE_208_HOUSE_RANDOM_BERRY, Route208House_FeedBerriesToPokemon
 * Message Route208House_Text_YouDeserveABerry
 * GetRandom VAR_0x8004, 26
 * AddVar VAR_0x8004, ITEM_CHERI_BERRY / * Random berry from Cheri to Tamato * /
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route208House_BagIsFull
 * SetFlag FLAG_DAILY_RECEIVED_ROUTE_208_HOUSE_RANDOM_BERRY
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route208House_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route208House_OldMan")
}

/**
 * Not ported yet. Decomp `Route208House_Twin`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_MAP_LOCAL_0x00, 1, Route208House_ExplainBerrySearcher
 * CheckPoketchAppRegistered POKETCH_APPID_BERRYSEARCHER, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, Route208House_CertainBerriesNeedLotsOfWater
 * Message Route208House_Text_DoYouForgetWherePlanted
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route208House_GiveBerrySearcherApp
 * GoToIfEq VAR_RESULT, MENU_NO, Route208House_OKWithoutThis
 * End
 * ```
 */
internal object Route208House_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route208House_Twin")
}

/**
 * Not ported yet. Decomp `Route208House_PokemonBreederF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message Route208House_Text_WouldYouLikeSomeMulch
 * ShowMoney 20, 2
 * InitGlobalTextMenu 1, 1, 0, VAR_RESULT
 * AddMenuEntryImm MenuEntries_Text_MulchShop_GrowthMulch, 0
 * AddMenuEntryImm MenuEntries_Text_MulchShop_DampMulch, 1
 * AddMenuEntryImm MenuEntries_Text_MulchShop_StableMulch, 2
 * AddMenuEntryImm MenuEntries_Text_MulchShop_GooeyMulch, 3
 * AddMenuEntryImm MenuEntries_Text_MulchShop_Exit, 4
 * ShowMenu
 * SetVar VAR_0x8000, VAR_RESULT
 * SetVar VAR_0x8008, VAR_0x8000
 * GoToIfEq VAR_0x8008, 0, Route208House_TryBuyGrowthMulch
 * GoToIfEq VAR_0x8008, 1, Route208House_TryBuyDampMulch
 * GoToIfEq VAR_0x8008, 2, Route208House_TryBuyStableMulch
 * GoToIfEq VAR_0x8008, 3, Route208House_TryBuyGooeyMulch
 * Message Route208House_Text_PleaseComeAgain
 * GoTo Route208House_PokemonBreederFEnd
 * ```
 */
internal object Route208House_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route208House_PokemonBreederF")
}

/**
 * Not ported yet. Decomp `Route208House_Book`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message Route208House_Text_BookMuchAdoAboutMulch
 * GoTo Route208House_ReadAboutWhatMulch
 * End
 * ```
 */
internal object Route208House_Book : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route208House_Book")
}

/** Script ids on `MAP_HEADER_ROUTE_208_HOUSE`, keyed `region:bank:map:id`. */
internal val Route208HouseScripts: Map<String, Script> =
    mapOf(
        "3:1:99:1" to Route208House_OnTransition,
        "3:1:99:2" to Route208House_OldMan,
        "3:1:99:3" to Route208House_Twin,
        "3:1:99:4" to Route208House_PokemonBreederF,
        "3:1:99:5" to Route208House_Book,
    )
