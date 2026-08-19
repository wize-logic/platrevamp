package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CelesticTownNorthHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CelesticTownNorthHouse_ExpertM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message CelesticTownNorthHouse_Text_LikeToKnowMesprit
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, CelesticTownNorthHouse_YouWouldnt
 * Message CelesticTownNorthHouse_Text_MespritInfo
 * GoTo CelesticTownNorthHouse_ExpertMEnd
 * End
 * ```
 */
internal object CelesticTownNorthHouse_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownNorthHouse_ExpertM")
}

/**
 * Not ported yet. Decomp `CelesticTownNorthHouse_Elder`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_GAME_COMPLETED, CelesticTownNorthHouse_IDidSomeResearch
 * GoToIfSet FLAG_FIRST_ARRIVAL_CANALAVE_CITY, CelesticTownNorthHouse_CelesticOldestTown
 * Message CelesticTownNorthHouse_Text_UsingSurfGoPlaces
 * GoTo CelesticTownNorthHouse_ElderEnd
 * End
 * ```
 */
internal object CelesticTownNorthHouse_Elder : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownNorthHouse_Elder")
}

internal object CelesticTownNorthHouse_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(CelesticTownNorthHouse.MySisterStudiesMyths)
}

internal object CelesticTownNorthHouse_Scroll : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CelesticTownNorthHouse.InvaluableScroll)
}

/**
 * Not ported yet. Decomp `CelesticTownNorthHouse_OnTransition`:
 * ```
 * End
 * ```
 */
internal object CelesticTownNorthHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownNorthHouse_OnTransition")
}

/**
 * Not ported yet. Decomp `CelesticTownNorthHouse_Book`:
 * ```
 * BufferPlayerName 0
 * NPCMessage CelesticTownNorthHouse_Text_OldBook
 * End
 * ```
 */
internal object CelesticTownNorthHouse_Book : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticTownNorthHouse_Book")
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN_NORTH_HOUSE`, keyed `region:bank:map:id`. */
internal val CelesticTownNorthHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:189:1" to CelesticTownNorthHouse_ExpertM,
        "3:1:189:2" to CelesticTownNorthHouse_Elder,
        "3:1:189:3" to CelesticTownNorthHouse_Lass,
        "3:1:189:4" to CelesticTownNorthHouse_Scroll,
        "3:1:189:5" to CelesticTownNorthHouse_OnTransition,
        "3:1:189:6" to CelesticTownNorthHouse_Book,
    )
