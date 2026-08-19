package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GlobalTerminal3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GlobalTerminal3F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object GlobalTerminal3F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal3F_Dummy1")
}

internal object GlobalTerminal3F_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_SeePeopleLovePokemon)
}

internal object GlobalTerminal3F_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_ThisIsAGreatIdea)
}

internal object GlobalTerminal3F_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_ThisBattleVideoRocks)
}

internal object GlobalTerminal3F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_BattleVideosOfClefairy)
}

internal object GlobalTerminal3F_Camper : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_WhatAnAmazingCollection)
}

internal object GlobalTerminal3F_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_TreatToBattleVideos)
}

internal object GlobalTerminal3F_Clown : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_MyFavoriteBattleVideo)
}

internal object GlobalTerminal3F_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_AlphabetRapJubilife)
}

internal object GlobalTerminal3F_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal3f.GlobalTerminal3F_Text_Hiker2FIsBrother)
}

internal object GlobalTerminal3F_BgSignWarp1F : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GlobalTerminal3f.GlobalTerminal3F_Text_WarpsTo1F)
}

internal object GlobalTerminal3F_BgSignWarp2F : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GlobalTerminal3f.GlobalTerminal3F_Text_WarpsTo2F)
}

/**
 * Not ported yet. Decomp `GlobalTerminal3F_BattleVideosMachine`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8005, 2
 * GoTo GlobalTerminal3F_BattleVideosMenu
 * End
 * ```
 */
internal object GlobalTerminal3F_BattleVideosMachine : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal3F_BattleVideosMachine")
}

/** Script ids on `MAP_HEADER_GLOBAL_TERMINAL_3F`, keyed `region:bank:map:id`. */
internal val GlobalTerminal3fScripts: Map<String, Script> =
    mapOf(
        "3:2:56:1" to GlobalTerminal3F_Dummy1,
        "3:2:56:2" to GlobalTerminal3F_Youngster,
        "3:2:56:3" to GlobalTerminal3F_SchoolKidF,
        "3:2:56:4" to GlobalTerminal3F_AceTrainerM,
        "3:2:56:5" to GlobalTerminal3F_PokefanM,
        "3:2:56:6" to GlobalTerminal3F_Camper,
        "3:2:56:7" to GlobalTerminal3F_Gentleman,
        "3:2:56:8" to GlobalTerminal3F_Clown,
        "3:2:56:9" to GlobalTerminal3F_Guitarist,
        "3:2:56:10" to GlobalTerminal3F_Hiker,
        "3:2:56:11" to GlobalTerminal3F_BgSignWarp1F,
        "3:2:56:12" to GlobalTerminal3F_BgSignWarp2F,
        "3:2:56:13" to GlobalTerminal3F_BattleVideosMachine,
    )
