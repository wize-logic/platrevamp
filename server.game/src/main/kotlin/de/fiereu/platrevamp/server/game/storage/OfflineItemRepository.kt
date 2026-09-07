package de.fiereu.platrevamp.server.game.storage

import de.fiereu.platrevamp.db.game.tables.references.CHARACTER_OFFLINE_ITEMS
import javax.inject.Inject
import javax.inject.Named
import kotlinx.coroutines.CoroutineDispatcher
import kotlinx.coroutines.withContext
import org.jooq.DSLContext
import org.jooq.impl.DSL

/**
 * How much of what a character holds came out of a save file.
 *
 * The provenance mark on a monster is a column on the monster, because a monster is one thing with
 * an identity. A bag is not: it is a count per item id, and there is no such thing as *this*
 * Nugget. So the mark for items is a count too -- how many of each arrived through the import door
 * -- and what reads it is the mart, which will buy a character's items down to that count and no
 * further.
 *
 * WHY A MARK RATHER THAN A WALL. Money does not cross the import at all: a wallet is earned in the
 * world it is spent in, and a coin from an edited file would buy a monster somebody else earned.
 * The bag is money with an extra step, since every item has a price and a mart pays half of it, so
 * the same reasoning reaches it -- but an item is not only its price. A Life Orb is worth having
 * for what it does, an Everstone for what it prevents, an evolution stone for what it makes. Taking
 * those away from a player who earned them offline would be taking their game from them to guard
 * somebody else's, which is the trade this whole design refuses to make. So the items cross, they
 * are usable, and the one thing they may not do is turn into money here.
 *
 * Replaced whole on every import, because an import replaces the whole character. Read back clamped
 * to what the bag actually holds, so an item spent, tossed or used takes its mark with it rather
 * than making a stack bought later unsellable.
 */
interface OfflineItemRepository {

  /** How many of each item id this character has that came from a file. */
  suspend fun load(characterId: Long): Map<Int, Int>

  /** Make [items] the whole of what is marked for this character; ids not named are cleared. */
  suspend fun replace(characterId: Long, items: Map<Int, Int>)
}

class JooqOfflineItemRepository
@Inject
constructor(
    private val dsl: DSLContext,
    @param:Named("db") private val dispatcher: CoroutineDispatcher,
) : OfflineItemRepository {

  override suspend fun load(characterId: Long): Map<Int, Int> =
      withContext(dispatcher) {
        dsl.select(CHARACTER_OFFLINE_ITEMS.ITEM_ID, CHARACTER_OFFLINE_ITEMS.QUANTITY)
            .from(CHARACTER_OFFLINE_ITEMS)
            .where(CHARACTER_OFFLINE_ITEMS.CHARACTER_ID.eq(characterId))
            .fetch()
            .associate { it.value1()!! to it.value2()!! }
      }

  override suspend fun replace(characterId: Long, items: Map<Int, Int>) {
    val kept = items.filterValues { it > 0 }
    withContext(dispatcher) {
      // One transaction, so a mart never reads a character with half its marks between the delete
      // and the writes -- which for that moment would be a character whose file items are sellable.
      dsl.transaction { tx ->
        val db = DSL.using(tx)
        var gone = CHARACTER_OFFLINE_ITEMS.CHARACTER_ID.eq(characterId)
        if (kept.isNotEmpty()) {
          gone = gone.and(CHARACTER_OFFLINE_ITEMS.ITEM_ID.notIn(kept.keys))
        }
        db.deleteFrom(CHARACTER_OFFLINE_ITEMS).where(gone).execute()
        // One statement each rather than a batch merge, for the reason JooqSaveBlockRepository
        // gives: jOOQ's batchMerge ORs every unique key. A bag is a few dozen rows.
        for ((id, quantity) in kept) {
          db.insertInto(CHARACTER_OFFLINE_ITEMS)
              .set(CHARACTER_OFFLINE_ITEMS.CHARACTER_ID, characterId)
              .set(CHARACTER_OFFLINE_ITEMS.ITEM_ID, id)
              .set(CHARACTER_OFFLINE_ITEMS.QUANTITY, quantity)
              .onConflict(CHARACTER_OFFLINE_ITEMS.CHARACTER_ID, CHARACTER_OFFLINE_ITEMS.ITEM_ID)
              .doUpdate()
              .set(CHARACTER_OFFLINE_ITEMS.QUANTITY, quantity)
              .execute()
        }
      }
    }
  }
}

/** The same store with no database behind it, for tests and for a server run without one. */
class InMemoryOfflineItemRepository : OfflineItemRepository {
  private val byCharacter = mutableMapOf<Long, Map<Int, Int>>()

  override suspend fun load(characterId: Long): Map<Int, Int> =
      byCharacter[characterId] ?: emptyMap()

  override suspend fun replace(characterId: Long, items: Map<Int, Int>) {
    byCharacter[characterId] = items.filterValues { it > 0 }
  }
}

/**
 * How many of [itemId] this character may sell: what they hold, less what came out of a file.
 *
 * The clamp is the whole of the bookkeeping. A stack shrinks for every reason -- sold, used,
 * tossed, given -- and none of those tells this table, so the marked count is read as "at most this
 * many of what is there", never as a count of its own. A character holding three of an item marked
 * five may sell none of it; buy ten more and they may sell ten.
 */
fun sellableQuantity(held: Int, marked: Int): Int =
    (held - marked.coerceAtMost(held)).coerceAtLeast(0)
