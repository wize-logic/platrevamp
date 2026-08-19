package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.dialog.generated.sinnoh.SnowpointCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SnowpointCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_SNOWPOINT_NURSE
 * End
 * ```
 */
internal object SnowpointCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SnowpointCityPokecenter1F_Nurse")
}

internal object SnowpointCityPokecenter1F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SnowpointCityPokecenter1f.SnowpointCityPokecenter1F_Text_IcePokemonAroundSnowpoint)
}

internal object SnowpointCityPokecenter1F_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SnowpointCityPokecenter1f.SnowpointCityPokecenter1F_Text_SnowSwallowsSound)
}

internal object SnowpointCityPokecenter1F_Psyduck : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SnowpointCityPokecenter1f.SnowpointCityPokecenter1F_Text_PsyduckCry)
}

internal object SnowpointCityPokecenter1F_Maylene : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.ICICLE)) {
      ctx.say(SnowpointCityPokecenter1f.SnowpointCityPokecenter1F_Text_ThatsTheIcicleBadge)
      return
    }
    val face =
        when (ctx.facingDirection) {
          Direction.LEFT -> MovementStep.FACE_RIGHT
          Direction.RIGHT -> MovementStep.FACE_LEFT
          else -> MovementStep.FACE_DOWN
        }
    ctx.moveNpc(MAYLENE, face)
    ctx.say(SnowpointCityPokecenter1f.SnowpointCityPokecenter1F_Text_IAdmireCandice)
  }
}

/** Script ids on `MAP_HEADER_SNOWPOINT_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val SnowpointCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:168:1" to SnowpointCityPokecenter1F_Nurse,
        "3:0:168:2" to SnowpointCityPokecenter1F_Lass,
        "3:0:168:3" to SnowpointCityPokecenter1F_BattleGirl,
        "3:0:168:4" to SnowpointCityPokecenter1F_Psyduck,
        "3:0:168:5" to SnowpointCityPokecenter1F_Maylene,
    )

private const val MAYLENE = 4
