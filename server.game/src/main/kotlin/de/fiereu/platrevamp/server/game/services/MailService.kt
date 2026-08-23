package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.net.game.packets.MailComposeSendPacket
import de.fiereu.platrevamp.net.game.packets.MailDeletePacket
import de.fiereu.platrevamp.net.game.packets.MailDetail
import de.fiereu.platrevamp.net.game.packets.MailDetailPacket
import de.fiereu.platrevamp.net.game.packets.MailDetailRequestPacket
import de.fiereu.platrevamp.net.game.packets.MailEntry
import de.fiereu.platrevamp.net.game.packets.MailPageRequestPacket
import de.fiereu.platrevamp.net.game.packets.MailResultPacket
import de.fiereu.platrevamp.net.game.packets.MailboxCountsPacket
import de.fiereu.platrevamp.net.game.packets.MailboxPagePacket
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.session.SessionRegistry
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.MAILBOX_CAP
import de.fiereu.platrevamp.server.game.storage.MailCopy
import de.fiereu.platrevamp.server.game.storage.MailStore
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/* sj1.Y90 as f/oP1 reads it. */
private const val MAIL_OK = 0
private const val MAIL_THEIR_BOX_FULL = 2
private const val MAIL_SUBJECT_LEN = 5
private const val MAIL_BODY_LEN = 6
private const val MAIL_ATTACH_ITEM = 8
private const val MAIL_SELF = 15
private const val MAIL_OWN_BOX_FULL = 18
private const val MAIL_NOT_RECENT = 19

@Singleton
class MailService
@Inject
constructor(
    private val mailStore: MailStore,
    private val characterStore: CharacterStore,
    private val sessionRegistry: SessionRegistry,
) {

  fun sendMailbox(ctx: SessionContext) {
    val charId = ctx.attributes[PLAYER_STATE]?.characterId ?: return
    ctx.send(buildCounts(charId))
    ctx.send(buildPage(charId, page = 0, sent = false))
  }

  fun onCompose(event: PacketEvent<MailComposeSendPacket>) {
    val ctx = event.session
    val state = ctx.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId ?: return
    val stored = characterStore.getCharacter(charId) ?: return
    val packet = event.packet
    log.info { "MailCompose char=$charId to='${packet.recipientName}'" }

    if (packet.attachments.isNotEmpty()) {
      ctx.send(MailResultPacket(MAIL_ATTACH_ITEM))
      return
    }
    if (packet.subject.length !in 3..40) {
      ctx.send(MailResultPacket(MAIL_SUBJECT_LEN))
      return
    }
    if (packet.body.length !in 3..2000) {
      ctx.send(MailResultPacket(MAIL_BODY_LEN))
      return
    }
    if (packet.recipientName.equals(stored.info.name, ignoreCase = true)) {
      ctx.send(MailResultPacket(MAIL_SELF))
      return
    }
    if (mailStore.sentCount(charId) >= MAILBOX_CAP) {
      ctx.send(MailResultPacket(MAIL_OWN_BOX_FULL))
      return
    }

    val target = resolveRecipient(packet.recipientName)
    if (target == null) {
      ctx.send(MailResultPacket(MAIL_NOT_RECENT))
      return
    }
    if (mailStore.inboxCount(target.first) >= MAILBOX_CAP) {
      ctx.send(MailResultPacket(MAIL_THEIR_BOX_FULL))
      return
    }

    val now = (System.currentTimeMillis() / 1000L).toInt()
    val inboxCopy =
        MailCopy(
            id = mailStore.newId(),
            senderId = charId,
            senderName = stored.info.name,
            recipientId = target.first,
            recipientName = target.second,
            subject = packet.subject,
            body = packet.body,
            sentAt = now,
            unread = true,
        )
    val sentCopy = inboxCopy.copy(id = mailStore.newId(), unread = false)
    mailStore.prependInbox(target.first, inboxCopy)
    mailStore.prependSent(charId, sentCopy)

    ctx.send(MailResultPacket(MAIL_OK))
    ctx.send(buildCounts(charId))
    ctx.send(buildPage(charId, page = 0, sent = true))

    sessionRegistry.getByCharacterId(target.first)?.let { other ->
      other.send(buildCounts(target.first))
      other.send(buildPage(target.first, page = 0, sent = false))
    }
  }

  fun onPageRequest(event: PacketEvent<MailPageRequestPacket>) {
    val ctx = event.session
    val charId = ctx.attributes[PLAYER_STATE]?.characterId ?: return
    ctx.send(buildCounts(charId))
    ctx.send(buildPage(charId, event.packet.page, event.packet.sent))
  }

  fun onDetailRequest(event: PacketEvent<MailDetailRequestPacket>) {
    val ctx = event.session
    val charId = ctx.attributes[PLAYER_STATE]?.characterId ?: return
    val copy = mailStore.find(charId, event.packet.mailId)
    if (copy == null) {
      ctx.send(MailDetailPacket(sent = false, mail = null))
      return
    }
    copy.unread = false
    val sent = !mailStore.isInbox(charId, copy.id)
    ctx.send(buildCounts(charId))
    ctx.send(buildPage(charId, page = 0, sent = sent))
    ctx.send(MailDetailPacket(sent = sent, mail = toDetail(copy)))
  }

  fun onDelete(event: PacketEvent<MailDeletePacket>) {
    val ctx = event.session
    val charId = ctx.attributes[PLAYER_STATE]?.characterId ?: return
    val sent = mailStore.sentOf(charId).any { it.id == event.packet.mailId }
    mailStore.remove(charId, event.packet.mailId)
    ctx.send(buildCounts(charId))
    ctx.send(buildPage(charId, event.packet.page, sent))
  }

  private fun resolveRecipient(name: String): Pair<Long, String>? {
    for (id in sessionRegistry.onlineCharacterIds()) {
      val stored = characterStore.getCharacter(id) ?: continue
      if (stored.info.name.equals(name, ignoreCase = true)) return id to stored.info.name
    }
    val cached = characterStore.findCachedByName(name) ?: return null
    return cached.info.id to cached.info.name
  }

  private fun buildCounts(charId: Long): MailboxCountsPacket {
    val inbox = mailStore.inboxCount(charId).toShort()
    val sent = mailStore.sentCount(charId).toShort()
    return MailboxCountsPacket(inbox = inbox, inboxSeen = inbox, sent = sent)
  }

  private fun buildPage(charId: Long, page: Short, sent: Boolean): MailboxPagePacket {
    if (page.toInt() != 0) return MailboxPagePacket(page, sent, emptyList())
    val rows = if (sent) mailStore.sentOf(charId) else mailStore.inboxOf(charId)
    return MailboxPagePacket(page, sent, rows.map { toEntry(it) })
  }

  private fun toEntry(copy: MailCopy): MailEntry =
      MailEntry(
          mailId = copy.id,
          recipientId = copy.recipientId,
          senderId = copy.senderId,
          staffKind = 0,
          senderName = copy.senderName,
          recipientName = copy.recipientName,
          sentAt = copy.sentAt,
          subject = copy.subject,
          unread = if (copy.unread) 1 else 0,
          hasAttachments = false,
      )

  private fun toDetail(copy: MailCopy): MailDetail =
      MailDetail(
          mailId = copy.id,
          recipientId = copy.recipientId,
          senderId = copy.senderId,
          staffKind = 0,
          senderName = copy.senderName,
          recipientName = copy.recipientName,
          sentAt = copy.sentAt,
          subject = copy.subject,
          body = copy.body,
          unread = if (copy.unread) 1 else 0,
          hasAttachments = false,
      )
}
