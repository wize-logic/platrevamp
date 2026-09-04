package de.fiereu.platrevamp.server.game.battle

import de.fiereu.platrevamp.common.MAX_FRIENDSHIP
import de.fiereu.platrevamp.common.enums.MoveEffect
import de.fiereu.platrevamp.moves.MoveDef
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.typechart.TypeChart
import javax.inject.Inject
import javax.inject.Singleton

private const val CRIT_DENOMINATOR = 16
private const val TACKLE_ID = 33

sealed interface BattleEvent {
  data class MoveUsed(val attackerId: Long, val moveId: Short, val moveSlot: Int, val ppLeft: Int) :
      BattleEvent

  /** A move that reached no target of its own, so its message lands on the opponent. */
  sealed interface MoveWithoutTarget : BattleEvent {
    val attackerId: Long
    val moveId: Short
  }

  data class MoveMissed(override val attackerId: Long, override val moveId: Short) :
      MoveWithoutTarget

  data class MoveFailed(override val attackerId: Long, override val moveId: Short) :
      MoveWithoutTarget

  data class DamageDealt(
      val targetId: Long,
      val newHp: Int,
      val crit: Boolean,
      val effectiveness: Int,
  ) : BattleEvent

  data class StageChanged(
      val targetId: Long,
      val stat: BattleStat,
      val stage: Int,
      val effectiveValue: Int,
      val delta: Int,
      val failed: Boolean,
  ) : BattleEvent

  data class Fainted(val targetId: Long) : BattleEvent
}

private data class TurnAction(
    val attacker: BattleMonState,
    val defender: BattleMonState,
    val move: MoveDef?,
)

/**
 * Resolves one wild battle turn with the Gen 3 core rules: priority and speed order, accuracy
 * stages, the damage formula with crit, STAB, and type chart, and stat stage moves. Black's effects
 * that reduce to that core are real as well -- multi-stat stages, a power that depends on the
 * field, a hit that ignores stages or always crits, two stats averaged (EffectTable). Effects
 * outside that core fail gracefully without touching state, or land as base damage when the move
 * has power.
 */
