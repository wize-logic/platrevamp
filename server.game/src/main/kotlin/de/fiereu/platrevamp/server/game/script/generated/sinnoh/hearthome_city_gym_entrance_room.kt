package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCityGymEntranceRoom
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** The guide who explains the quiz doors, and who will explain them again if asked. */
internal object HearthomeGym_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.RELIC)) {
      ctx.say(HearthomeCityGymEntranceRoom.HearthomeGym_Text_GymGuideAfterBadge)
      return
    }
    ctx.say(
        if (ctx.askYesNo(HearthomeCityGymEntranceRoom.HearthomeGym_Text_GymGuideHearLongSpielAgain))
            HearthomeCityGymEntranceRoom.HearthomeGym_Text_GymGuideExplanation
        else HearthomeCityGymEntranceRoom.HearthomeGym_Text_GymGuideGoGetEm)
  }
}

internal object HearthomeGym_GymStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          if (ctx.hasBadge(Badge.RELIC))
              HearthomeCityGymEntranceRoom.HearthomeGym_Text_GymStatueAfterBadge
          else HearthomeCityGymEntranceRoom.HearthomeGym_Text_GymStatueBeforeBadge)
}

/** He comes over the first time and goes back, which is what retires the frame script. */
internal object HearthomeGym_OnFrame_FirstVisit : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveNpc(GYM_GUIDE, MovementStep.DELAY_8, MovementStep.WALK_LEFT, MovementStep.WALK_DOWN)
    ctx.sayNpc(GYM_GUIDE, HearthomeCityGymEntranceRoom.HearthomeGym_Text_GymGuideInitialVisit)
    ctx.moveNpc(GYM_GUIDE, MovementStep.WALK_UP, MovementStep.WALK_RIGHT, MovementStep.FACE_DOWN)
    ctx.setVar(SinnohVars.VAR_HAS_ENTERED_HEARTHOME_GYM_BEFORE, 1)
  }
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_GYM_ENTRANCE_ROOM`, keyed `region:bank:map:id`. */
internal val HearthomeCityGymEntranceRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:88:1" to HearthomeGym_GymGuide,
        "3:0:88:2" to HearthomeGym_GymStatue,
        "3:0:88:3" to HearthomeGym_OnFrame_FirstVisit,
    )

/** `LOCALID_GYM_GUIDE`, the room's only object event. */
private const val GYM_GUIDE = 0
