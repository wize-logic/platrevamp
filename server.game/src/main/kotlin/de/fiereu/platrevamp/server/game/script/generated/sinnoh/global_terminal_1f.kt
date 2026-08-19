package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GlobalTerminal1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GlobalTerminal1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object GlobalTerminal1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal1F_Dummy1")
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_Dummy2`:
 * ```
 * End
 * ```
 */
internal object GlobalTerminal1F_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal1F_Dummy2")
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_ReceptionistGTS`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckPartyHasBadEgg VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, GlobalTerminal1F_HasBadEgg
 * GoToIfSet FLAG_TALKED_TO_GLOBAL_TERMINAL_1F_RECEPTIONIST_GTS, GlobalTerminal1F_AskDoGlobalTrade
 * SetFlag FLAG_TALKED_TO_GLOBAL_TERMINAL_1F_RECEPTIONIST_GTS
 * Message GlobalTerminal1F_Text_ThisIsGTSDoGlobalTrade
 * GoTo GlobalTerminal1F_GTSMenu
 * End
 * ```
 */
internal object GlobalTerminal1F_ReceptionistGTS : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal1F_ReceptionistGTS")
}

internal object GlobalTerminal1F_Collector : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_BigGlobeEh)
}

internal object GlobalTerminal1F_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_LocationIsRecorded)
}

internal object GlobalTerminal1F_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_LeavePokemonToTrade)
}

internal object GlobalTerminal1F_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_TradeAroundTheWorld)
}

internal object GlobalTerminal1F_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_RegisterWhereYouLive)
}

internal object GlobalTerminal1F_Beauty1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_IsWFCEasyToUse)
}

internal object GlobalTerminal1F_Picnicker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_IllDoIt)
}

internal object GlobalTerminal1F_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_GTSHasThreeFloors)
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_OnFrame_ExitGTSRoom`:
 * ```
 * LockAll
 * Call GlobalTerminal1F_ExitGTSRoom
 * ReleaseAll
 * End
 * ```
 */
internal object GlobalTerminal1F_OnFrame_ExitGTSRoom : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal1F_OnFrame_ExitGTSRoom")
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_OnResume`:
 * ```
 * CallIfEq VAR_COMMUNICATION_LOAD_ACTION, 6, GlobalTerminal1F_HidePlayer
 * End
 * ```
 */
internal object GlobalTerminal1F_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal1F_OnResume")
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_BattleVideoRankingsMachine`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8005, 3
 * GoTo GlobalTerminal1F_BattleVideoRankingsMenu
 * End
 * ```
 */
internal object GlobalTerminal1F_BattleVideoRankingsMachine : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port GlobalTerminal1F_BattleVideoRankingsMachine")
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_TrainerRankingsMachine`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8005, 4
 * GoTo GlobalTerminal1F_TrainerRankingsMenu
 * End
 * ```
 */
internal object GlobalTerminal1F_TrainerRankingsMachine : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port GlobalTerminal1F_TrainerRankingsMachine")
}

internal object GlobalTerminal1F_RepectionistEntryNorth : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_GiveMachinesATry)
}

internal object GlobalTerminal1F_RepectionistEntrySouth : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal1f.GlobalTerminal1F_Text_WelcomeToGlobalTerminal)
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_PokemonBreederF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckPartyHasBadEgg VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, GlobalTerminal1F_WantToKnowFavorites
 * SetVar VAR_0x8000, 0
 * GetPartyMonSpecies VAR_0x8000, VAR_RESULT
 * GoToIfEq VAR_RESULT, SPECIES_NONE, GlobalTerminal1F_AskFavoriteIsEgg
 * BufferPartyMonSpecies 0, 0
 * Message GlobalTerminal1F_Text_FavoriteIsPokemon
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, GlobalTerminal1F_SetFavoriteMon
 * GoToIfEq VAR_RESULT, MENU_NO, GlobalTerminal1F_FavoriteReallyIsPokemon
 * End
 * ```
 */
internal object GlobalTerminal1F_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal1F_PokemonBreederF")
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_PokemonBreederM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message GlobalTerminal1F_Text_TellMeYo
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, GlobalTerminal1F_NothingToSay
 * FadeScreenOut
 * WaitFadeScreen
 * CloseMessage
 * ScrCmd_30E VAR_0x8004
 * GoToIfEq VAR_0x8004, 0, GlobalTerminal1F_NothingToSay
 * Message GlobalTerminal1F_Text_IKnowAll
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object GlobalTerminal1F_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal1F_PokemonBreederM")
}

/**
 * Not ported yet. Decomp `GlobalTerminal1F_Beauty2`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckItem ITEM_FASHION_CASE, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, GlobalTerminal1F_GiveSomethingIfFashionCase
 * GoToIfSet FLAG_DAILY_RECEIVED_GLOBAL_TERMINAL_1F_BACKDROP, GlobalTerminal1F_GoToFittingRoom
 * GoToIfSet FLAG_RECEIVED_ALL_GLOBAL_TERMINAL_1F_BACKDROPS, GlobalTerminal1F_ShareDressUpData
 * Message GlobalTerminal1F_Text_IHaveBackdropForYou
 * SetVar VAR_0x8004, BACKDROP_RANCH
 * GoTo GlobalTerminal1F_TryGiveBackDrop
 * End
 * ```
 */
internal object GlobalTerminal1F_Beauty2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal1F_Beauty2")
}

internal object GlobalTerminal1F_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GlobalTerminal1f.GlobalTerminal1F_Text_PanelsLeadTo2F3F)
}

/** Script ids on `MAP_HEADER_GLOBAL_TERMINAL_1F`, keyed `region:bank:map:id`. */
internal val GlobalTerminal1fScripts: Map<String, Script> =
    mapOf(
        "3:0:28:1" to GlobalTerminal1F_Dummy1,
        "3:0:28:2" to GlobalTerminal1F_Dummy2,
        "3:0:28:3" to GlobalTerminal1F_ReceptionistGTS,
        "3:0:28:4" to GlobalTerminal1F_Collector,
        "3:0:28:5" to GlobalTerminal1F_BugCatcher,
        "3:0:28:6" to GlobalTerminal1F_Guitarist,
        "3:0:28:7" to GlobalTerminal1F_ExpertM,
        "3:0:28:8" to GlobalTerminal1F_AceTrainerM,
        "3:0:28:9" to GlobalTerminal1F_Beauty1,
        "3:0:28:10" to GlobalTerminal1F_Picnicker,
        "3:0:28:11" to GlobalTerminal1F_Youngster,
        "3:0:28:12" to GlobalTerminal1F_OnFrame_ExitGTSRoom,
        "3:0:28:13" to GlobalTerminal1F_OnResume,
        "3:0:28:14" to GlobalTerminal1F_BattleVideoRankingsMachine,
        "3:0:28:15" to GlobalTerminal1F_TrainerRankingsMachine,
        "3:0:28:16" to GlobalTerminal1F_RepectionistEntryNorth,
        "3:0:28:17" to GlobalTerminal1F_RepectionistEntrySouth,
        "3:0:28:18" to GlobalTerminal1F_PokemonBreederF,
        "3:0:28:19" to GlobalTerminal1F_PokemonBreederM,
        "3:0:28:20" to GlobalTerminal1F_Beauty2,
        "3:0:28:21" to GlobalTerminal1F_BgSign,
    )
