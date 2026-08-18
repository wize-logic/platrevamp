package de.fiereu.platrevamp.server.game.storage

import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.atomic.AtomicLong
import javax.inject.Inject
import javax.inject.Singleton

const val MAILBOX_CAP = 250

data class MailCopy(
    val id: Long,
    val senderId: Long,
    val senderName: String,
    val recipientId: Long,
    val recipientName: String,
    val subject: String,
    val body: String,
    val sentAt: Int,
    var unread: Boolean,
)

@Singleton
class MailStore @Inject constructor() {
  private val nextId = AtomicLong(1)
  private val inbox = ConcurrentHashMap<Long, MutableList<MailCopy>>()
  private val sent = ConcurrentHashMap<Long, MutableList<MailCopy>>()

  fun newId(): Long = nextId.getAndIncrement()

  fun inboxOf(charId: Long): List<MailCopy> = inbox[charId]?.toList() ?: emptyList()

  fun sentOf(charId: Long): List<MailCopy> = sent[charId]?.toList() ?: emptyList()

  fun inboxCount(charId: Long): Int = inbox[charId]?.size ?: 0

  fun sentCount(charId: Long): Int = sent[charId]?.size ?: 0

  fun prependInbox(charId: Long, copy: MailCopy) {
    inbox.getOrPut(charId) { CopyOnWriteArrayList() }.add(0, copy)
  }

  fun prependSent(charId: Long, copy: MailCopy) {
    sent.getOrPut(charId) { CopyOnWriteArrayList() }.add(0, copy)
  }

  fun find(charId: Long, mailId: Long): MailCopy? =
      inbox[charId]?.firstOrNull { it.id == mailId }
          ?: sent[charId]?.firstOrNull { it.id == mailId }

  fun isInbox(charId: Long, mailId: Long): Boolean =
      inbox[charId]?.any { it.id == mailId } == true

  fun remove(charId: Long, mailId: Long): Boolean {
    val fromInbox = inbox[charId]?.removeAll { it.id == mailId } == true
    val fromSent = sent[charId]?.removeAll { it.id == mailId } == true
    return fromInbox || fromSent
  }
}