@Singleton
class TurnEngine
@Inject
constructor(
    private val moves: MoveRegistry,
    private val typeChart: TypeChart,
) {

  fun resolveTurn(battle: BattleInstance, playerMoveId: Short): List<BattleEvent> {
    val events = mutableListOf<BattleEvent>()
    val player = battle.activeMon()
    val enemy = battle.opponentMon()

    val playerAction = TurnAction(player, enemy, moves.get(playerMoveId.toInt()))
    val enemyAction = TurnAction(enemy, player, pickEnemyMove(battle, enemy))

    for (action in order(battle, playerAction, enemyAction)) {
      if (action.attacker.fainted) continue
      execute(battle, action, events)
      if (player.fainted || enemy.fainted) break
    }
    return events
  }

  /** Both sides named a move. Same speed and priority rules as a wild turn. */
  fun resolvePvpTurn(
      battle: BattleInstance,
      playerMoveId: Short,
      foeMoveId: Short,
  ): List<BattleEvent> {
    val events = mutableListOf<BattleEvent>()
    val player = battle.activeMon()
    val enemy = battle.opponentMon()
    val playerAction = TurnAction(player, enemy, moves.get(playerMoveId.toInt()))
    val enemyAction = TurnAction(enemy, player, moves.get(foeMoveId.toInt()))
    for (action in order(battle, playerAction, enemyAction)) {
      if (action.attacker.fainted) continue
      execute(battle, action, events)
      if (player.fainted || enemy.fainted) break
    }
    return events
  }

  /** A voluntary switch spends the player's turn, so the enemy attacks the incoming monster. */
  fun resolveSwitchTurn(battle: BattleInstance): List<BattleEvent> {
    val events = mutableListOf<BattleEvent>()
    val enemy = battle.opponentMon()
    if (enemy.fainted) return events
    execute(battle, TurnAction(enemy, battle.activeMon(), pickEnemyMove(battle, enemy)), events)
    return events
  }

  /** The foe switched, so the challenger still gets their attack on the incoming monster. */
  fun resolvePlayerAttack(battle: BattleInstance, playerMoveId: Short): List<BattleEvent> {
    val events = mutableListOf<BattleEvent>()
    val player = battle.activeMon()
    if (player.fainted) return events
    execute(
        battle,
        TurnAction(player, battle.opponentMon(), moves.get(playerMoveId.toInt())),
        events,
    )
    return events
  }

  /** The foe attacks after the challenger spent the turn switching or using an item. */
  fun resolveFoeAttack(battle: BattleInstance, foeMoveId: Short): List<BattleEvent> {
    val events = mutableListOf<BattleEvent>()
    val enemy = battle.opponentMon()
    if (enemy.fainted) return events
    execute(battle, TurnAction(enemy, battle.activeMon(), moves.get(foeMoveId.toInt())), events)
    return events
  }

  /** The enemy AI picks a random usable move, falling back to Tackle with no pp left. */
  private fun pickEnemyMove(battle: BattleInstance, enemy: BattleMonState): MoveDef? {
    val usable = enemy.moves.filter { it.id.toInt() != 0 && it.pp > 0 }
    if (usable.isEmpty()) return moves.get(TACKLE_ID)
    return moves.get(usable[battle.rng.pick(usable.size)].id.toInt())
  }

  private fun order(
      battle: BattleInstance,
      a: TurnAction,
      b: TurnAction,
  ): List<TurnAction> {
    val pa = a.move?.priority ?: 0
    val pb = b.move?.priority ?: 0
    if (pa != pb) return if (pa > pb) listOf(a, b) else listOf(b, a)
    val sa = a.attacker.effective(BattleStat.SPEED)
    val sb = b.attacker.effective(BattleStat.SPEED)
    if (sa != sb) return if (sa > sb) listOf(a, b) else listOf(b, a)
    return if (battle.rng.coinFlip()) listOf(a, b) else listOf(b, a)
  }

  private fun execute(
      battle: BattleInstance,
      action: TurnAction,
      events: MutableList<BattleEvent>
  ) {
    val attacker = action.attacker
    val move = action.move
    if (move == null) {
      events += BattleEvent.MoveFailed(attacker.entityId, 0)
      return
    }
    val moveId = move.id.toShort()
    val slot = attacker.moves.indexOfFirst { it.id == moveId }
    if (slot >= 0 && attacker.moves[slot].pp > 0) {
      attacker.moves[slot].pp = (attacker.moves[slot].pp - 1).toByte()
    }
    events +=
        BattleEvent.MoveUsed(
            attacker.entityId,
            moveId,
            slot.coerceAtLeast(0),
            attacker.moves.getOrNull(slot)?.pp?.toInt() ?: 0)

    if (!accuracyCheck(battle, action, move)) {
      events += BattleEvent.MoveMissed(attacker.entityId, moveId)
      return
    }

    val stages = EffectTable.primaryStages(move.effect)
    when {
      move.effect == MoveEffect.SYNCHRONOISE && !sharesType(attacker, action.defender) ->
          events += BattleEvent.MoveFailed(attacker.entityId, moveId)
      move.power > 0 -> damage(battle, action, move, events)
      stages.isNotEmpty() -> stages.forEach { applyStage(action, it, events) }
      move.effect == MoveEffect.GUARD_SPLIT ->
          split(action, BattleStat.DEFENSE, BattleStat.SP_DEFENSE)
      move.effect == MoveEffect.POWER_SPLIT ->
          split(action, BattleStat.ATTACK, BattleStat.SP_ATTACK)
      else -> events += BattleEvent.MoveFailed(attacker.entityId, moveId)
    }
  }

  /** Synchronoise reaches only a target that shares a type with its user. */
  private fun sharesType(user: BattleMonState, target: BattleMonState): Boolean =
      target.species.hasType(user.species.type1) || target.species.hasType(user.species.type2)

  /**
   * Guard Split and Power Split: each of the two stats becomes the average of both sides', for the
   * rest of the fight, stages untouched. Nothing on the wire says "shared its guard", so the move
   * event goes out with no target and the next damage numbers do the talking.
   */
  private fun split(action: TurnAction, first: BattleStat, second: BattleStat) {
    for (stat in listOf(first, second)) {
      val average = (action.attacker.unstaged(stat) + action.defender.unstaged(stat)) / 2
      action.attacker.setUnstaged(stat, average)
      action.defender.setUnstaged(stat, average)
    }
  }

  private fun accuracyCheck(battle: BattleInstance, action: TurnAction, move: MoveDef): Boolean {
    if (move.accuracy == 0) return true
    // Chip Away lands as if the target had no evasion stages, as it hits as if it had no others.
    val evasion =
        if (move.effect == MoveEffect.CHIP_AWAY) 0 else action.defender.stage(BattleStat.EVASION)
    val stage = action.attacker.stage(BattleStat.ACCURACY) - evasion
    val threshold = StatStages.scaleAccuracy(move.accuracy, stage)
    return battle.rng.accuracyRoll() <= threshold
  }

  private fun damage(
      battle: BattleInstance,
      action: TurnAction,
      move: MoveDef,
      events: MutableList<BattleEvent>,
  ) {
    val attacker = action.attacker
    val defender = action.defender
    val eff = typeChart.effectiveness(move.type, defender.species.type1, defender.species.type2)
    if (eff == 0) {
      events += BattleEvent.MoveFailed(attacker.entityId, move.id.toShort())
      return
    }
    val physical = MoveCategory.isPhysical(move.type)
    val atkStat = if (physical) BattleStat.ATTACK else BattleStat.SP_ATTACK
    // Psyshock, Psystrike and Secret Sword are special moves that meet the target's Defense.
    val defStat =
        if (physical || move.effect == MoveEffect.PSYSHOCK) BattleStat.DEFENSE
        else BattleStat.SP_DEFENSE
    val crit = move.effect == MoveEffect.STORM_THROW || battle.rng.critRoll(CRIT_DENOMINATOR)
    // Foul Play swings with the target's own Attack. A crit ignores the attacker's negative stages
    // and the defender's positive stages; Chip Away ignores the defender's stages outright.
    val swinger = if (move.effect == MoveEffect.FOUL_PLAY) defender else attacker
    val swingStat = if (move.effect == MoveEffect.FOUL_PLAY) BattleStat.ATTACK else atkStat
    val atk =
        if (crit && swinger.stage(swingStat) < 0) swinger.unstaged(swingStat)
        else swinger.effective(swingStat)
    val def =
        if (move.effect == MoveEffect.CHIP_AWAY || (crit && defender.stage(defStat) > 0))
            defender.unstaged(defStat)
        else defender.effective(defStat)

    var dmg: Int
    if (move.effect == MoveEffect.FINAL_GAMBIT) {
      dmg = attacker.currentHp
    } else {
      dmg = (2 * attacker.level / 5 + 2) * power(move, attacker, defender) * atk / def / 50 + 2
      if (crit) dmg *= 2
      if (attacker.species.hasType(move.type)) dmg = dmg * 3 / 2
      dmg = dmg * eff / TypeChart.NEUTRAL
      dmg = dmg * battle.rng.damageRoll() / 100
      if (dmg < 1) dmg = 1
    }

    defender.currentHp = (defender.currentHp - dmg).coerceAtLeast(0)
    events += BattleEvent.DamageDealt(defender.entityId, defender.currentHp, crit, eff)
    if (defender.fainted) {
      events += BattleEvent.Fainted(defender.entityId)
    }
    if (move.effect == MoveEffect.FINAL_GAMBIT) {
      // The user goes down with the blow, whatever the blow did.
      attacker.currentHp = 0
      events += BattleEvent.DamageDealt(attacker.entityId, 0, false, TypeChart.NEUTRAL)
      events += BattleEvent.Fainted(attacker.entityId)
      return
    }
    if (defender.fainted) return
    if (move.effect == MoveEffect.CLEAR_SMOG) {
      // Every stage the target had goes back to zero, and each one is reported as the change it is.
      for (stat in BattleStat.entries) {
        val stage = defender.stage(stat)
        if (stage != 0) applyStage(action, StageEffect(stat, -stage, false), events)
      }
      return
    }
    val riders = EffectTable.secondaryStages(move.effect)
    if (riders.isNotEmpty() &&
        move.secondaryEffectChance > 0 &&
        battle.rng.accuracyRoll() <= move.secondaryEffectChance) {
      riders.forEach { applyStage(action, it, events) }
    }
  }

  /** A move's power where Black made it depend on the field. */
  private fun power(move: MoveDef, attacker: BattleMonState, defender: BattleMonState): Int =
      when (move.effect) {
        MoveEffect.STORED_POWER ->
            20 + 20 * BattleStat.entries.sumOf { maxOf(0, attacker.stage(it)) }
        MoveEffect.ELECTRO_BALL -> {
          val ratio =
              attacker.effective(BattleStat.SPEED) / maxOf(1, defender.effective(BattleStat.SPEED))
          when {
            ratio >= 4 -> 150
            ratio >= 3 -> 120
            ratio >= 2 -> 80
            ratio >= 1 -> 60
            else -> 40
          }
        }
        // No monster holds an item on this server (the record has no field for one), so the
        // doubled power is the only power Acrobatics has.
        MoveEffect.ACROBATICS -> move.power * 2
        // Both of these are the friendship on the record and nothing else, which is why they sat at
        // the table's power of 1 until it had a column. A monster that has never been walked is
        // near the floor and one at the evolution threshold is near the 102 ceiling.
        MoveEffect.RETURN -> friendshipPower(attacker.source.friendship)
        MoveEffect.FRUSTRATION -> friendshipPower(MAX_FRIENDSHIP - attacker.source.friendship)
        else -> move.power
      }

  /**
   * Return and Frustration, whose power is `10 * friendship / 25` on the value the move reads. The
   * floor is the table's own power for them, because a move with no power at all does no damage.
   */
  private fun friendshipPower(value: Int): Int =
      (10 * value.coerceIn(0, MAX_FRIENDSHIP) / 25).coerceAtLeast(1)

  private fun applyStage(
      action: TurnAction,
      effect: StageEffect,
      events: MutableList<BattleEvent>,
  ) {
    val target = if (effect.onSelf) action.attacker else action.defender
    val applied = target.changeStage(effect.stat, effect.delta)
    val value =
        when (effect.stat) {
          BattleStat.ACCURACY,
          BattleStat.EVASION -> 0
          else -> target.effective(effect.stat)
        }
    events +=
        BattleEvent.StageChanged(
            target.entityId,
            effect.stat,
            target.stage(effect.stat),
            value,
            effect.delta,
            applied == 0)
  }
}
