package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCityGymLeaderRoom
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Fantina, and the Relic Badge.
 *
 * She spins twice on the spot before she speaks, which the decomp writes out four times so that she
 * finishes facing whoever came at her; here it is one turn per side with the last one landing on
 * the player, read from the direction they walked in facing.
 *
 * The bollards that close behind the player are the map's own two objects, removed by the local
 * flag she sets around the fight so that losing does not leave them shut.
 */
internal object HearthomeGym_Fantina : Script {
  override suspend fun run(ctx: ScriptContext) {
    spinToFacePlayer(ctx)

    if (ctx.hasBadge(Badge.RELIC)) {
      HearthomeGym_FantinaAfterBadge.run(ctx)
      return
    }

    ctx.say(HearthomeCityGymLeaderRoom.HearthomeGym_Text_FantinaIntro)
    ctx.setFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
    val won = ctx.trainerBattle(FANTINA) == BattleResult.VICTORY
    ctx.clearFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
    if (!won) return

    ctx.say(HearthomeCityGymLeaderRoom.HearthomeGym_Text_BeatFantina)
    ctx.say(HearthomeCityGymLeaderRoom.HearthomeGym_Text_FantinaReceiveRelicBadge)
    ctx.giveBadge(Badge.RELIC)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_CAMPER_DREW)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_ALLEN)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_ACE_TRAINER_CATHERINE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_LASS_MOLLY)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_PICNICKER_CHEYENNE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_SCHOOL_KID_CHANCE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_SCHOOL_KID_MACKENZIE)
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_TRAINER_YOUNGSTER_DONNY)
    ctx.setVar(SinnohVars.VAR_ROUTE_209_GATE_TO_HEARTHOME_CITY_STATE, 1)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_HEARTHOME_CITY_ROUTE_209_BLOCKADE)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_HEARTHOME_CITY_ROUTE_209_GATE_RIVAL)
    ctx.say(HearthomeCityGymLeaderRoom.HearthomeGym_Text_FantinaExplainRelicBadge)
    HearthomeGym_FantinaTryGiveTM65.run(ctx)
  }
}

/** Two turns all the way round, finishing on the player. */
private suspend fun spinToFacePlayer(ctx: ScriptContext) {
  val order =
      listOf(
          MovementStep.FACE_LEFT,
          MovementStep.FACE_UP,
          MovementStep.FACE_RIGHT,
          MovementStep.FACE_DOWN,
      )
  val last =
      when (ctx.facingDirection) {
        de.fiereu.platrevamp.common.enums.Direction.UP -> MovementStep.FACE_DOWN
        de.fiereu.platrevamp.common.enums.Direction.DOWN -> MovementStep.FACE_UP
        de.fiereu.platrevamp.common.enums.Direction.LEFT -> MovementStep.FACE_RIGHT
        else -> MovementStep.FACE_LEFT
      }
  val spin = order.filter { it != last } + last
  ctx.moveNpc(FANTINA_LOCAL, *(spin + spin).toTypedArray())
}

/** TM65, which she hands over with the badge and again if the bag was full the first time. */
internal object HearthomeGym_FantinaTryGiveTM65 : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.giveItem(Items.TM65)) return
    ctx.setFlag(SinnohFlags.FLAG_RECEIVED_FANTINA_TM65)
    ctx.say(HearthomeCityGymLeaderRoom.HearthomeGym_FantinaExplainTM65)
  }
}

/** The bag-full branch, whose whole body is the shared "your bag is full" line. */
internal object HearthomeGym_FantinaCannotGiveTM65 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object HearthomeGym_FantinaAfterBadge : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_FANTINA_TM65)) {
      HearthomeGym_FantinaTryGiveTM65.run(ctx)
      return
    }
    ctx.say(HearthomeCityGymLeaderRoom.HearthomeGym_Text_FantinaAfterBadge)
  }
}

/** A loss is a blackout, which the battle service already runs. */
internal object HearthomeGym_LostBattle : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** The two bollards, taken out on the map load that follows the fight. */
internal object HearthomeGym_TryRemoveBollards : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)) return
    ctx.setFlag(SinnohFlags.FLAG_HIDE_HEARTHOME_CITY_GYM_BOLLARDS)
    ctx.removeNpc(BOLLARD_2)
    ctx.removeNpc(BOLLARD_1)
    ctx.clearFlag(SinnohFlags.FLAG_MAP_LOCAL_REMOVE_OBJECT)
  }
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_GYM_LEADER_ROOM`, keyed `region:bank:map:id`. */
internal val HearthomeCityGymLeaderRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:91:1" to HearthomeGym_Fantina,
        "3:0:91:2" to HearthomeGym_FantinaTryGiveTM65,
        "3:0:91:3" to HearthomeGym_FantinaCannotGiveTM65,
        "3:0:91:4" to HearthomeGym_FantinaAfterBadge,
        "3:0:91:5" to HearthomeGym_LostBattle,
        "3:0:91:6" to HearthomeGym_TryRemoveBollards,
    )

private const val FANTINA = 318

/** The map's three object events: Fantina, then the two bollards that shut behind the player. */
private const val FANTINA_LOCAL = 0

private const val BOLLARD_1 = 1

private const val BOLLARD_2 = 2
