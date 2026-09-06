package de.fiereu.network.handshake

/*
 * What a ServerHello's ECDSA signature actually covers.
 *
 * The signature used to cover the ephemeral point alone, which left the two other things a
 * ServerHello decides unauthenticated: the checksum size, and which ClientHello this answer belongs
 * to. Neither gap is reachable by anyone holding the root private key, but neither needs to be:
 * the handshake frames are plaintext and carry no tag of their own, so anything on the path could
 * rewrite the size byte in flight or hand a client a ServerHello recorded from somebody else's
 * session, and the signature would still check out.
 *
 * So the signature covers all three, at fixed widths so the concatenation cannot be re-split:
 *
 *   [0, 65)   the uncompressed ephemeral point, as it appears on the wire
 *   [65, 66)  the checksum size byte, as it appears on the wire
 *   [66, 74)  the timestamp the client put in its ClientHello, BIG-endian
 *
 * The timestamp is big-endian rather than the little-endian the ClientHello sends it in: it is not
 * a wire field here but an input to a signature, and the one other integer this protocol folds into
 * a cryptographic input — the HMAC frame checksum's round counter — is big-endian too.
 */
internal object HandshakeSignature {

  /**
   * The shortest keyed checksum a session may negotiate. Below this the frame tag is either absent
   * (0) or the keyless CRC-16 (2), so a stream carries no proof of who wrote it; both exist as
   * checksum profiles, and neither is something a client should accept for a real session.
   */
  const val MIN_CHECKSUM_SIZE = 4

  /** The bytes the root key signs, and the bytes a client verifies against. */
  fun payload(ephemeralPoint: ByteArray, checksumSize: Int, helloTimestamp: Long): ByteArray {
    val out = ByteArray(ephemeralPoint.size + 1 + Long.SIZE_BYTES)
    ephemeralPoint.copyInto(out)
    out[ephemeralPoint.size] = checksumSize.toByte()
    var offset = ephemeralPoint.size + 1
    for (shift in (Long.SIZE_BITS - Byte.SIZE_BITS) downTo 0 step Byte.SIZE_BITS) {
      out[offset++] = ((helloTimestamp ushr shift) and 0xFF).toByte()
    }
    return out
  }
}
