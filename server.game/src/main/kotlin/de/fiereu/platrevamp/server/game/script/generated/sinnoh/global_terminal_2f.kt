package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GlobalTerminal2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GlobalTerminal2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object GlobalTerminal2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal2F_Dummy1")
}

internal object GlobalTerminal2F_Artist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_ThisIsDiscriminatory)
}

internal object GlobalTerminal2F_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_SneakingAPeek)
}

internal object GlobalTerminal2F_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_DidYouKnow)
}

internal object GlobalTerminal2F_Idol : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_IVisitEveryDay)
}

internal object GlobalTerminal2F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_ThisIsAlmostScandalous)
}

internal object GlobalTerminal2F_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_CombinationWasWonderful)
}

internal object GlobalTerminal2F_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_DifferentImpressions)
}

internal object GlobalTerminal2F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_BackdropFromNiceLady)
}

internal object GlobalTerminal2F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GlobalTerminal2f.GlobalTerminal2F_Text_ILikeSneakingGlances)
}

internal object GlobalTerminal2F_BgSignWarp1F : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GlobalTerminal2f.GlobalTerminal2F_Text_WarpsTo1F)
}

internal object GlobalTerminal2F_BgSignWarp3F : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(GlobalTerminal2f.GlobalTerminal2F_Text_WarpsTo3F)
}

/**
 * Not ported yet. Decomp `GlobalTerminal2F_BoxDataMachine`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8005, 6
 * GoTo GlobalTerminal2F_BoxDataMenu
 * End
 * ```
 */
internal object GlobalTerminal2F_BoxDataMachine : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal2F_BoxDataMachine")
}

/**
 * Not ported yet. Decomp `GlobalTerminal2F_DressUpDataMachine`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8005, 5
 * GoTo GlobalTerminal2F_DressUpDataMenu
 * End
 * ```
 */
internal object GlobalTerminal2F_DressUpDataMachine : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GlobalTerminal2F_DressUpDataMachine")
}

/** Script ids on `MAP_HEADER_GLOBAL_TERMINAL_2F`, keyed `region:bank:map:id`. */
internal val GlobalTerminal2fScripts: Map<String, Script> =
    mapOf(
        "3:2:55:1" to GlobalTerminal2F_Dummy1,
        "3:2:55:2" to GlobalTerminal2F_Artist,
        "3:2:55:3" to GlobalTerminal2F_Hiker,
        "3:2:55:4" to GlobalTerminal2F_BattleGirl,
        "3:2:55:5" to GlobalTerminal2F_Idol,
        "3:2:55:6" to GlobalTerminal2F_ExpertF,
        "3:2:55:7" to GlobalTerminal2F_PokefanF,
        "3:2:55:8" to GlobalTerminal2F_Beauty,
        "3:2:55:9" to GlobalTerminal2F_Lass,
        "3:2:55:10" to GlobalTerminal2F_Twin,
        "3:2:55:11" to GlobalTerminal2F_BgSignWarp1F,
        "3:2:55:12" to GlobalTerminal2F_BgSignWarp3F,
        "3:2:55:13" to GlobalTerminal2F_BoxDataMachine,
        "3:2:55:14" to GlobalTerminal2F_DressUpDataMachine,
    )
