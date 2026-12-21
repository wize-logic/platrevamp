package de.fiereu.platrevamp.codegen.offline

import de.fiereu.platrevamp.codegen.trainer.ParsedTrainer

/**
 * The most money one playthrough can be holding, computed from the trainers rather than typed.
 *
 * The cartridge's own payout is `lastLevel * 4 * multiplier * classRate`, doubled again for a
 * double battle, where the multiplier is 2 while the Amulet Coin is held (`BattleScript_-`
 * `CalcPrizeMoney`, `battle_script.c`). Beating every trainer once, always wearing the coin, is the
 * ceiling; the region's trainers are the whole of it because the cartridge has no script command
 * that hands out money at all -- `AddMoney` does not exist, only `RemoveMoney` and `CheckMoney` --
 * so there is no fixed gift to add.
 *
 * This is deliberately generous: it is a bound on what may CROSS the door, not a claim about what a
 * given save should hold, and the record's own [de.fiereu.platrevamp.common.MONEY_MAX] caps it
 * again.
 */
object MoneyCap {

  /** What the game multiplies a level by before the class rate. */
  private const val LEVEL_RATE = 4

  /** The Amulet Coin's multiplier, which a player optimising for money always has. */
  private const val AMULET_COIN = 2

  /** A double battle pays for two trainers. */
  private const val DOUBLE_BATTLE = 2

  fun compute(trainers: List<ParsedTrainer>): Int =
      trainers.sumOf { trainer ->
        val lastLevel = trainer.party.last().level
        val doubled = if (trainer.doubleBattle) DOUBLE_BATTLE else 1
        lastLevel * LEVEL_RATE * AMULET_COIN * trainer.prizeRate * doubled
      }
}
