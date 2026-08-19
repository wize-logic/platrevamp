package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GameCorner
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_0`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 0
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_0 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_0")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_1`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 1
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_1")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_2`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 2
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_2")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_3`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 3
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_3")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_4`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 4
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_4 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_4")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_5`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 5
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_5 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_5")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_6`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 6
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_6 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_6")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_7`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 7
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_7 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_7")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_8`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 8
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_8 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_8")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_9`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 9
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_9 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_9")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_10`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 10
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_10 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_10")
}

/**
 * Not ported yet. Decomp `GameCorner_SlotMachine_11`:
 * ```
 * SetVar LOCAL_VAR_SLOT_MACHINE_ID, 11
 * GoTo GameCorner_SlotMachine
 * ```
 */
internal object GameCorner_SlotMachine_11 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_SlotMachine_11")
}

/**
 * Not ported yet. Decomp `GameCorner_CoinsClerk`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message GameCorner_Text_WelcomeToGameCorner
 * CheckItem ITEM_COIN_CASE, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, GameCorner_CoinsClerk_NoCoinCase
 * GoToIfSet FLAG_RECEIVED_GAME_CORNER_TM64, GameCorner_CoinsClerk_ShowCoinsAndMoney
 * GoToIfSet FLAG_SAVED_GAME_CORNER_TM64, GameCorner_CoinsClerk_CheckIfCanGiveTM64
 * CheckBonusRoundStreak VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, GameCorner_CoinsClerk_ShowCoinsAndMoney
 * GoTo GameCorner_CoinsClerk_CheckIfCanGiveTM64
 * End
 * ```
 */
internal object GameCorner_CoinsClerk : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_CoinsClerk")
}

internal object GameCorner_LadyExplainSlotMachines : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GameCorner.ExplainSlotMachines)
}

/**
 * Not ported yet. Decomp `GameCorner_OldMan20Coins`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckItem ITEM_COIN_CASE, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, GameCorner_OldMan20Coins_NoCoinCase
 * GoToIfSet FLAG_RECEIVED_GAME_CORNER_20_COINS_OLD_MAN, GameCorner_OldMan20Coins_LineUpClefairy
 * GoToIfCannotAddCoins 20, GameCorner_OldMan20Coins_LineUpClefairy
 * SetFlag FLAG_RECEIVED_GAME_CORNER_20_COINS_OLD_MAN
 * BufferPlayerName 0
 * Message GameCorner_Text_IveBeenWinningATonToday
 * WaitButton
 * PlaySE SEQ_SE_PL_COIN_sseq
 * AddCoins 20
 * WaitSE SEQ_SE_PL_COIN_sseq
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object GameCorner_OldMan20Coins : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_OldMan20Coins")
}

/**
 * Not ported yet. Decomp `GameCorner_Farmer`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckItem ITEM_COIN_CASE, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, GameCorner_Farmer_NoCoinCase
 * GoToIfSet FLAG_RECEIVED_GAME_CORNER_50_COINS_FARMER, GameCorner_Farmer_CannotAddCoins
 * GoToIfCannotAddCoins 50, GameCorner_Farmer_CannotAddCoins
 * SetFlag FLAG_RECEIVED_GAME_CORNER_50_COINS_FARMER
 * BufferPlayerName 0
 * Message GameCorner_Text_ItsACarnival
 * WaitButton
 * PlaySE SEQ_SE_PL_COIN_sseq
 * AddCoins 50
 * WaitSE SEQ_SE_PL_COIN_sseq
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object GameCorner_Farmer : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_Farmer")
}

internal object GameCorner_Worker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GameCorner.IWantCoinsOfCourse)
}

internal object GameCorner_LadyPokeBalls : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GameCorner.WhenAPokeBallAppears)
}

internal object GameCorner_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GameCorner.AFriendScoredTonOfCoins)
}

internal object GameCorner_MaylenesDad : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GameCorner.NothingGoingMyWay)
}

/**
 * Not ported yet. Decomp `GameCorner_BgSignBonusRounds`:
 * ```
 * GoToIfGt VAR_CONSECUTIVE_BONUS_ROUND_WINS, 999, GameCorner_BgSignBonusRounds_GreaterThan999
 * BufferNumber 0, VAR_CONSECUTIVE_BONUS_ROUND_WINS
 * EventMessage GameCorner_Text_ShootFor10
 * End
 * ```
 */
internal object GameCorner_BgSignBonusRounds : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_BgSignBonusRounds")
}

/**
 * Not ported yet. Decomp `GameCorner_Looker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_ARRESTED_CHARON_STARK_MOUNTAIN, GameCorner_Looker_PostStarkMountain
 * Message GameCorner_Text_Looker
 * GoTo GameCorner_Looker_End
 * End
 * ```
 */
internal object GameCorner_Looker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GameCorner_Looker")
}

/** Script ids on `MAP_HEADER_GAME_CORNER`, keyed `region:bank:map:id`. */
internal val GameCornerScripts: Map<String, Script> =
    mapOf(
        "3:0:136:1" to GameCorner_SlotMachine_0,
        "3:0:136:2" to GameCorner_SlotMachine_1,
        "3:0:136:3" to GameCorner_SlotMachine_2,
        "3:0:136:4" to GameCorner_SlotMachine_3,
        "3:0:136:5" to GameCorner_SlotMachine_4,
        "3:0:136:6" to GameCorner_SlotMachine_5,
        "3:0:136:7" to GameCorner_SlotMachine_6,
        "3:0:136:8" to GameCorner_SlotMachine_7,
        "3:0:136:9" to GameCorner_SlotMachine_8,
        "3:0:136:10" to GameCorner_SlotMachine_9,
        "3:0:136:11" to GameCorner_SlotMachine_10,
        "3:0:136:12" to GameCorner_SlotMachine_11,
        "3:0:136:13" to GameCorner_CoinsClerk,
        "3:0:136:14" to GameCorner_LadyExplainSlotMachines,
        "3:0:136:15" to GameCorner_OldMan20Coins,
        "3:0:136:16" to GameCorner_Farmer,
        "3:0:136:17" to GameCorner_Worker,
        "3:0:136:18" to GameCorner_LadyPokeBalls,
        "3:0:136:19" to GameCorner_Guitarist,
        "3:0:136:20" to GameCorner_MaylenesDad,
        "3:0:136:21" to GameCorner_BgSignBonusRounds,
        "3:0:136:22" to GameCorner_Looker,
    )
