package de.fiereu.platrevamp.server.game.session

import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.server.game.storage.CharacterPresence
import io.netty.channel.Channel
import java.util.concurrent.ConcurrentHashMap
import javax.inject.Inject
import javax.inject.Singleton

@Singleton
class SessionRegistry @Inject constructor() : CharacterPresence {
  private val sessionsByChannel = ConcurrentHashMap<Channel, SessionContext>()
  private val sessionsByCharacter = ConcurrentHashMap<Long, SessionContext>()
  private val sessionsByUser = ConcurrentHashMap<Int, SessionContext>()

  fun register(ctx: SessionContext) {
    sessionsByChannel[ctx.channel] = ctx
  }

  fun unregister(ctx: SessionContext) {
    sessionsByChannel.remove(ctx.channel)
    val state = ctx.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId
    if (charId != null) {
      unbindCharacter(charId, ctx)
    }
    releaseUser(state.userId, ctx)
  }

  /**
   * Makes [ctx] the one session holding [userId], and answers with the session that held it before.
   * An account is played by one client at a time, so a second join displaces the first rather than
   * running beside it.
   */
  fun claimUser(userId: Int, ctx: SessionContext): SessionContext? = sessionsByUser.put(userId, ctx)

  /**
   * Drops [ctx]'s hold on [userId]. Value-checked: a displaced session is cleaned up after the one
   * that replaced it has already claimed the account, and must not take the new claim with it.
   */
  fun releaseUser(userId: Int, ctx: SessionContext) {
    sessionsByUser.remove(userId, ctx)
  }

  fun sessionForUser(userId: Int): SessionContext? = sessionsByUser[userId]

  fun bindCharacter(ctx: SessionContext, characterId: Long) {
    sessionsByCharacter[characterId] = ctx
  }

  /**
   * Drops [ctx]'s hold on [characterId] and answers whether it had one.
   *
   * Value-checked for the same reason as [releaseUser], and the answer is what a disconnect needs.
   * A session displaced by a later join on the same account is torn down whenever its socket
   * finally goes, and for a client that died without closing one that is minutes after the newcomer
   * started playing -- so by then the character belongs to somebody who is still in the world with
   * it, and everything a disconnect does to a character rather than to a socket has to be skipped.
   * Removing and asking in one step, rather than reading the binding and then acting on what it
   * said, is what leaves no gap for the newcomer to arrive in.
   */
  fun unbindCharacter(characterId: Long, ctx: SessionContext): Boolean =
      sessionsByCharacter.remove(characterId, ctx)

  fun getByCharacterId(id: Long): SessionContext? = sessionsByCharacter[id]

  /**
   * Whether a session is holding [characterId], which is what the store asks before letting a
   * character it loaded on somebody else's behalf go again. Bound and unbound around the character
   * rather than around the socket, so a client that died without closing stops counting as soon as
   * the account is played again rather than when its socket finally times out.
   */
  override fun isOnline(characterId: Long): Boolean = sessionsByCharacter.containsKey(characterId)

  fun onlineCharacterIds(): Set<Long> = sessionsByCharacter.keys

  fun forEachBound(block: (SessionContext) -> Unit) {
    sessionsByCharacter.values.forEach(block)
  }
}
