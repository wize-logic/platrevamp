package de.fiereu.platrevamp.server.game.storage

import org.jooq.Condition
import org.jooq.DSLContext
import org.jooq.Field
import org.jooq.InsertSetMoreStep
import org.jooq.Table
import org.jooq.UpdatableRecord
import org.jooq.impl.DSL

/** What one table has to write and drop to catch up with a newer version of the data. */
data class RowDelta<K, V>(val changed: Map<K, V>, val removed: Set<K>) {
  val isEmpty: Boolean
    get() = changed.isEmpty() && removed.isEmpty()
}

fun <K, V> rowDelta(before: Map<K, V>, after: Map<K, V>): RowDelta<K, V> =
    RowDelta(after.filter { (key, row) -> before[key] != row }, before.keys - after.keys)

fun <K> rowDelta(before: Set<K>, after: Set<K>): RowDelta<K, Unit> =
    RowDelta((after - before).associateWith {}, before - after)

/** Removed rows go first, so the changed ones can take over a freed unique slot. */
fun <K, V, R : UpdatableRecord<R>> DSLContext.writeDelta(
    table: Table<R>,
    delta: RowDelta<K, V>,
    match: (K) -> Condition,
    record: (K, V) -> R,
) {
  if (delta.removed.isNotEmpty()) {
    deleteFrom(table).where(DSL.or(delta.removed.map(match))).execute()
  }
  if (delta.changed.isEmpty()) return
  // resetTouchedOnNotNull() would drop a column set back to null, leaving it never cleared.
  val records = delta.changed.map { (key, row) -> record(key, row).apply { touched(true) } }
  val key = table.primaryKey?.fields.orEmpty()
  if (key.isEmpty()) {
    batchInsert(records).execute()
    return
  }
  // One INSERT arbitrating on the primary key, never batchMerge. jOOQ's MERGE matches on every
  // unique key at once — for the pokemon table that is "id = t.id OR the owner/container/slot
  // index" — so a monster moved onto a taken slot matches two rows and writes the mover's id onto
  // both. That is a duplicate primary key, the flush fails, and because the cached state never
  // changes the retry fails forever: every later write for the character is refused until a
  // restart. A swap wedged a live session that way (PLAYTESTS, 2026-08-20).
  var insert: InsertSetMoreStep<R> = insertInto(table).set(records.first())
  for (r in records.drop(1)) insert = insert.newRecord().set(r)
  val conflict = insert.onConflict(key)
  // Nothing to update on a table that is only a primary key; the row is already what we would set.
  val keyNames = key.map { it.name }.toSet()
  val updatable: Map<Field<*>, Field<*>> =
      table.fields().filterNot { it.name in keyNames }.associateWith { DSL.excluded(it) }
  if (updatable.isEmpty()) conflict.doNothing().execute()
  else conflict.doUpdate().set(updatable).execute()
}
