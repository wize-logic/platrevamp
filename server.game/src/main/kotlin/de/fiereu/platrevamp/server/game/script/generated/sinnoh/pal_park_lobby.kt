package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PalParkLobby
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PalParkLobby_OnTransition`:
 * ```
 * ClearFlag FLAG_ALT_MUSIC_PAL_PARK
 * SetFlag FLAG_FIRST_ARRIVAL_POKE_PARK_FRONT_GATE
 * GoToIfNe VAR_PAL_PARK_STATE, 0, PalParkLobby_SetWorkerPosAndDir
 * End
 * ```
 */
internal object PalParkLobby_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_OnTransition")
}

/**
 * Not ported yet. Decomp `PalParkLobby_Worker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerGender VAR_RESULT
 * GoToIfEq VAR_RESULT, GENDER_MALE, PalParkLobby_Worker_PlayerMale
 * GoTo PalParkLobby_Worker_PlayerFemale
 * ```
 */
internal object PalParkLobby_Worker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_Worker")
}

/**
 * Not ported yet. Decomp `PalParkLobby_OnFrame_TallyScore`:
 * ```
 * LockAll
 * SetVar VAR_PAL_PARK_STATE, 0
 * ApplyMovement LOCALID_PLAYER, PalParkLobby_Movement_PlayerWalkToWorker
 * WaitMovement
 * CalcCatchingShowPoints CATCHING_SHOW_CATCHING_POINTS, VAR_RESULT
 * BufferNumber 0, VAR_RESULT
 * CalcCatchingShowPoints CATCHING_SHOW_TIME_POINTS, VAR_RESULT
 * BufferNumber 1, VAR_RESULT
 * CalcCatchingShowPoints CATCHING_SHOW_TYPE_POINTS, VAR_RESULT
 * BufferNumber 2, VAR_RESULT
 * CalcCatchingShowPoints CATCHING_SHOW_TOTAL_POINTS, VAR_RESULT
 * BufferNumber 3, VAR_RESULT
 * Message PalParkLobby_Text_AllSixPokemonCaught
 * CalcCatchingShowPoints CATCHING_SHOW_TOTAL_POINTS, VAR_RESULT
 * GoToIfGt VAR_RESULT, VAR_CATCHING_SHOW_RECORD, PalParkLobby_Worker_RecordBroken
 * Message PalParkLobby_Text_DecentRecord
 * Call PalParkLobby_Worker_SetPrize
 * GoTo PalParkLobby_Worker_AskStoreCaughtMon
 * ```
 */
internal object PalParkLobby_OnFrame_TallyScore : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_OnFrame_TallyScore")
}

internal object PalParkLobby_Record_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PalParkLobby.CurrentRecordHolder)
}

/**
 * Not ported yet. Decomp `PalParkLobby_Daughter`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * GoToIfEq VAR_RESULT, 2, PalParkLobby_Daughter_IHopeYouDoBetter
 * GoToIfEq VAR_RESULT, 1, PalParkLobby_Daughter_YourCatchingShowWasFantastic
 * GoTo PalParkLobby_Daughter_CameToSeeCatchingShow
 * ```
 */
internal object PalParkLobby_Daughter : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_Daughter")
}

/**
 * Not ported yet. Decomp `PalParkLobby_Dad`:
 * ```
 * BufferPlayerName 0
 * NPCMessage PalParkLobby_Text_DaughterIsBigFan
 * End
 * ```
 */
internal object PalParkLobby_Dad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_Dad")
}

internal object PalParkLobby_ShowWatcherBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PalParkLobby.RareAndExoticPokemon)
}

internal object PalParkLobby_ComplaintsLady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PalParkLobby.RarePokemonTakeLonger)
}

/**
 * Not ported yet. Decomp `PalParkLobby_RecordGuy`:
 * ```
 * Call PalParkLobby_BufferRecord
 * NPCMessage PalParkLobby_Text_CurrentRecordHolder
 * End
 * ```
 */
internal object PalParkLobby_RecordGuy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_RecordGuy")
}

/**
 * Not ported yet. Decomp `PalParkLobby_OnFrame_ProfOak`:
 * ```
 * LockAll
 * ClearFlag FLAG_HIDE_ETERNA_CITY_SOUTH_HOUSE_PROF_OAK
 * SetVar VAR_CATCHING_SHOW_RECORD, 2000
 * ApplyMovement LOCALID_PROF_OAK, PalParkLobby_Movement_ProfOakNoticePlayer
 * WaitMovement
 * GetPlayerGender VAR_MAP_LOCAL_0x00
 * BufferPlayerName 0
 * GoToIfEq VAR_MAP_LOCAL_0x00, GENDER_MALE, PalParkLobby_ThisIsPalPark_PlayerMale
 * GoTo PalParkLobby_ThisIsPalPark_PlayerFemale
 * ```
 */
