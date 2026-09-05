package de.fiereu.platrevamp.server.game.offline

import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.PokemonStat

/** One move slot as the save offers it: the move, the PP left in it, and its PP Ups. */
data class OfflineMove(val moveId: Int, val pp: Int, val ppUps: Int)

/**
 * One monster as an offline save offers it, before anything has been checked.
 *
 * Every field here is what the FILE said. Nothing in it is trusted: the checker either finds a
 * table that agrees, brings the value into range, or drops the monster and says which field made it
 * do so.
 */
data class OfflineMonster(
    /** The personality value. It is the record's seed, and the nature and ability come off it. */
    val pid: Int,
    val dexId: Int,
    val form: Int,
    val level: Int,
    val xp: Int,
    val ivs: Map<PokemonStat, Int>,
    val evs: Map<PokemonStat, Int>,
    val moves: List<OfflineMove>,
    val nickname: String,
    val otName: String,
    /** The trainer id pair, public id in the low half and secret id in the high. */
    val otId: Int,
    /** The ability id the file carries. Gen 4 stores it rather than deriving it on read. */
    val abilityId: Int,
    val hasHiddenAbility: Boolean,
    /** What the file's nature byte said. The record derives its own from [pid]. */
    val natureByte: Int,
    val isShiny: Boolean,
    val heldItemId: Int,
    val friendship: Int,
    val isEgg: Boolean,
    /** For an egg, how many cycles are left before it hatches. */
    val eggCyclesLeft: Int,
    val container: PokemonContainer,
    val containerSlot: Int,
)

/** One line of the bag. */
data class OfflineItem(val itemId: Int, val quantity: Int)

/** Where the save left the player standing. */
data class OfflinePosition(
    val regionId: Int,
    val bankId: Int,
    val mapId: Int,
    val x: Int,
    val y: Int,
)

/** A whole character as an offline save offers it. */
data class OfflineSave(
    /** The save's own trainer id pair. */
    val trainerId: Int,
    val monsters: List<OfflineMonster>,
    val money: Int,
    val bag: List<OfflineItem>,
    /**
     * The engine's own badge bitfield, one bit a badge in `BADGE_ID_*` order. Not a count: the
     * import writes one story flag per badge and a count cannot say which eight it means.
     */
    val badges: Int,
    val dexSeen: Set<Int>,
    val dexCaught: Set<Int>,
    val position: OfflinePosition,
    val playTimeSeconds: Int,
    /**
     * The script VM's own flags, by the key the story store gives them. They cross as they stand:
     * nothing the server gates on is read from one. Badges and the Pokedex live here, which is why
     * they are kept apart from the variables rather than merged into one map -- a badge read back
     * as a variable is a badge the trainer card cannot find.
     */
    val storyFlags: Set<String> = emptySet(),
    /** The script VM's own variables, same store, same treatment. */
    val storyVars: Map<String, Int> = emptyMap(),
    /** The engine save blocks the file carries, by the id the wire gives them. */
    val blocks: Map<Int, ByteArray> = emptyMap(),
)

/**
 * What the server already knows about the character the save is landing on, which two rows of the
 * table cannot be decided without.
 */
data class ImportContext(
    /**
     * The personality values that left with this character's last export. A monster the cartridge
     * cannot produce is still this server's own if it went out through that door, so it comes home
     * rather than being dropped.
     */
    val exportedPids: Set<Int> = emptySet(),
    /**
     * Personality values living on some other character here. The save was written before the trade
     * that moved them, so its copy is the stale one.
     */
    val pidsElsewhere: Set<Int> = emptySet(),
    /**
     * True when the character has no record of its own yet, so the save's trainer id becomes it.
     */
    val firstImport: Boolean = true,
    /** The trainer id pair the server already holds, read on any import that is not the first. */
    val serverTrainerId: Int = 0,
    /**
     * Personality values boarding at this server's day care. The day care is custody the server
     * holds and the replacement leaves alone, so a save that has one of them back in its party is a
     * save written before it was ever brought online, or one where it was withdrawn offline; either
     * way the file's copy would be a second one.
     */
    val daycarePids: Set<Int> = emptySet(),
    /**
     * Where the character was last healed, which is where a position the server cannot draw is
     * brought back to. It is the same field a blackout sends a player to.
     */
    val lastHealLocation: OfflinePosition,
)
