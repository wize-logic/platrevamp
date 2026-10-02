package de.fiereu.platrevamp.codegen.move

import de.fiereu.platrevamp.codegen.gen5.Gen5Tables
import java.io.File

/**
 * The 92 moves Black adds, as rows of the same table Platinum's 467 are rows of.
 *
 * A Gen 5 move carries only the five flags Gen 5 has a bit for. King's rock and the two flags that
 * say how the DS draws a move are not in its data at all, so they are absent here rather than
 * guessed at from the effect; mmo/data/TABLES is where that gap is written down.
 */
fun gen5Moves(dir: File): List<ParsedMove> =
    Gen5Tables(dir).moves.map {
      ParsedMove(
          id = it.id,
          name = it.name,
          effect = "MoveEffect.${it.effect}",
          power = it.power,
          type = "PokemonType.${it.type}",
          accuracy = it.accuracy,
          pp = it.pp,
          secondaryEffectChance = it.secondaryEffectChance,
          target = "MoveTarget.${it.target}",
          priority = it.priority,
          flags = it.flags.map { flag -> "MoveFlag.$flag" },
      )
    }
