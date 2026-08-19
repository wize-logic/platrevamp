package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityObservatoryGate2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PastoriaCityObservatoryGate2F_Binocular`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * ShowMoney 20, 2
 * Message PastoriaCityObservatoryGate2F_Text_AskPut100InBinoculars
 * ShowYesNoMenu VAR_RESULT
 * CloseMessage
 * GoToIfEq VAR_RESULT, MENU_YES, PastoriaCityObservatoryGate2F_TryUseBinoculars
 * HideMoney
 * ReleaseAll
 * End
 * ```
 */
internal object PastoriaCityObservatoryGate2F_Binocular : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PastoriaCityObservatoryGate2F_Binocular")
}

internal object PastoriaCityObservatoryGate2F_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          PastoriaCityObservatoryGate2f
              .PastoriaCityObservatoryGate2F_Text_PokemonDifferFromYesterday)
}

internal object PastoriaCityObservatoryGate2F_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityObservatoryGate2f.PastoriaCityObservatoryGate2F_Text_YouCanSeePokemon)
}

internal object PastoriaCityObservatoryGate2F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityObservatoryGate2f.PastoriaCityObservatoryGate2F_Text_TakeQuickTrams)
}

internal object PastoriaCityObservatoryGate2F_Picnicker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityObservatoryGate2f.PastoriaCityObservatoryGate2F_Text_YouCanSinkInBog)
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_OBSERVATORY_GATE_2F`, keyed `region:bank:map:id`. */
internal val PastoriaCityObservatoryGate2fScripts: Map<String, Script> =
    mapOf(
        "3:0:126:1" to PastoriaCityObservatoryGate2F_Binocular,
        "3:0:126:2" to PastoriaCityObservatoryGate2F_AceTrainerF,
        "3:0:126:3" to PastoriaCityObservatoryGate2F_BugCatcher,
        "3:0:126:4" to PastoriaCityObservatoryGate2F_PokefanM,
        "3:0:126:5" to PastoriaCityObservatoryGate2F_Picnicker,
    )
