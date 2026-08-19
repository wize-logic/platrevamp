package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ForeignBuilding
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object ForeignBuilding_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ForeignBuilding.ThereDoISeeMyFather)
}

internal object ForeignBuilding_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ForeignBuilding.CraftingFatiguesOnesSpirit)
}

internal object ForeignBuilding_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ForeignBuilding.ItMakesEveryoneComeTogether)
}

internal object ForeignBuilding_OldWoman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ForeignBuilding.ThatPeopleAreLonelyIsNatural)
}

internal object ForeignBuilding_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ForeignBuilding.WordsThatNotEveryoneCanDescribe)
}

internal object ForeignBuilding_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ForeignBuilding.OnlyNaturalWeAreDifferent)
}

internal object ForeignBuilding_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ForeignBuilding.TheStrongMustShowRestraint)
}

internal object ForeignBuilding_Psychic : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ForeignBuilding.WeCannotReadMinds)
}

internal object ForeignBuilding_Lady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ForeignBuilding.BalanceIsWhatsNeeded)
}

/** Script ids on `MAP_HEADER_FOREIGN_BUILDING`, keyed `region:bank:map:id`. */
internal val ForeignBuildingScripts: Map<String, Script> =
    mapOf(
        "3:0:119:1" to ForeignBuilding_RuinManiac,
        "3:0:119:2" to ForeignBuilding_OldMan,
        "3:0:119:3" to ForeignBuilding_NinjaBoy,
        "3:0:119:4" to ForeignBuilding_OldWoman,
        "3:0:119:5" to ForeignBuilding_AceTrainerF,
        "3:0:119:6" to ForeignBuilding_PokefanF,
        "3:0:119:7" to ForeignBuilding_ExpertM,
        "3:0:119:8" to ForeignBuilding_Psychic,
        "3:0:119:9" to ForeignBuilding_Lady,
    )
