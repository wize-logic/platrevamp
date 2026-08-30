package de.fiereu.platrevamp.server.login.auth

import de.fiereu.platrevamp.common.utils.toHex
import java.security.MessageDigest
import java.security.SecureRandom

/**
 * The long lived credential a client keeps in place of a password.
 *
 * It used to be an HMAC over the user id, signed with the same secret, algorithm and shape as the
 * short lived ticket the game server verifies. That made two things true at once: a blob that
 * verified as one verified as the other, because nothing in the tag said which it was; and the game
 * server holds that secret, so a compromise there could mint thirty day credentials for every
 * account. Nothing could withdraw one either, because a stateless signature is valid until it
 * expires and `token_epoch`, the column written to make revocation possible, was never written.
 *
 * So it is a row now rather than a signature. The token is [TOKEN_BYTES] of randomness, the server
 * keeps only its hash, and revoking one is deleting it. No key is involved, so no other server can
 * make one, and there is no second HMAC type left for the ticket to be confused with.
 *
 * A token is spent when it is used: [consume] deletes the row it matched and the caller issues a
 * fresh one. That keeps the sliding expiry the old scheme had, and it means a copy somebody else
 * took stops working the moment the real owner signs in.
 */
interface RememberMeTokens {

  /** A new token for this user. The bytes go to the client; only their hash is kept. */
  suspend fun issue(userId: Int): ByteArray

  /** The user these bytes belong to, spending the token. Null when it is unknown or expired. */
  suspend fun consume(token: ByteArray): Int?

  /** Drop every token this user holds, which is what signing them out everywhere means. */
  suspend fun revokeAll(userId: Int): Int

  companion object {
    /** Enough that guessing one is not a strategy. */
    const val TOKEN_BYTES = 32

    private val random = SecureRandom()

    fun newToken(): ByteArray = ByteArray(TOKEN_BYTES).also(random::nextBytes)

    /**
     * What goes in the column. A plain digest rather than a password hash on purpose: the input is
     * 256 bits of randomness, so there is no guessing to slow down, and a login should not pay for
     * stretching something that was never a password.
     */
    fun fingerprint(token: ByteArray): String =
        MessageDigest.getInstance("SHA-256").digest(token).toHex()
  }
}
