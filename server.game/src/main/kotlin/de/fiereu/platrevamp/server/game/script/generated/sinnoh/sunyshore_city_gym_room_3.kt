package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SunyshoreCityGymRoom3
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** The gears, which are map blocks `InitPersistedMapFeaturesForSunyshoreGym` turns. Not ours. */
internal object SunyshoreGymRoom3_Init : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.setVar(SinnohVars.VAR_MAP_LOCAL_0x00, 0)
}

/**
 * The buttons that turn the gears, one coordinate trigger each. `PressSunyshoreGymButton` is the
 * gear itself, which nothing here can move, so stepping on one is a beat and not a change.
 */
internal object SunyshoreGymRoom3_TopButtons : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object SunyshoreGymRoom3_BottomButtons : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Volkner, and the eighth badge. His eight trainers fight from the trainer table. */
internal object SunyshoreGymRoom3_Volkner : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.BEACON)) {
      if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_VOLKNER_TM57)) {
        giveChargeBeam(ctx)
        return
      }
      ctx.say(SunyshoreCityGymRoom3.SunyshoreGymRoom3_Text_Afterbadge)
      return
    }

    ctx.say(SunyshoreCityGymRoom3.SunyshoreGymRoom3_Text_VolknerIntro)
    if (ctx.trainerBattle(VOLKNER) != BattleResult.VICTORY) return

    ctx.say(SunyshoreCityGymRoom3.SunyshoreGymRoom3_Text_BeatVolkner)
    ctx.say(SunyshoreCityGymRoom3.SunyshoreGymRoom3_Text_VolknerReceiveBeaconBadge)
    ctx.giveBadge(Badge.BEACON)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_ZACHERY)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_DESTINY)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_GUITARIST_JERRY)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_GUITARIST_PRESTON)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_GUITARIST_LONNIE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_POKE_KID_MEGHAN)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_SCHOOL_KID_FORREST)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_SCHOOL_KID_TIERA)
    ctx.setVar(SinnohVars.VAR_SUNYSHORE_CITY_STATE, 2)
    ctx.say(SunyshoreCityGymRoom3.SunyshoreGymRoom3_Text_VolknerExplainBeaconBadge)
    giveChargeBeam(ctx)
  }
}

private suspend fun giveChargeBeam(ctx: ScriptContext) {
  if (!ctx.giveItem(Items.TM57)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_VOLKNER_TM57)
  ctx.say(SunyshoreCityGymRoom3.SunyshoreGymRoom3_Text_VolknerExplainTM57)
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_3`, keyed `region:bank:map:id`. */
internal val SunyshoreCityGymRoom3Scripts: Map<String, Script> =
    mapOf(
        "3:0:156:1" to SunyshoreGymRoom3_Init,
        "3:0:156:2" to SunyshoreGymRoom3_TopButtons,
        "3:0:156:3" to SunyshoreGymRoom3_BottomButtons,
        "3:0:156:4" to SunyshoreGymRoom3_Volkner,
    )

private const val VOLKNER = 320
