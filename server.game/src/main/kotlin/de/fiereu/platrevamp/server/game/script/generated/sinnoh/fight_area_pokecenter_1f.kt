package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FightAreaPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FightAreaPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_FIGHT_AREA_NURSE
 * End
 * ```
 */
internal object FightAreaPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightAreaPokecenter1F_Nurse")
}

internal object FightAreaPokecenter1F_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FightAreaPokecenter1f.FightAreaPokecenter1F_Text_BattleFrontiersTough)
}

internal object FightAreaPokecenter1F_Waitress : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FightAreaPokecenter1f.FightAreaPokecenter1F_Text_BestTrainersAtBattleZone)
}

internal object FightAreaPokecenter1F_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FightAreaPokecenter1f.FightAreaPokecenter1F_Text_ToToughenMyself)
}

/** Script ids on `MAP_HEADER_FIGHT_AREA_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val FightAreaPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:189:1" to FightAreaPokecenter1F_Nurse,
        "3:0:189:2" to FightAreaPokecenter1F_Guitarist,
        "3:0:189:3" to FightAreaPokecenter1F_Waitress,
        "3:0:189:4" to FightAreaPokecenter1F_BlackBelt,
    )
