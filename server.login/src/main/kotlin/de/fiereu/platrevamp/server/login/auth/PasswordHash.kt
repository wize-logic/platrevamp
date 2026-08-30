package de.fiereu.platrevamp.server.login.auth

import java.security.MessageDigest
import java.security.SecureRandom
import java.util.Base64
import javax.crypto.SecretKeyFactory
import javax.crypto.spec.PBEKeySpec

/**
 * How a credential is stored, and why it is not what the client sent.
 *
 * The client hashes the password before it sends it, so what arrives is a SHA-1 of it and that is
 * what this server used to keep, one column, unsalted, no work factor. It made the column itself
 * the credential: the value in the row is exactly the value the wire carries, so anyone who read
 * the table, from a backup, a snapshot, or a dump, could log in as every account without breaking
 * anything at all. Identical passwords also produced identical rows.
 *
 * The client cannot be changed from here, so what arrives is still a SHA-1. What changed is that it
 * is no longer stored: the row now holds PBKDF2 over it, with a salt of its own. A read of the
 * table now yields something that is not the wire value and cannot be replayed as one, and getting
 * back to a password means running the whole guess through PBKDF2 first.
 *
 * PBKDF2 rather than bcrypt or argon2 because it is in the JDK, and this repository is mirrored
 * publicly, so a new dependency is a bigger decision than a strong one already at hand.
 *
 * The stored string carries its own parameters, so the cost can be raised later and every row
 * written before that still verifies:
 * ```
 * pbkdf2-sha256$<iterations>$<salt base64>$<derived key base64>
 * ```
 */
object PasswordHash {

  private const val ALGORITHM = "PBKDF2WithHmacSHA256"
  private const val PREFIX = "pbkdf2-sha256"
  private const val SALT_BYTES = 16
  private const val KEY_BITS = 256

  /**
   * The work factor a new credential is written with, which is the figure the OWASP guidance names
   * for this algorithm. About 150ms on the machine it was measured on: a real cost to a guess and
   * an unnoticeable one to a login.
   *
   * It was a third of this while nothing limited how many attempts a peer could make, because the
   * work is spent before the answer is known and every attempt would have been server CPU somebody
   * else asked for. [LoginAttemptLimiter] now turns an attempt down before this runs, so the cost
   * lands on the guesser rather than on the machine.
   *
   * The stored string carries the number, so rows written at the old one still verify and are
   * rewritten at this one the next time their owner signs in.
   */
  const val ITERATIONS = 600_000

  private val random = SecureRandom()

  /** The row to store for a credential that arrived from the client, salted and stretched. */
  fun hash(clientHash: String): String {
    val salt = ByteArray(SALT_BYTES).also(random::nextBytes)
    val derived = derive(clientHash, salt, ITERATIONS)
    val encoder = Base64.getEncoder().withoutPadding()
    return "$PREFIX\$$ITERATIONS\$${encoder.encodeToString(salt)}\$${encoder.encodeToString(derived)}"
  }

  /**
   * Whether [clientHash] is the credential [stored] was written from.
   *
   * A row written before this class existed is a bare SHA-1 and is still accepted, so an account
   * nobody has touched since is not locked out. [isLegacy] says which, and the caller rewrites the
   * row once the answer is yes.
   */
  fun verify(stored: String, clientHash: String): Boolean {
    if (isLegacy(stored)) return samePassword(stored, clientHash)
    val parts = stored.split('$')
    if (parts.size != 4 || parts[0] != PREFIX) return false
    val iterations = parts[1].toIntOrNull() ?: return false
    if (iterations <= 0) return false
    val decoder = Base64.getDecoder()
    val salt = runCatching { decoder.decode(parts[2]) }.getOrNull() ?: return false
    val expected = runCatching { decoder.decode(parts[3]) }.getOrNull() ?: return false
    return MessageDigest.isEqual(expected, derive(clientHash, salt, iterations))
  }

  /**
   * Whether this row should be written again the next time its owner proves they own it: either it
   * is one of the old unsalted values, or it was written at a work factor lower than the one in use
   * now. Without the second half, raising [ITERATIONS] would only ever apply to accounts created
   * after the change.
   */
  fun needsRehash(stored: String): Boolean {
    if (isLegacy(stored)) return true
    val parts = stored.split('$')
    if (parts.size != 4 || parts[0] != PREFIX) return true
    return (parts[1].toIntOrNull() ?: 0) < ITERATIONS
  }

  /**
   * Whether this row is one of the old unsalted SHA-1 hex values, which is the shape and nothing
   * else: forty characters of hex. A new row always carries its algorithm in front.
   */
  fun isLegacy(stored: String): Boolean =
      stored.length == 40 && stored.all { it.isDigit() || it in 'a'..'f' || it in 'A'..'F' }

  private fun derive(clientHash: String, salt: ByteArray, iterations: Int): ByteArray =
      SecretKeyFactory.getInstance(ALGORITHM)
          .generateSecret(PBEKeySpec(clientHash.toCharArray(), salt, iterations, KEY_BITS))
          .encoded
}
