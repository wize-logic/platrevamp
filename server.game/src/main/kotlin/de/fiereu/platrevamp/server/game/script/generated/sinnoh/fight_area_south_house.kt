package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FightAreaSouthHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object FightAreaSouthHouse_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FightAreaSouthHouse.AttractedHardiestTrainers)
}

internal object FightAreaSouthHouse_OldWoman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightAreaSouthHouse.EarlyEccentrics)
}

/**
 * Not ported yet. Decomp `FightAreaSouthHouse_Torchic`:
 * ```
 * PokemonCryAndMessage SPECIES_TORCHIC, FightAreaSouthHouse_Text_TorchicCry
 * End
 * ```
 */
internal object FightAreaSouthHouse_Torchic : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightAreaSouthHouse_Torchic")
}

/**
 * Not ported yet. Decomp `FightAreaSouthHouse_ItemExpert`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message FightAreaSouthHouse_Text_IAmTheItemExpert
 * GoTo FightAreaSouthHouse_DescribeWhichItem
 * End
 * ```
 */
internal object FightAreaSouthHouse_ItemExpert : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightAreaSouthHouse_ItemExpert")
}

/** Script ids on `MAP_HEADER_FIGHT_AREA_SOUTH_HOUSE`, keyed `region:bank:map:id`. */
internal val FightAreaSouthHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:195:1" to FightAreaSouthHouse_OldMan,
        "3:0:195:2" to FightAreaSouthHouse_OldWoman,
        "3:0:195:3" to FightAreaSouthHouse_Torchic,
        "3:0:195:4" to FightAreaSouthHouse_ItemExpert,
    )
