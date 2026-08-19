package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghGate1f
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/** Arriving here is what the Town Map's route between Jubilife and Oreburgh is measured from. */
internal object OreburghGate1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_OREBURGH_GATE)
}

/** The hiker in the gate, who hands over HM06 — the first field move in the game. */
internal object OreburghGate1F_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.hasBadge(Badge.COAL)) {
      ctx.say(OreburghGate1f.OreburghGate1F_Text_NowYouCanUseRockSmash)
      return
    }
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_HM06)) giveRockSmash(ctx)
    ctx.say(OreburghGate1f.OreburghGate1F_Text_ThatHMContainsRockSmash)
  }
}

/** He comes down off his ledge to press it on a player who walks past without asking. */
internal object OreburghGate1F_CoordEvent_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelfAndNpcs(
        listOf(MovementStep.DELAY_8, MovementStep.FACE_UP),
        HIKER to listOf(MovementStep.FACE_DOWN, MovementStep.WALK_DOWN),
    )
    giveRockSmash(ctx)
    ctx.sayNpc(HIKER, OreburghGate1f.OreburghGate1F_Text_ThatHMContainsRockSmash)
  }
}

private suspend fun giveRockSmash(ctx: ScriptContext) {
  ctx.say(OreburghGate1f.OreburghGate1F_Text_MakeAGiftOfThisHM)
  if (!ctx.giveItem(Items.HM06)) return
  ctx.setFlag(SinnohFlags.FLAG_RECEIVED_HM06)
  ctx.setVar(SinnohVars.VAR_OREBURGH_GATE_1F_HIKER_STATE, 2)
}

/** Script ids on `MAP_HEADER_OREBURGH_GATE_1F`, keyed `region:bank:map:id`. */
internal val OreburghGate1fScripts: Map<String, Script> =
    mapOf(
        "3:1:2:1" to OreburghGate1F_OnTransition,
        "3:1:2:2" to OreburghGate1F_Hiker,
        "3:1:2:3" to OreburghGate1F_CoordEvent_Hiker,
    )

/** `LOCALID_HIKER`, the map's eleventh object event; the ten before him are rocks and trainers. */
private const val HIKER = 10
