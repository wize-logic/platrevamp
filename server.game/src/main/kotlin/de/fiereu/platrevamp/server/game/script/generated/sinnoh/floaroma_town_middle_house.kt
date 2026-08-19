package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FloaromaTownMiddleHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object FloaromaTownMiddleHouse_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FloaromaTownMiddleHouse.FloaromaTownWasBarren)
}

/**
 * Not ported yet. Decomp `FloaromaTownMiddleHouse_Twin`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_FLOAROMA_TOWN_MIDDLE_HOUSE_TM88, FloaromaTownMiddleHouse_UsingPluckEatsBerry
 * Message FloaromaTownMiddleHouse_Text_CuteHowPokemonPluckBerries
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, FloaromaTownMiddleHouse_HeresTMForPluck
 * GoToIfEq VAR_RESULT, MENU_NO, FloaromaTownMiddleHouse_IJustLikeWeirdThings
 * End
 * ```
 */
internal object FloaromaTownMiddleHouse_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FloaromaTownMiddleHouse_Twin")
}

/**
 * Not ported yet. Decomp `FloaromaTownMiddleHouse_Clefairy`:
 * ```
 * PokemonCryAndMessage SPECIES_CLEFAIRY, FloaromaTownMiddleHouse_Text_ClefairyCry
 * End
 * ```
 */
internal object FloaromaTownMiddleHouse_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FloaromaTownMiddleHouse_Clefairy")
}

/** Script ids on `MAP_HEADER_FLOAROMA_TOWN_MIDDLE_HOUSE`, keyed `region:bank:map:id`. */
internal val FloaromaTownMiddleHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:176:1" to FloaromaTownMiddleHouse_PokemonBreederF,
        "3:1:176:2" to FloaromaTownMiddleHouse_Twin,
        "3:1:176:3" to FloaromaTownMiddleHouse_Clefairy,
    )
