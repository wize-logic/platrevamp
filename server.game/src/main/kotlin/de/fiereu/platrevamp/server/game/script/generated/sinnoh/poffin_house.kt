package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PoffinHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PoffinHouse_Idol : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PoffinHouse.AdviceOnCookingPoffins)
}

internal object PoffinHouse_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PoffinHouse.HaveYouGotSomeBerries)
}

internal object PoffinHouse_OldWoman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PoffinHouse.EatingMakesPeopleHappy)
}

internal object PoffinHouse_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PoffinHouse.ICanCookWithFriends)
}

/**
 * Not ported yet. Decomp `PoffinHouse_OnResume`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_THREE_CHEERS_FOR_POFFIN_CORNER, VAR_MAP_LOCAL_0x00
 * GoToIfNe VAR_MAP_LOCAL_0x00, FALSE, PoffinHouse_ShowReporter
 * CallIfUnset FLAG_HIDE_POFFIN_HOUSE_REPORTER, PoffinHouse_HideReporter
 * End
 * ```
 */
internal object PoffinHouse_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PoffinHouse_OnResume")
}

/**
 * Not ported yet. Decomp `PoffinHouse_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_THREE_CHEERS_FOR_POFFIN_CORNER, VAR_MAP_LOCAL_0x00
 * CallIfEq VAR_MAP_LOCAL_0x00, FALSE, PoffinHouse_HideReporter
 * End
 * ```
 */
internal object PoffinHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PoffinHouse_OnTransition")
}

/** Script ids on `MAP_HEADER_POFFIN_HOUSE`, keyed `region:bank:map:id`. */
internal val PoffinHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:116:1" to PoffinHouse_Idol,
        "3:0:116:2" to PoffinHouse_OldMan,
        "3:0:116:3" to PoffinHouse_OldWoman,
        "3:0:116:4" to PoffinHouse_SchoolKidF,
        "3:0:116:5" to PoffinHouse_OnResume,
        "3:0:116:6" to PoffinHouse_OnTransition,
    )
