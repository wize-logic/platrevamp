package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FightAreaMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FightAreaMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object FightAreaMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightAreaMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `FightAreaMart_Dummy2`:
 * ```
 * End
 * ```
 */
internal object FightAreaMart_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightAreaMart_Dummy2")
}

/**
 * Not ported yet. Decomp `FightAreaMart_Socialite`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_FIGHT_AREA_MART_SCOPE_LENS, FightAreaMart_DilemmaEveryTime
 * Message FightAreaMart_Text_HoldWhatItems
 * SetVar VAR_0x8004, ITEM_SCOPE_LENS
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, FightAreaMart_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_FIGHT_AREA_MART_SCOPE_LENS
 * GoTo FightAreaMart_DilemmaEveryTime
 * End
 * ```
 */
internal object FightAreaMart_Socialite : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightAreaMart_Socialite")
}

internal object FightAreaMart_Clown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightAreaMart.TheyDontSellThat)
}

/** Script ids on `MAP_HEADER_FIGHT_AREA_MART`, keyed `region:bank:map:id`. */
internal val FightAreaMartScripts: Map<String, Script> =
    mapOf(
        "3:0:191:1" to FightAreaMart_CommonVendor,
        "3:0:191:2" to FightAreaMart_Dummy2,
        "3:0:191:3" to FightAreaMart_Socialite,
        "3:0:191:4" to FightAreaMart_Clown,
    )
