package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.net.game.codecs.SkinSet
import de.fiereu.platrevamp.net.game.packets.DuelInviteOutcomePacket
import de.fiereu.platrevamp.net.game.packets.DuelInvitePacket
import de.fiereu.platrevamp.net.game.packets.InGameChallengeResponsePacket
import de.fiereu.platrevamp.net.game.packets.LinkBattleDataPacket
import de.fiereu.platrevamp.net.game.packets.LinkBattleOpenPacket
import de.fiereu.platrevamp.server.game.session.CLIENT_RUNS_SCRIPTS
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.session.SessionRegistry
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import io.github.oshai.kotlinlogging.KotlinLogging
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/** How long a challenge stands before it lapses. */
private const val INVITE_TTL_MS = 60_000L

/** `MMO_LINK_BLOB_MAX`, the widest link battle blob the receiving client will accept. */
private const val MAX_LINK_BLOB_BYTES = 512

/** What both sides hear when nothing opened. */
private const val COULD_NOT_START = "The battle could not start."

/** The three answers the challenger can hear. Retail's byte has no measured meaning. */
private const val OUTCOME_DECLINED: Byte = 0
private const val OUTCOME_ACCEPTED: Byte = 1
private const val OUTCOME_LAPSED: Byte = 2

private data class PendingInvite(
    val fromId: Long,
    val toId: Long,
    val fromName: String,
    val sentAt: Long,
)

/**
 * One running native link battle: two clients whose engines compute the fight between them, and a
 * server that only relays.
 *
 * [hostId] is net id 0, which is the side whose engine runs the simulation; [guestId] is net id 1
 * and presents from the messages the host emits. Neither party is written back when the fight ends
 * -- the engine does not persist a link battle's damage, and this server does not invent a rule the
 * engine does not have -- so [result] is the whole of what a finished duel leaves behind.
 */
private class LinkBattle(
    val id: Int,
    val hostId: Long,
    val guestId: Long,
) {
  val result = ConcurrentHashMap<Long, Int>()

  /**
   * Set once the fight has been settled, so a second report changes nothing.
   *
   * Atomic rather than a plain flag because the two results arrive on different event-loop threads
   * and a check-then-act lets both through: both sides then heard their own result twice.
   */
  val settled = AtomicBoolean(false)

  fun peerOf(charId: Long): Long? =
      when (charId) {
        hostId -> guestId
        guestId -> hostId
        else -> null
      }
}

/**
 * Challenging another player, and the native link battle an accepted challenge opens.
 *
 * A challenge is an offer now, not a start: [challenge] puts a [DuelInvitePacket] in front of the
 * target and waits. Only [onResponse] with an accept opens anything, and either side may let it
 * lapse. That is the retail shape -- 31914's duel prompt is a yes/no in front of the challenged
 * player -- and it is also the only shape a *link* battle can take, because both engines have to
 * agree to enter the same scene at the same moment.
 *
 * What an accepted challenge opens is not a server-side simulation. Both clients run the engine's
 * own link battle: one of them (net id 0) computes the fight and the other presents the message
 * stream it emits, exactly as two linked DS systems do, and this service is the wire between them.
 * It never reads a relayed blob -- the payload is the engine's own protocol and its meaning belongs
 * to the two engines -- it only keeps the pair, the ids and the lifetime.
 *
 * Two clients that do not run the engine (no [CLIENT_RUNS_SCRIPTS]) cannot hold a link battle
 * between them, so those fall back to [BattleService.startPlayerBattle] and its server-side turn
 * engine.
 */
