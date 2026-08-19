package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.TimeOfDay
import de.fiereu.platrevamp.dialog.generated.sinnoh.OldChateauBackMiddleWestRoom
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * The TV Rotom, which only comes out at night and only once a day. A capture sets
 * [SinnohFlags.FLAG_CAUGHT_OLD_CHATEAU_ROTOM]; a win that does not capture still spends the daily
 * flag. Daytime and already-caught both keep the malevolent-feel line.
 */
internal object OldChateauBackMiddleWestRoom_TV : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_OLD_CHATEAU_ROTOM) ||
        ctx.isFlagSet(SinnohFlags.FLAG_DAILY_BATTLED_OLD_CHATEAU_ROTOM) ||
        ctx.timeOfDay() < TimeOfDay.NIGHT) {
      ctx.sign(OldChateauBackMiddleWestRoom.TVHasMalevolentFeel)
      return
    }
    if (!ctx.askYesNo(OldChateauBackMiddleWestRoom.WantToThumpTheTV)) return
    ctx.say(OldChateauBackMiddleWestRoom.PlayerThumpedTheTVSet)
    ctx.setFlag(SinnohFlags.FLAG_DAILY_BATTLED_OLD_CHATEAU_ROTOM)
    if (ctx.battle(ROTOM, ROTOM_LEVEL) != BattleResult.VICTORY) return
    ctx.setFlag(SinnohFlags.FLAG_CAUGHT_OLD_CHATEAU_ROTOM)
  }
}

/** Script ids on `MAP_HEADER_OLD_CHATEAU_BACK_MIDDLE_WEST_ROOM`, keyed `region:bank:map:id`. */
internal val OldChateauBackMiddleWestRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:44:1" to OldChateauBackMiddleWestRoom_TV,
    )

private const val ROTOM = 479

private const val ROTOM_LEVEL = 20