internal object PalParkLobby_OnFrame_ProfOak : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_OnFrame_ProfOak")
}

/**
 * Not ported yet. Decomp `PalParkLobby_PoketchAppLady`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_MAP_LOCAL_0x0A, 1, PalParkLobby_PoketchAppLady_JustReceivedKitchenTimer
 * GoToIfEq VAR_MAP_LOCAL_0x0A, 2, PalParkLobby_PoketchAppLady_JustReceivedColorChanger
 * CheckPoketchAppRegistered POKETCH_APPID_COLORCHANGER, VAR_RESULT
 * GoToIfEq VAR_RESULT, 1, PalParkLobby_PoketchAppLady_ReceivedAllPoketchApps
 * Message PalParkLobby_Text_PalParkIsScintillating
 * Message PalParkLobby_Text_NeverSeenPokemon
 * CheckPoketchAppRegistered POKETCH_APPID_KITCHENTIMER, VAR_RESULT
 * GoToIfEq VAR_RESULT, 1, PalParkLobby_PoketchAppLady_CheckKecleon
 * Message PalParkLobby_Text_PokemonThatJustEatsAndSleeps
 * CheckPartyHasSpecies VAR_RESULT, SPECIES_SNORLAX
 * GoToIfEq VAR_RESULT, 0, PalParkLobby_PoketchAppLady_DoesntHaveSpecies
 * Message PalParkLobby_Text_ShowSnorlaxForApp
 * SetVar VAR_0x8004, POKETCH_APPID_KITCHENTIMER
 * Common_GivePoketchApp
 * WaitButton
 * SetVar VAR_MAP_LOCAL_0x0A, 1
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object PalParkLobby_PoketchAppLady : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_PoketchAppLady")
}

/**
 * Not ported yet. Decomp `PalParkLobby_OnFrame_ExitPalPark`:
 * ```
 * LockAll
 * SetVar VAR_PAL_PARK_STATE, 0
 * ApplyMovement LOCALID_PLAYER, PalParkLobby_Movement_PlayerExitPalPark
 * WaitMovement
 * ApplyMovement LOCALID_WORKER, PalParkLobby_Movement_WorkerMoveBack
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object PalParkLobby_OnFrame_ExitPalPark : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_OnFrame_ExitPalPark")
}

/**
 * Not ported yet. Decomp `PalParkLobby_GBASlotGiftLady`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_MAP_LOCAL_0x09, 1, PalParkLobby_GBASlotGiftLady_JustReceivedGift
 * GetGBACartridgeVersion VAR_RESULT
 * GoToIfEq VAR_RESULT, VERSION_FIRERED, PalParkLobby_GBASlotGiftLady_FireRed
 * GoToIfEq VAR_RESULT, VERSION_LEAFGREEN, PalParkLobby_GBASlotGiftLady_LeafGreen
 * GoToIfEq VAR_RESULT, VERSION_SAPPHIRE, PalParkLobby_GBASlotGiftLady_Sapphire
 * GoToIfEq VAR_RESULT, VERSION_RUBY, PalParkLobby_GBASlotGiftLady_Ruby
 * GoToIfEq VAR_RESULT, VERSION_EMERALD, PalParkLobby_GBASlotGiftLady_Emerald
 * GoTo PalParkLobby_GBASlotGiftLady_NoGBAGame
 * End
 * ```
 */
internal object PalParkLobby_GBASlotGiftLady : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalParkLobby_GBASlotGiftLady")
}

/** Script ids on `MAP_HEADER_PAL_PARK_LOBBY`, keyed `region:bank:map:id`. */
internal val PalParkLobbyScripts: Map<String, Script> =
    mapOf(
        "3:1:137:1" to PalParkLobby_OnTransition,
        "3:1:137:2" to PalParkLobby_Worker,
        "3:1:137:3" to PalParkLobby_OnFrame_TallyScore,
        "3:1:137:4" to PalParkLobby_Record_Unused,
        "3:1:137:5" to PalParkLobby_Daughter,
        "3:1:137:6" to PalParkLobby_Dad,
        "3:1:137:7" to PalParkLobby_ShowWatcherBoy,
        "3:1:137:8" to PalParkLobby_ComplaintsLady,
        "3:1:137:9" to PalParkLobby_RecordGuy,
        "3:1:137:10" to PalParkLobby_OnFrame_ProfOak,
        "3:1:137:11" to PalParkLobby_PoketchAppLady,
        "3:1:137:12" to PalParkLobby_OnFrame_ExitPalPark,
        "3:1:137:13" to PalParkLobby_GBASlotGiftLady,
    )
