package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityEastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PastoriaCityEastHouse_MoveManiac`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferItemNameWithArticle 4, ITEM_HEART_SCALE
 * GoToIfUnset FLAG_TALKED_TO_PASTORIA_CITY_EAST_HOUSE_MOVE_MANIAC, PastoriaCityEastHouse_CheckHeartScale
 * CheckItem ITEM_HEART_SCALE, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, PastoriaCityEastHouse_ComeBackWithHeartScale
 * GoTo PastoriaCityEastHouse_TryTeachMove
 * ```
 */
internal object PastoriaCityEastHouse_MoveManiac : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityEastHouse_MoveManiac")
}

internal object PastoriaCityEastHouse_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityEastHouse.NewspaperGivesHeartScales)
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_EAST_HOUSE`, keyed `region:bank:map:id`. */
internal val PastoriaCityEastHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:129:1" to PastoriaCityEastHouse_MoveManiac,
        "3:0:129:2" to PastoriaCityEastHouse_Youngster,
    )
