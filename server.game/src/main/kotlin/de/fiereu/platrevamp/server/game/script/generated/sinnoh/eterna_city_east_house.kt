package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityEastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object EternaCityEastHouse_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCityEastHouse.EternaCameToBeLongAgo)
}

internal object EternaCityEastHouse_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCityEastHouse.HaveYouSeenStatue)
}

/**
 * Not ported yet. Decomp `EternaCityEastHouse_PokemonBreederM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message EternaCityEastHouse_Text_WantToKnowWhatPlateSaid
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, EternaCityEastHouse_DontFeelObligated
 * Message EternaCityEastHouse_Text_FirstInscriptionLikeThisHearOther
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, EternaCityEastHouse_DontFeelObligated
 * Message EternaCityEastHouse_Text_SecondInscriptionWentLikeThis
 * GoTo EternaCityEastHouse_PokemonBreederMEnd
 * End
 * ```
 */
internal object EternaCityEastHouse_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityEastHouse_PokemonBreederM")
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val EternaCityEastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:83:1" to EternaCityEastHouse_ExpertM,
        "3:0:83:2" to EternaCityEastHouse_ExpertF,
        "3:0:83:3" to EternaCityEastHouse_PokemonBreederM,
    )