@Singleton
class DuelService
@Inject
constructor(
    private val sessions: SessionRegistry,
    private val store: CharacterStore,
    private val battles: BattleService,
) {
  private val invites = ConcurrentHashMap<Long, PendingInvite>()
  private val running = ConcurrentHashMap<Long, LinkBattle>()
  private val nextId = AtomicInteger(1)

  /** Offer [foeSession]'s player a duel with [session]'s. */
  fun challenge(session: SessionContext, foeSession: SessionContext) {
    val charId = session.attributes[PLAYER_STATE]?.characterId ?: return
    val foeId = foeSession.attributes[PLAYER_STATE]?.characterId ?: return
    if (charId == foeId) return
    if (battles.inBattle(charId) || running.containsKey(charId)) {
      session.send(notice("You are already in a battle."))
      return
    }
    if (battles.inBattle(foeId) || running.containsKey(foeId)) {
      session.send(notice("They are already in a battle."))
      return
    }
    val self = store.getCharacter(charId) ?: return
    val foe = store.getCharacter(foeId) ?: return
    if (self.pokemon.none { it.container == PokemonContainer.PARTY && !it.isEgg && it.hp > 0 }) {
      session.send(notice("All of your monsters have fainted."))
      return
    }
    if (foe.pokemon.none { it.container == PokemonContainer.PARTY && !it.isEgg && it.hp > 0 }) {
      session.send(notice("They have no monster that can fight."))
      return
    }
    sweepLapsed()
    val standing = invites[foeId]
    if (standing != null && standing.fromId != charId) {
      session.send(notice("${foe.info.name} is already being challenged."))
      return
    }
    invites[foeId] = PendingInvite(charId, foeId, self.info.name, System.currentTimeMillis())
    // A duel is the one door the mark does not close. Nothing changes hands in a friendly battle,
    // so refusing it would take a player's own progress away from them for nothing; what the other
    // player is owed is the chance to know before they say yes, so each side hears about the other
    // and hears it before the box goes up.
    if (self.pokemon.partyHoldsOfflineOrigin()) {
      foeSession.send(notice(offlineOriginNotice(self.info.name)))
    }
    if (foe.pokemon.partyHoldsOfflineOrigin()) {
      session.send(notice(offlineOriginNotice(foe.info.name)))
    }
    foeSession.send(DuelInvitePacket(flags = 0, requestType = 0, name = self.info.name))
    foeSession.send(notice("${self.info.name} wants to battle! Answer the challenge."))
    session.send(notice("Waiting for ${foe.info.name} to answer..."))
    log.info { "Duel offered char=$charId (${self.info.name}) -> char=$foeId (${foe.info.name})" }
  }

  /** The challenged player answered. An accept is the only thing that opens a battle. */
  fun onResponse(event: PacketEvent<InGameChallengeResponsePacket>) {
    val session = event.session
    val charId = session.attributes[PLAYER_STATE]?.characterId ?: return
    sweepLapsed()
    val invite = invites.remove(charId)
    if (invite == null) {
      session.send(notice("Nobody is challenging you."))
      return
    }
    val challenger = sessions.getByCharacterId(invite.fromId)
    if (challenger == null) {
      session.send(notice("${invite.fromName} is no longer here."))
      return
    }
    if (!event.packet.accepted) {
      challenger.send(DuelInviteOutcomePacket(OUTCOME_DECLINED))
      challenger.send(notice("Your challenge was declined."))
      session.send(notice("Challenge declined."))
      log.info { "Duel declined char=$charId <- char=${invite.fromId}" }
      return
    }
    challenger.send(DuelInviteOutcomePacket(OUTCOME_ACCEPTED))
    seat(challenger, invite.fromId, session, charId)
  }

  /** Withdraw whatever this character has open when the session goes. */
  fun onDisconnect(session: SessionContext) {
    val charId = session.attributes[PLAYER_STATE]?.characterId ?: return
    invites.remove(charId)?.let { invite ->
      sessions.getByCharacterId(invite.fromId)?.let {
        it.send(DuelInviteOutcomePacket(OUTCOME_LAPSED))
        it.send(notice("Your challenge lapsed."))
      }
    }
    invites.entries.removeIf { it.value.fromId == charId }
    val battle = running[charId] ?: return
    val peerId = battle.peerOf(charId)
    close(battle)
    if (peerId != null) {
      sessions.getByCharacterId(peerId)?.let {
        it.send(LinkBattleDataPacket(battle.id, LinkBattleDataPacket.KIND_LEAVE, ByteArray(0)))
        it.send(notice("Your opponent left the battle."))
      }
    }
  }

  /**
   * One blob of a running link battle. The payload is the engine's own -- a BattleMessageInfo and
   * its body, or a sync tag -- and is relayed byte for byte to the peer once its shape is one the
   * peer's engine can take ([linkBattleDataIsSound]). A result is the one kind this side does read,
   * because it is what ends the session.
   */
  fun onLinkData(event: PacketEvent<LinkBattleDataPacket>) {
    val session = event.session
    val charId = session.attributes[PLAYER_STATE]?.characterId ?: return
    val battle = running[charId] ?: return
    val packet = event.packet
    if (packet.battleId != battle.id) return
    if (tooWide(charId, packet.payload.size)) return
    val peerId = battle.peerOf(charId) ?: return
    when (packet.kind) {
      LinkBattleDataPacket.KIND_RESULT -> {
        battle.result[charId] = if (packet.payload.isEmpty()) 0 else packet.payload[0].toInt()
        if (battle.result.size == 2) finish(battle)
      }
      LinkBattleDataPacket.KIND_LEAVE -> {
        sessions.getByCharacterId(peerId)?.let {
          it.send(LinkBattleDataPacket(battle.id, LinkBattleDataPacket.KIND_LEAVE, ByteArray(0)))
          it.send(notice("Your opponent left the battle."))
        }
        close(battle)
      }
      else -> {
        if (!linkBattleDataIsSound(packet, from = if (charId == battle.hostId) 0 else 1)) {
          log.warn { "char=$charId sent a link battle message no engine sends, dropped" }
          return
        }
        sessions.getByCharacterId(peerId)?.send(packet)
      }
    }
  }

  /**
   * Whether a blob is wider than the peer could hold anyway.
   *
   * `mmo_game_read_link_battle_data` refuses a body past `MMO_LINK_BLOB_MAX` whole, on the grounds
   * that half a battle message handed to the engine is worse than none, so a payload past it is
   * undeliverable before it leaves. The codec would carry 64KB of it, and relaying that is the
   * peer's bandwidth and the peer's parser spent on something they will drop.
   */
  private fun tooWide(charId: Long, bytes: Int): Boolean {
    if (bytes <= MAX_LINK_BLOB_BYTES) return false
    log.warn {
      "char=$charId relayed $bytes link battle bytes, past the engine's own" +
          " $MAX_LINK_BLOB_BYTES, dropped"
    }
    return true
  }

  /** True while this character is inside a native link battle. */
  fun inLinkBattle(charId: Long): Boolean = running.containsKey(charId)

  /**
   * Open a link battle between two players who have already agreed to one.
   *
   * The challenge path calls this on an accept; matchmaking calls it when a round pairs two
   * signups. Nothing here asks whether they wanted it -- that question belongs to the caller.
   *
   * Returns false when the pair could not be seated at all: a party that cannot fight, or a player
   * who is already fighting. A pair that falls back to the server-side turn engine counts as
   * seated.
   */
  fun seat(
      hostSession: SessionContext,
      hostId: Long,
      guestSession: SessionContext,
      guestId: Long,
  ): Boolean {
    val host = store.getCharacter(hostId) ?: return false
    val guest = store.getCharacter(guestId) ?: return false
    val hostParty = host.pokemon.filter { it.container == PokemonContainer.PARTY }
    val guestParty = guest.pokemon.filter { it.container == PokemonContainer.PARTY }
    if (hostParty.isEmpty() || guestParty.isEmpty()) {
      return refuse(hostSession, guestSession, COULD_NOT_START)
    }
    // Whoever is already fighting is not free to be seated again, however the caller reached here.
    // A challenge is checked when it is offered and answered up to a minute later, and a queue's
    // round pairs off a snapshot taken before the round began, so neither caller's own check still
    // holds by the time it gets here.
    val busy =
        when {
          battles.inBattle(hostId) || running.containsKey(hostId) -> host.info.name
          battles.inBattle(guestId) || running.containsKey(guestId) -> guest.info.name
          else -> null
        }
    if (busy != null) {
      log.info { "Duel char=$hostId vs char=$guestId refused: $busy is already in a battle" }
      return refuse(hostSession, guestSession, "$busy is already in a battle.")
    }
    // A link battle needs two engines. Anything else keeps the server-side turn engine.
    if (hostSession.attributes[CLIENT_RUNS_SCRIPTS] != true ||
        guestSession.attributes[CLIENT_RUNS_SCRIPTS] != true) {
      log.info { "Duel char=$hostId vs char=$guestId falls back to the server turn engine" }
      battles.startPlayerBattle(hostSession, guestSession)
      return true
    }
    val battle = LinkBattle(nextId.getAndIncrement(), hostId, guestId)
    if (!claim(battle)) {
      log.warn { "Duel char=$hostId vs char=$guestId lost the race for a seat" }
      return refuse(hostSession, guestSession, COULD_NOT_START)
    }
    // Each side is told the *other* party: its own it already holds, and both build the same two
    // from the same records.
    hostSession.send(
        LinkBattleOpenPacket(
            battle.id,
            0,
            guest.info.name,
            guest.info.rivalSex.toInt() and 0xFF,
            guestParty,
            SkinSet(guest.info.skinRegionSelectionIndex, guest.skins)))
    guestSession.send(
        LinkBattleOpenPacket(
            battle.id,
            1,
            host.info.name,
            host.info.rivalSex.toInt() and 0xFF,
            hostParty,
            SkinSet(host.info.skinRegionSelectionIndex, host.skins)))
    hostSession.send(notice("Battle with ${guest.info.name}!"))
    guestSession.send(notice("Battle with ${host.info.name}!"))
    log.info {
      "Link battle ${battle.id}: char=$hostId (${host.info.name}, net 0)" +
          " vs char=$guestId (${guest.info.name}, net 1)"
    }
    return true
  }

  /**
   * Both scenes ended. The engine's result mask is reported by each client for itself, so the two
   * reports have to be each other's mirror; a pair that is not is recorded rather than resolved,
   * because nothing on this side computed the fight and there is no third account of it.
   */
  private fun finish(battle: LinkBattle) {
    // Exactly one thread ends it, whichever gets here first with both reports in.
    if (!battle.settled.compareAndSet(false, true)) return
    val hostResult = battle.result[battle.hostId] ?: 0
    val guestResult = battle.result[battle.guestId] ?: 0
    close(battle)
    val hostName = store.getCharacter(battle.hostId)?.info?.name ?: "Someone"
    val guestName = store.getCharacter(battle.guestId)?.info?.name ?: "Someone"
    if (!mirrored(hostResult, guestResult)) {
      log.warn {
        "Link battle ${battle.id} ended with results that do not mirror:" +
            " $hostName=$hostResult $guestName=$guestResult"
      }
    }
    sessions.getByCharacterId(battle.hostId)?.send(notice(resultLine(hostResult, guestName)))
    sessions.getByCharacterId(battle.guestId)?.send(notice(resultLine(guestResult, hostName)))
    log.info { "Link battle ${battle.id} ended: $hostName=$hostResult $guestName=$guestResult" }
  }

  /** Tell both sides nothing opened, and answer [seat] with it. */
  private fun refuse(host: SessionContext, guest: SessionContext, message: String): Boolean {
    host.send(notice(message))
    guest.send(notice(message))
    return false
  }

  /**
   * Take both seats or neither.
   *
   * Two `putIfAbsent`s rather than a pair of plain puts: the check above is a moment old by the
   * time it gets here, and a put that lands on a seat somebody else is holding leaves that battle's
   * peer inside a fight with nothing on the other side of it and nothing left that can close it --
   * they stay [inLinkBattle] for as long as the session lasts, which also shuts them out of trading
   * and of every queue.
   */
  private fun claim(battle: LinkBattle): Boolean {
    if (running.putIfAbsent(battle.hostId, battle) != null) return false
    if (running.putIfAbsent(battle.guestId, battle) != null) {
      running.remove(battle.hostId, battle)
      return false
    }
    return true
  }

  private fun close(battle: LinkBattle) {
    running.remove(battle.hostId, battle)
    running.remove(battle.guestId, battle)
  }

  private fun sweepLapsed() {
    val now = System.currentTimeMillis()
    invites.entries.removeIf { (_, invite) ->
      val lapsed = now - invite.sentAt > INVITE_TTL_MS
      if (lapsed) {
        sessions.getByCharacterId(invite.fromId)?.let {
          it.send(DuelInviteOutcomePacket(OUTCOME_LAPSED))
          it.send(notice("Your challenge lapsed."))
        }
      }
      lapsed
    }
  }

  private companion object {
    /** The engine's own BATTLE_RESULT values, which are what a client reports. */
    const val RESULT_WIN = 1
    const val RESULT_LOSE = 2
    const val RESULT_DRAW = 3
    const val RESULT_FLED = 5

    fun mirrored(a: Int, b: Int): Boolean =
        (a == RESULT_WIN && b == RESULT_LOSE) ||
            (a == RESULT_LOSE && b == RESULT_WIN) ||
            (a == RESULT_DRAW && b == RESULT_DRAW) ||
            (a == RESULT_FLED && b == RESULT_WIN) ||
            (a == RESULT_WIN && b == RESULT_FLED)

    fun resultLine(result: Int, foeName: String): String =
        when (result) {
          RESULT_WIN -> "You won against $foeName!"
          RESULT_LOSE -> "You lost to $foeName."
          RESULT_DRAW -> "The battle with $foeName was a draw."
          RESULT_FLED -> "You forfeited the battle with $foeName."
          else -> "The battle with $foeName ended."
        }
  }
}
