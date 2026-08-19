package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.MiningMuseum
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MiningMuseum_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(MiningMuseum.WelcomeToMuseum)
}

/**
 * Not ported yet. Decomp `MiningMuseum_FossilResearcher`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_MAP_LOCAL_0x01, MiningMuseum_ExtractingPokemon
 * Message MiningMuseum_Text_FossilResearcherGreeting
 * GoToIfUnset FLAG_RECEIVED_EXPLORER_KIT, MiningMuseum_NotYetReady
 * GoToIfNe VAR_REVIVED_POKEMON_SPECIES, 0, MiningMuseum_PokemonRevival
 * GetFossilCount VAR_0x8000
 * GoToIfEq VAR_0x8000, 0, MiningMuseum_NoFossils
 * Message MiningMuseum_Text_ShallIReviveFossil
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, MiningMuseum_DeclinedRevival
 * GoToIfEq VAR_0x8000, 1, MiningMuseum_SingleFossilRevival
 * SetVar VAR_0x8001, 0
 * CheckItem ITEM_OLD_AMBER, 1, VAR_RESULT
 * AddVar VAR_0x8001, VAR_RESULT
 * CheckItem ITEM_HELIX_FOSSIL, 1, VAR_RESULT
 * AddVar VAR_0x8001, VAR_RESULT
 * CheckItem ITEM_DOME_FOSSIL, 1, VAR_RESULT
 * AddVar VAR_0x8001, VAR_RESULT
 * CheckItem ITEM_ROOT_FOSSIL, 1, VAR_RESULT
 * AddVar VAR_0x8001, VAR_RESULT
 * CheckItem ITEM_CLAW_FOSSIL, 1, VAR_RESULT
 * AddVar VAR_0x8001, VAR_RESULT
 * CheckItem ITEM_ARMOR_FOSSIL, 1, VAR_RESULT
 * AddVar VAR_0x8001, VAR_RESULT
 * CheckItem ITEM_SKULL_FOSSIL, 1, VAR_RESULT
 * AddVar VAR_0x8001, VAR_RESULT
 * GoToIfEq VAR_0x8001, 1, MiningMuseum_SingleFossilRevival
 * SetVar VAR_0x8004, 0
 * SetVar VAR_0x8005, 0
 * InitGlobalTextMenu 1, 1, 0, VAR_0x8003
 * ```
 */
internal object MiningMuseum_FossilResearcher : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port MiningMuseum_FossilResearcher")
}

internal object MiningMuseum_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(MiningMuseum.CoalExhibit1)
}

internal object MiningMuseum_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(MiningMuseum.CoalExhibit2)
}

internal object MiningMuseum_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(MiningMuseum.MineExtendsUnderSea)
}

internal object MiningMuseum_HowCoalIsMade1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(MiningMuseum.HowCoalIsMade1)
}

internal object MiningMuseum_HowCoalIsMade2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(MiningMuseum.HowCoalIsMade2)
}

internal object MiningMuseum_HowCoalIsMade3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(MiningMuseum.HowCoalIsMade3)
}

internal object MiningMuseum_DisplayCoalDifferentRegions : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(MiningMuseum.SamplesDifferentRegions)
}

internal object MiningMuseum_DisplayCategorizedSamples : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(MiningMuseum.CategorizedCoalSamples)
}

internal object MiningMuseum_DisplayLamps : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(MiningMuseum.MiningLamps)
}

internal object MiningMuseum_DisplayTools : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(MiningMuseum.MiningTools)
}

internal object MiningMuseum_DisplayItems : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(MiningMuseum.MineWorkerItems)
}

internal object MiningMuseum_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(MiningMuseum.UndergroundManInfo)
}

internal object MiningMuseum_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(MiningMuseum.MiningRequiresStrongMind)
}

internal object MiningMuseum_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(MiningMuseum.MineHistory)
}

/** Script ids on `MAP_HEADER_MINING_MUSEUM`, keyed `region:bank:map:id`. */
internal val MiningMuseumScripts: Map<String, Script> =
    mapOf(
        "3:0:59:1" to MiningMuseum_AceTrainerF,
        "3:0:59:2" to MiningMuseum_FossilResearcher,
        "3:0:59:3" to MiningMuseum_Hiker,
        "3:0:59:4" to MiningMuseum_Twin,
        "3:0:59:5" to MiningMuseum_SchoolKidM,
        "3:0:59:6" to MiningMuseum_HowCoalIsMade1,
        "3:0:59:7" to MiningMuseum_HowCoalIsMade2,
        "3:0:59:8" to MiningMuseum_HowCoalIsMade3,
        "3:0:59:9" to MiningMuseum_DisplayCoalDifferentRegions,
        "3:0:59:10" to MiningMuseum_DisplayCategorizedSamples,
        "3:0:59:11" to MiningMuseum_DisplayLamps,
        "3:0:59:12" to MiningMuseum_DisplayTools,
        "3:0:59:13" to MiningMuseum_DisplayItems,
        "3:0:59:14" to MiningMuseum_PokemonBreederF,
        "3:0:59:15" to MiningMuseum_Collector,
        "3:0:59:16" to MiningMuseum_ExpertM,
    )
