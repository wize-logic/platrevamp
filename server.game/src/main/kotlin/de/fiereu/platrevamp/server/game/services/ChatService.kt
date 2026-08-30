package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.enums.ChatType
import de.fiereu.platrevamp.common.enums.Language
import de.fiereu.platrevamp.net.game.packets.ChatMessagePacket
import de.fiereu.platrevamp.net.game.packets.ChatMessageSendPacket
import de.fiereu.platrevamp.server.game.services.command.ChatCommandService
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.session.PlayerState
import de.fiereu.platrevamp.server.game.session.SessionRegistry
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/**
 * The channels a client may send on.
 *
 * The mode byte used to be an index straight into [ChatType], so a client could pick any of them,
 * and three of them are not channels at all. [ChatType.SYSTEM_ANNOUNCEMENTS] and
 * [ChatType.GAME_NOTIFICATIONS] are what this server speaks with: the codec short-forms both with
 * no sender field, so a line sent on one arrives looking exactly like the server's own, and every
 * notice in the game is one of them. A player could announce a fake rule to everyone online in the
 * server's own voice, which is the shape most scams in a game like this take. [ChatType.BATTLE]
 * rides its own packet and is scoped to one battle by `BattleService.onBattleChat`, so arriving
 * here it is only a way around that scoping.
 *
 * The rest are the send-channel picker's own values (`MMO_CHAT_*` in `mmo/include/game.h`). The
 * unnamed ones in between are not channels either, and no client picks one.
 */
private val SENDABLE_CHANNELS =
    setOf(
        ChatType.NORMAL,
        ChatType.SHOUT,
        ChatType.WHISPER,
        ChatType.TRADE,
        ChatType.GLOBAL,
        ChatType.CHANNEL,
        ChatType.TEAM,
        ChatType.LINK,
    )

/**
 * The longest line this server passes on, which is `MMO_CHAT_TEXT_MAX`, the client's own ceiling.
 *
 * A line is copied to every session on its channel, so its length is multiplied by the number of
 * players online before it leaves. The codec reads a null-terminated string with no ceiling of its
 * own, so one full frame is about 32,000 characters and nothing between there and here shortened
 * it. Cut rather than refused: the client cannot exceed this, so a line that does was built by
 * something else, and cutting it costs a real player nothing.
 */
private const val MAX_CHAT_CHARS = 128

@Singleton
class ChatService
@Inject
constructor(
    private val commands: ChatCommandService,
    private val sessions: SessionRegistry,
    private val characters: CharacterStore,
    private val violations: ViolationLog,
) {

  /**
   * How fast a player may say things.
   *
   * The length of a line was capped and the rate was not, and length is the smaller half: a line is
   * copied to every session on its channel, so a global one costs the server the number of players
   * online for every packet the sender pays for. That is the largest amplification on this wire.
   * One a second with six in hand is faster than anybody types and far slower than a socket.
   */
  private val pace = PaceLimit(burst = 6.0, perSecond = 1.0)

  /**
   * A line the player typed. A leading `/` is a server command and stays on this session.
   * Everything else is delivered as ChatMessage to the sender and to everyone else listening on
   * that channel: NORMAL is the local channel and reaches the sender's map, GLOBAL and TRADE are
   * server-wide, a WHISPER reaches its one target. (BATTLE rides its own packet and is scoped by
   * [BattleService.onBattleChat].)
   */
  suspend fun onSend(session: SessionContext, packet: ChatMessageSendPacket) {
    val raw = packet.message ?: packet.target
    if (commands.tryHandle(session, raw)) return

    val text = raw.trim()
    if (text.isEmpty()) return

    val state = session.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId
    if (charId != null && !pace.allow(charId)) {
      violations.record(
          charId, ViolationLog.Kind.IMPOSSIBLE_PACE, "is talking faster than anybody types")
      return
    }
    val me = state.characterId?.let(characters::getCharacter) ?: return
    val type = typeForMode(packet.mode) ?: return
    val body =
        (if (type == ChatType.WHISPER) (packet.message ?: "").trim() else text).cut(me.info.id)
    if (body.isEmpty()) return

    val outgoing =
        ChatMessagePacket(
            type = type,
            language = Language.EN,
            message = body,
            sender = me.info.name,
            senderId = me.info.id,
        )

    if (type == ChatType.WHISPER) {
      deliverWhisper(session, packet.target.trim(), outgoing)
    } else {
      // The local channel is the sender's map; the named channels are the whole server.
      val local = type == ChatType.NORMAL
      for (id in sessions.onlineCharacterIds()) {
        val ctx = sessions.getByCharacterId(id) ?: continue
        if (!ctx.channel.isActive) continue
        if (local && !sameMap(state, ctx.attributes[PLAYER_STATE])) continue
        ctx.send(outgoing)
      }
    }
  }

  private fun sameMap(a: PlayerState, b: PlayerState?): Boolean =
      b != null && a.regionId == b.regionId && a.bankId == b.bankId && a.mapId == b.mapId

  private fun deliverWhisper(from: SessionContext, name: String, packet: ChatMessagePacket) {
    if (name.isEmpty()) {
      from.send(notice("Whisper who?"))
      return
    }
    val targetId =
        sessions.onlineCharacterIds().firstOrNull { id ->
          characters.getCharacter(id)?.info?.name.equals(name, ignoreCase = true)
        }
    if (targetId == null) {
      from.send(notice("No one by that name is online."))
      return
    }
    from.send(packet)
    if (targetId != packet.senderId) {
      sessions.getByCharacterId(targetId)?.takeIf { it.channel.isActive }?.send(packet)
    }
  }

  /** The channel this mode names, or null when it names one no client may send on. */
  private fun typeForMode(mode: Byte): ChatType? {
    val type = ChatType.entries.getOrNull(mode.toInt()) ?: return ChatType.NORMAL
    if (type in SENDABLE_CHANNELS) return type
    log.warn { "A client asked to speak on $type, which is not a channel it may send on" }
    return null
  }

  private fun String.cut(charId: Long): String {
    if (length <= MAX_CHAT_CHARS) return this
    log.warn { "char=$charId sent a $length character line, cut to $MAX_CHAT_CHARS" }
    return take(MAX_CHAT_CHARS)
  }
}
