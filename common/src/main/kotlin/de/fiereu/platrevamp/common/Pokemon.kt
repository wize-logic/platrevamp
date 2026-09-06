package de.fiereu.platrevamp.common

import de.fiereu.platrevamp.common.enums.EVs
import de.fiereu.platrevamp.common.enums.IVs
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.PokemonNature
import java.time.LocalDateTime

const val MAX_MOVE_SLOTS = 4

const val MAX_PARTY_SIZE = 6

/**
 * What a monster starts liking its trainer at when nothing better is known.
 *
 * The species table is the real answer and every path that creates a monster reads it from there:
 * Chansey starts at 140 and Dratini at 35. This is the value the great majority of species carry,
 * and it stands in where there is no species to ask: a record written before the column existed,
 * and a monster built by a test.
 */
const val DEFAULT_FRIENDSHIP = 70

/** The ceiling the game clamps friendship to, and what Return reads as full power. */
const val MAX_FRIENDSHIP = 255

/**
 * The bits the client engine's condition word defines: the sleep counter, the five conditions, and
 * the counter the bad poison keeps above them. Anything outside it is not a condition the engine
 * can be handed back, so what is stored and what goes on the wire are masked with this.
 */
const val MON_STATUS_MASK = 0x0FFF

data class Pokemon(
    val id: Long,
    val ownerId: Long,
    val container: PokemonContainer,
    val containerSlot: Short,
    val dexId: Int,
    val seed: Int,
    val ot: String,
    val nickname: String,
    val level: Byte,
    val hp: Short,
    val xp: Int,
    val eVs: EVs,
    val iVs: IVs,
    val moves: List<PokemonMove>,
    val isShiny: Boolean,
    val hasHiddenAbility: Boolean,
    val isAlpha: Boolean,
    val isSecret: Boolean,
    val isFatefulEncounter: Boolean,
    val isRaidEncounter: Boolean,
    val caughtAt: LocalDateTime,
    val isEgg: Boolean = false,
    /** Alternate forme. 0 is the ordinary one; Giratina Origin is 1. */
    val form: Int = 0,
    /** What a Super Contest scores this monster on. Raised by Poffins and nothing else. */
    val conditions: ContestConditions = ContestConditions.NONE,
    /** How saturated with Poffins the monster is; it caps how much more they can raise. */
    val sheen: Int = 0,
    /**
     * Super Contest ribbons, a bit per (type, rank) pair — see [superContestRibbonBit]. Not a
     * trophy: the contest hall refuses a rank above the number of that type's ribbons the monster
     * already holds, so this is the whole of a player's contest progression.
     */
    val superContestRibbons: Long = 0L,
    /**
     * Where this monster was caught: the region, bank and map the trainer was standing on. The
     * client turns the triple into the engine's own location label and the summary screen prints
     * it; -1 in all three means nobody recorded it, and the client shows what the cartridge shows
     * for a place it does not know, the Mystery Zone. Every monster caught before this was kept has
     * -1, and there is no way back to where it really was.
     */
    val caughtRegionId: Int = -1,
    val caughtBankId: Int = -1,
    val caughtMapId: Int = -1,
    /**
     * The engine's own location LABEL for where this monster was caught, or 0 for none.
     *
     * It is not a second copy of [caughtMapId] and does not reverse into one: a caught monster is
     * stamped with the label of the map the battle was on, and the game's 593 map headers share 125
     * labels, so up to 46 places answer to one number here. This exists because a save file carries
     * the label and nothing else -- the map it was really caught on is not in the file -- so a
     * monster brought across from one would otherwise have no place at all. A monster this server
     * caught leaves it 0 and the client works the label out from the triple above.
     *
     * 0 is the number the cartridge itself draws as the Mystery Zone, so an absent label reads the
     * same as it always did.
     */
    val caughtLocationLabel: Int = 0,
    /**
     * How much this monster likes its trainer, 0..[MAX_FRIENDSHIP].
     *
     * Walking with it raises this, so does a level up and a contest win; fainting and surviving
     * poison lower it. All of that arithmetic is the client engine's, and it reaches here on a
     * battle outcome report. What it buys is an evolution at 220, which is the only trigger Golbat,
     * Chansey, Budew, Riolu, Munchlax and both of Eevee's day and night forms have, and the power
     * of Return and Frustration, which read it directly.
     */
    val friendship: Int = DEFAULT_FRIENDSHIP,
    /**
     * The item this monster is carrying, as a wire item id, or 0 for nothing.
     *
     * The player moves it with the party menu's GIVE and TAKE, and the bag half of that move
     * arrives on its own report; this is the monster half. Half of Gen 4's mechanics read it and
     * all of them are the client engine's: an Everstone stops it evolving, a Razor Claw or an
     * Electirizer is the whole trigger of one, Leftovers heal it every turn and an Exp. Share pays
     * it for a fight it never entered. None of that could run while the record had nowhere to keep
     * the item, so a monster handed one forgot it at the next join.
     */
    val heldItemId: Int = 0,
    /**
     * What this monster is suffering from: the client engine's own condition word, 0 for a healthy
     * one.
     *
     * Bits 0 to 2 are how many turns of sleep are left, then poison, a burn, a freeze, paralysis
     * and bad poison one bit each, and bits 8 to 11 count how long the bad poison has been running.
     * It is kept as the engine's number because there is nothing here to translate it to: this
     * server has no status of its own and no rule that reads one, while every rule that sets or
     * clears one is the client's — a move, a Full Heal, a Pokemon Center, and the four steps a
     * poisoned party pays per hit point. It reaches here on a battle outcome report, the same way
     * the friendship and the contest conditions do.
     */
    val status: Int = 0,
    /**
     * True while this monster arrived from a save file rather than from this server's own dice.
     *
     * It is set once, when an import brings the monster across, and it is not a judgement about the
     * player: a save that has been checked against everything the cartridge can produce still
     * cannot be told apart from one somebody edited to obey the same rules, so the honest answer is
     * to let it in and keep it out of the places where one player's file is spent on another
     * player's game. A marked monster fights, evolves, holds an item and travels like any other; it
     * may not be traded, listed, mailed or taken into a ranked queue, and a duel challenge says so
     * to the other player before they answer.
     */
    val offlineOrigin: Boolean = false,
) {
  // seed is an unsigned 32-bit value on the wire, so mask before the modulo to avoid a negative
  // index when the high bit is set.
  val nature: PokemonNature =
      PokemonNature.entries[((seed.toLong() and 0xFFFFFFFFL) % PokemonNature.entries.size).toInt()]

  init {
    require(moves.size <= MAX_MOVE_SLOTS) { "A Pokemon can't have more than $MAX_MOVE_SLOTS moves" }
  }
}

data class PokemonMove(val id: Short, var pp: Byte)
