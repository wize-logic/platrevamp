package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedBattleParkExchangeServiceCorner
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleParkExchangeServiceCorner_MaidNorth`:
 * ```
 * GoTo BattleParkExchangeServiceCorner_PokeMartFrontierLeft
 * ```
 */
internal object BattleParkExchangeServiceCorner_MaidNorth : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleParkExchangeServiceCorner_MaidNorth")
}

/**
 * Not ported yet. Decomp `BattleParkExchangeServiceCorner_MaidSouth`:
 * ```
 * GoTo BattleParkExchangeServiceCorner_PokeMartFrontierRight
 * ```
 */
internal object BattleParkExchangeServiceCorner_MaidSouth : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleParkExchangeServiceCorner_MaidSouth")
}

internal object BattleParkExchangeServiceCorner_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          UnusedBattleParkExchangeServiceCorner.BattleParkExchangeServiceCorner_Text_WhatToGetToday)
}

internal object BattleParkExchangeServiceCorner_Socialite : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          UnusedBattleParkExchangeServiceCorner
              .BattleParkExchangeServiceCorner_Text_IMostCareAboutPower)
}

internal object BattleParkExchangeServiceCorner_Roughneck : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          UnusedBattleParkExchangeServiceCorner.BattleParkExchangeServiceCorner_Text_GrabPrizesHere)
}

internal object BattleParkExchangeServiceCorner_Cowgirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          UnusedBattleParkExchangeServiceCorner
              .BattleParkExchangeServiceCorner_Text_GirlIsLittleTerror)
}

internal object BattleParkExchangeServiceCorner_Clown : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          UnusedBattleParkExchangeServiceCorner
              .BattleParkExchangeServiceCorner_Text_BuildingIsSoGrand)
}

/**
 * Not ported yet. Decomp `BattleParkExchangeServiceCorner_TwinAndExpertF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message BattleParkExchangeServiceCorner_Text_HaveThisGrandma
 * Message BattleParkExchangeServiceCorner_Text_ThankYouDear
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object BattleParkExchangeServiceCorner_TwinAndExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleParkExchangeServiceCorner_TwinAndExpertF")
}

/**
 * Script ids on `MAP_HEADER_UNUSED_BATTLE_PARK_EXCHANGE_SERVICE_CORNER`, keyed
 * `region:bank:map:id`.
 */
internal val UnusedBattleParkExchangeServiceCornerScripts: Map<String, Script> =
    mapOf(
        "3:1:67:1" to BattleParkExchangeServiceCorner_MaidNorth,
        "3:1:67:2" to BattleParkExchangeServiceCorner_MaidSouth,
        "3:1:67:3" to BattleParkExchangeServiceCorner_Gentleman,
        "3:1:67:4" to BattleParkExchangeServiceCorner_Socialite,
        "3:1:67:5" to BattleParkExchangeServiceCorner_Roughneck,
        "3:1:67:6" to BattleParkExchangeServiceCorner_Cowgirl,
        "3:1:67:7" to BattleParkExchangeServiceCorner_Clown,
        "3:1:67:8" to BattleParkExchangeServiceCorner_TwinAndExpertF,
        "3:1:67:9" to BattleParkExchangeServiceCorner_TwinAndExpertF,
    )
