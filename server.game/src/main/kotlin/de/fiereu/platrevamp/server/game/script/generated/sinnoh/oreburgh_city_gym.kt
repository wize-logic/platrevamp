package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityGym
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Roark, and the first badge in the game.
 *
 * The badge itself is one story flag, which is what makes it need no schema: the cartridge keeps
 * the eight in a `TrainerInfo` bitfield beside neither the flag table nor the var table, and this
 * server keeps each under `region/BADGE_ID_NAME` in the store that already persists (SETTLED §95).
 * `hasBadge` is the only way anything reads one.
 *
 * Beating him also marks his two gym trainers beaten, which is `SetTrainerFlag` — and their flags
 * are the same `FLAG_DEFEATED_TRAINER_*` the trainer table carries, so there is nothing to invent.
 * The fanfare, the badge-case animation and the journal entry are the client's or nobody's.
 */
internal object OreburghGym_Roark : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.COAL)) {
      if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_ROARK_TM76)) {
        giveStealthRock(ctx)
        return
      }
      ctx.say(OreburghCityGym.OreburghGym_Text_RoarkGymBeaten)
      return
    }

    ctx.say(OreburghCityGym.OreburghGym_Text_RoarkIntro)
    // A loss is a blackout, which BattleService already runs; the scene simply ends there.
    if (ctx.trainerBattle(ROARK) != BattleResult.VICTORY) return

    ctx.say(OreburghCityGym.OreburghGym_Text_BeatRoark)
    ctx.say(OreburghCityGym.OreburghGym_Text_RoarkReceiveCoalBadge)
    ctx.giveBadge(Badge.COAL)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_YOUNGSTER_JONATHON)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_YOUNGSTER_DARIUS)

    // What the badge opens up, in the order the decomp opens it.
    ctx.setFlag(SinnohFlags.FLAG_HIDE_POKECENTER_BASEMENT_BLOCKADE)
    ctx.setVar(SinnohVars.VAR_GTS_ACCESS_STATE, 1)
    ctx.setVar(SinnohVars.VAR_JUBILIFE_LOOKER_PAL_PAD_STATE, 1)
    ctx.setVar(SinnohVars.VAR_OREBURGH_CITY_STATE, 2)
    ctx.setVar(SinnohVars.VAR_JUBILIFE_CITY_STATE, 3)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_CITY_COUNTERPART)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_ROWAN)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_JUBILIFE_GALACTIC_GRUNTS)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_LAB_PROF_ROWAN)

    ctx.say(OreburghCityGym.OreburghGym_Text_RoarkExplainCoalBadge)
    giveStealthRock(ctx)
  }
}

/** TM76 comes with the badge, and again on the next visit if the bag was full the first time. */
private suspend fun giveStealthRock(ctx: ScriptContext) {
  if (!ctx.giveItem(Items.TM76)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_ROARK_TM76)
  ctx.say(OreburghCityGym.OreburghGym_Text_RoarkExplainStealthRock)
}

internal object OreburghGym_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.hasBadge(Badge.COAL)) OreburghCityGym.OreburghGym_Text_GymGuideAfterBadge
          else OreburghCityGym.OreburghGym_Text_GymGuideBeforeBadge)
}

internal object OreburghGym_GymStatue : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(
          if (ctx.hasBadge(Badge.COAL)) OreburghCityGym.OreburghGym_Text_GymStatueAfterBadge
          else OreburghCityGym.OreburghGym_Text_GymStatueBeforeBadge)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_GYM`, keyed `region:bank:map:id`. */
internal val OreburghCityGymScripts: Map<String, Script> =
    mapOf(
        "3:0:47:1" to OreburghGym_Roark,
        "3:0:47:2" to OreburghGym_GymGuide,
        "3:0:47:3" to OreburghGym_GymStatue,
    )

/** `TRAINER_LEADER_ROARK`. His two gym trainers fight from the table with no script at all. */
private const val ROARK = 246
