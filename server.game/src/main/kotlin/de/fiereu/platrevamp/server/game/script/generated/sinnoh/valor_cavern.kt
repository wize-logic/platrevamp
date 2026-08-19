package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ValorCavern
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * Which of the two lake warps a tile answers to is SetWarpEventPos. The cavern stays on whichever
 * warp the map already has.
 */
internal object ValorCavern_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_VALOR_CAVERN)
  }
}

internal object ValorCavern_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_VALOR_CAVERN)
    if (ctx.isFlagSet(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)) {
      ctx.setFlag(SinnohFlags.FLAG_HIDE_VALOR_CAVERN_AZELF)
      ctx.removeNpc(AZELF)
      ctx.clearFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
    }
  }
}

/**
 * Azelf. `StartLegendaryBattle` is a wild battle that cannot be fled, which this server runs as an
 * ordinary scripted encounter; capture is not a separate result, so a win is the caught arm.
 */
internal object ValorCavern_Azelf : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(ValorCavern.AzelfCry)
    ctx.setFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
    if (ctx.battle(AZELF_SPECIES, AZELF_LEVEL) != BattleResult.VICTORY) {
      ctx.clearFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
      return
    }
    ctx.clearFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
    ctx.setFlag(SinnohFlags.FLAG_CAUGHT_AZELF)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_VALOR_CAVERN_AZELF)
    ctx.removeNpc(AZELF)
  }
}

internal object ValorCavern_Saturn : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(ValorCavern.SaturnMissionIsProceeding)
    ctx.say(ValorCavern.SaturnBattleIntro)
    if (ctx.trainerBattle(SATURN) != BattleResult.VICTORY) return
    ctx.say(ValorCavern.SaturnPostBattle)
    ctx.removeNpc(SATURN_NPC)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_LAKE_VALOR_GALACTIC)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_COMMANDER_SATURN_VALOR_CAVERN)
    ctx.setFlag(SinnohFlags.FLAG_ALT_MUSIC_LAKE_VALOR)
  }
}

/** Script ids on `MAP_HEADER_VALOR_CAVERN`, keyed `region:bank:map:id`. */
internal val ValorCavernScripts: Map<String, Script> =
    mapOf(
        "3:1:60:1" to ValorCavern_OnTransition,
        "3:1:60:2" to ValorCavern_OnLoad,
        "3:1:60:3" to ValorCavern_Azelf,
        "3:1:60:4" to ValorCavern_Saturn,
    )

private const val AZELF = 0
private const val SATURN_NPC = 1
private const val AZELF_SPECIES = 482
private const val AZELF_LEVEL = 50
private const val SATURN = 408
