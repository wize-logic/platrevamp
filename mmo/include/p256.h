/* p256.h — the P-256 (secp256r1) public-key operations the handshake needs.
 *
 * The PlatRevamp session handshake (see the transport notes) authenticates the
 * server and agrees a session secret over NIST P-256:
 *
 *   - the server signs its 65-byte ephemeral public point with the server ROOT
 *     key (SHA256withECDSA, DER signature); the client verifies that signature
 *     against a pinned ROOT public key before trusting the point;
 *   - both sides then run ECDH over their ephemeral P-256 keys, and the shared
 *     secret is the 32-byte big-endian X coordinate of the agreed point — the
 *     exact bytes Java's KeyAgreement("ECDH").generateSecret() returns, which
 *     the tripleHash KDF (in crypto.c's world) then stretches into keys.
 *
 * Vendored in C because the host has no 32-bit libcrypto. The field and group
 * arithmetic is deliberately plain (schoolbook multiply, shift-and-subtract
 * reduction, Jacobian point math); correctness is pinned to independent
 * reference vectors in mmo/tests/p256_test.c, not to it being fast. No entropy
 * source lives here: generating an ephemeral private scalar is the handshake's
 * job (2.6). These take a scalar as input and never invent one. */
#ifndef MMO_P256_H
#define MMO_P256_H

#include <stddef.h>

#include "mmo.h"

#define MMO_P256_SCALAR 32   /* a private scalar / X coordinate, big-endian */
#define MMO_P256_POINT  65   /* an uncompressed public point: 0x04 || X || Y */

/* Derive the public point pub = priv*G from a private scalar. `priv` is 32
 * big-endian bytes; `pub` receives the 65-byte uncompressed encoding. Returns
 * 0 on success, -1 if `priv` is not a valid scalar (zero, or >= the group
 * order). */
int mmo_p256_derive_pub(const u8 priv[MMO_P256_SCALAR],
                        u8 pub[MMO_P256_POINT]);

/* ECDH: shared = the big-endian X coordinate of priv*peer_pub. `peer_pub` is a
 * 65-byte uncompressed point. Returns 0 on success, -1 if `priv` is invalid or
 * `peer_pub` is not a valid point on the curve. */
int mmo_p256_ecdh(const u8 priv[MMO_P256_SCALAR],
                  const u8 peer_pub[MMO_P256_POINT],
                  u8 shared[MMO_P256_SCALAR]);

/* Verify a SHA256withECDSA signature (as the JDK produces) over msg[0..msglen]
 * against the pinned public key `pub` (65-byte uncompressed). `sig` is the
 * DER-encoded ECDSA signature (SEQUENCE of two INTEGERs r, s). Returns 1 if the
 * signature is valid, 0 otherwise — including any malformed input. */
int mmo_p256_ecdsa_verify(const u8 pub[MMO_P256_POINT],
                          const void *msg, size_t msglen,
                          const void *sig, size_t siglen);

#endif /* MMO_P256_H */
