package de.fiereu.platrevamp.server.game.storage

import java.util.concurrent.ThreadLocalRandom
import java.util.concurrent.atomic.AtomicLong
import javax.inject.Inject
import javax.inject.Singleton

const val CHARACTER_ID_TAG = 0x9000L
const val MONSTER_ID_TAG = 0xC000L

/** Never on the wire: an import row is a server-side record with no packet that names it. */
const val IMPORT_ID_TAG = 0xD000L

/**
 * Nor is a chain of offline sessions: it is the evidence behind an import, not a thing in a game.
 */
const val CHAIN_ID_TAG = 0xD100L

/** Nor is an offline copy a session sent as it left: the image a chain of sessions starts from. */
const val EXPORT_ID_TAG = 0xD200L

/** A request to have offline play checked. */
const val REQUEST_ID_TAG = 0xD300L

/**
 * Creates entity ids without a database roundtrip, safe to call from any thread.
 *
 * An id is a 47-bit head shifted left 16 with the kind tag in the low bits. The head combines 39
 * bits of unix millis with an 8-bit counter that starts at a random offset, so ids are unique
 * within a process as long as fewer than 256 are created in the same millisecond. That counter is
 * shared by every instance in the process; see below for what it cost when it was not. The sign bit
 * stays clear. The wire protocol depends on the low-16 tag, so keep it intact.
 */
@Singleton
class EntityIdService @Inject constructor() {

  fun newCharacterId(): Long = newId(CHARACTER_ID_TAG)

  fun newMonsterId(): Long = newId(MONSTER_ID_TAG)

  fun newImportId(): Long = newId(IMPORT_ID_TAG)

  fun newChainId(): Long = newId(CHAIN_ID_TAG)

  fun newExportId(): Long = newId(EXPORT_ID_TAG)

  fun newRequestId(): Long = newId(REQUEST_ID_TAG)

  private fun newId(tag: Long): Long {
    val millis = System.currentTimeMillis() and 0x7F_FFFF_FFFFL
    val head = (millis shl 8) or (counter.getAndIncrement() and 0xFF)
    return (head shl 16) or tag
  }

  private companion object {
    /**
     * Shared by every instance in the process, because the counter is the only thing separating two
     * ids made in the same millisecond and it is eight bits wide. Held per instance, two services
     * picked independent random starts and so handed out the same id about once in 256, which is
     * the uniqueness this class promises and did not have. The server builds one of these and never
     * noticed; a test that builds one per monster hits it, and did, as a trade that intermittently
     * refused to settle because two monsters in one party answered to the same id.
     *
     * The start stays random so that two processes writing the same database do not line up.
     */
    val counter = AtomicLong(ThreadLocalRandom.current().nextLong(256))
  }
}
