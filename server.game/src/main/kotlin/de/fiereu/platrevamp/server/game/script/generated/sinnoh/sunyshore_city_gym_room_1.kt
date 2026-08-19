package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SunyshoreCityGymRoom1
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** The gears again, and the same answer: they are map blocks and this side moves no blocks. */
internal object SunyshoreGymRoom1_Init : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.setVar(SinnohVars.VAR_MAP_LOCAL_0x00, 0)
}

internal object SunyshoreGymRoom1_Button : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object SunyshoreGymRoom1_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.BEACON))
              SunyshoreCityGymRoom1.SunyshoreGymRoom1_Text_GymGuideAfterBadge
          else SunyshoreCityGymRoom1.SunyshoreGymRoom1_Text_GymGuideBeforeBadge)
}

/** The statue has a third thing to say once the rival has been here too. */
internal object SunyshoreGymRoom1_GymStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          when {
            !ctx.hasBadge(Badge.BEACON) ->
                SunyshoreCityGymRoom1.SunyshoreGymRoom1_Text_GymStatue_BeforeBadge
            ctx.getVar(SinnohVars.VAR_RIVAL_BEAT_SUNYSHORE_GYM) >= 1 ->
                SunyshoreCityGymRoom1.SunyshoreGymRoom1_Text_GymStatue_AfterRivalBadge
            else -> SunyshoreCityGymRoom1.SunyshoreGymRoom1_Text_GymStatue_AfterBadge
          })
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_1`, keyed `region:bank:map:id`. */
internal val SunyshoreCityGymRoom1Scripts: Map<String, Script> =
    mapOf(
        "3:0:154:1" to SunyshoreGymRoom1_Init,
        "3:0:154:2" to SunyshoreGymRoom1_Button,
        "3:0:154:3" to SunyshoreGymRoom1_GymGuide,
        "3:0:154:4" to SunyshoreGymRoom1_GymStatue,
    )
