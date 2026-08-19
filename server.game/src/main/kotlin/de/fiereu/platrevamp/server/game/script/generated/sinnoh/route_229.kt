package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route229_PokefanM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ROUTE_229_NUGGET, Route229_ThoseAreMyNuggets
 * Message Route229_Text_MakeItUpWithThis
 * SetVar VAR_0x8004, ITEM_NUGGET
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route229_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_ROUTE_229_NUGGET
 * SetVar VAR_0x8004, ITEM_NUGGET
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Route229_ThoseAreMyNuggets
 * Message Route229_Text_TakeAnother
 * Common_GiveItemQuantity
 * GoTo Route229_ThoseAreMyNuggets
 * End
 * ```
 */
internal object Route229_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route229_PokefanM")
}

/**
 * Not ported yet. Decomp `Route229_ArrowSignpostResortArea`:
 * ```
 * ShowArrowSign Route229_Text_SignResortArea
 * End
 * ```
 */
internal object Route229_ArrowSignpostResortArea : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route229_ArrowSignpostResortArea")
}

/** Script ids on `MAP_HEADER_ROUTE_229`, keyed `region:bank:map:id`. */
internal val Route229Scripts: Map<String, Script> =
    mapOf(
        "3:1:151:1" to Route229_PokefanM,
        "3:1:151:2" to Route229_ArrowSignpostResortArea,
    )
