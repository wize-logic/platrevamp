/*
 * mmo_mbedtls_config.h -- the mbedTLS build the update fetch links.
 *
 * A TLS client and nothing else: no server, no DTLS, no session tickets, no
 * renegotiation, no file I/O, no threading, one AEAD family. Everything the
 * library would otherwise reach into the host for is redirected here, so the
 * same objects behave the same on the three toolchains:
 *
 *   * time() is not libc's in the fused binary (platform.h, mmo_plat_seconds),
 *     so the clock that dates a certificate is mmo_tls_time, over the platform
 *     layer's wall clock, and the calendar conversion is our own
 *     (MBEDTLS_PLATFORM_GMTIME_R_ALT, tls.c) rather than gmtime_s / gmtime_r,
 *     which the two C runtimes spell differently.
 *   * The random source is mmo_plat_random, through MBEDTLS_ENTROPY_HARDWARE_ALT,
 *     so no bcrypt.dll import lands on the Windows launcher and no /dev/urandom
 *     handling is duplicated.
 *   * An IP address in a certificate is parsed by the library's own code on
 *     every host (MBEDTLS_TEST_SW_INET_PTON, the one switch x509_crt.c offers
 *     for it). The alternative on Windows is ws2_32's inet_pton: an import of
 *     that DLL, which sockets.c alone is allowed to name and reaches by hand,
 *     and a function XP does not have at all.
 *
 * Selected by -DMBEDTLS_CONFIG_FILE='"mmo_mbedtls_config.h"' (mmo/Makefile,
 * MBEDTLS_CFLAGS); the library's own mbedtls_config.h is never read. See
 * mmo/docs/FEED.md for what the transport is for.
 */

#ifndef PLATREVAMP_MBEDTLS_CONFIG_H
#define PLATREVAMP_MBEDTLS_CONFIG_H

#include <time.h>

/* The clock that dates certificates (tls.c). Declared here because every
 * library translation unit sees this file before platform_time.h. */
time_t mmo_tls_time(time_t *t);

/* --------------------------------------------------------------- platform */
#define MBEDTLS_HAVE_ASM
#define MBEDTLS_HAVE_TIME
#define MBEDTLS_HAVE_TIME_DATE
#define MBEDTLS_PLATFORM_C
#define MBEDTLS_PLATFORM_TIME_MACRO mmo_tls_time
#define MBEDTLS_PLATFORM_GMTIME_R_ALT
#define MBEDTLS_NO_PLATFORM_ENTROPY
#define MBEDTLS_ENTROPY_HARDWARE_ALT
#define MBEDTLS_ERROR_C

/* ----------------------------------------------------------------- crypto */
#define MBEDTLS_AES_C
#define MBEDTLS_GCM_C
#define MBEDTLS_CIPHER_C
#define MBEDTLS_MD_C
#define MBEDTLS_SHA256_C
#define MBEDTLS_SHA384_C
#define MBEDTLS_SHA512_C
#define MBEDTLS_HKDF_C
#define MBEDTLS_BIGNUM_C
#define MBEDTLS_RSA_C
#define MBEDTLS_PKCS1_V15
#define MBEDTLS_PKCS1_V21
#define MBEDTLS_ECP_C
#define MBEDTLS_ECP_NIST_OPTIM
#define MBEDTLS_ECP_DP_SECP256R1_ENABLED
#define MBEDTLS_ECP_DP_SECP384R1_ENABLED
#define MBEDTLS_ECP_DP_CURVE25519_ENABLED
#define MBEDTLS_ECDH_C
#define MBEDTLS_ECDSA_C
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C
#define MBEDTLS_OID_C
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
#define MBEDTLS_BASE64_C
#define MBEDTLS_PEM_PARSE_C
#define MBEDTLS_CTR_DRBG_C
#define MBEDTLS_ENTROPY_C
#define MBEDTLS_PSA_CRYPTO_C

/* ------------------------------------------------------------------- X.509 */
#define MBEDTLS_X509_USE_C
#define MBEDTLS_X509_CRT_PARSE_C
#define MBEDTLS_X509_CHECK_KEY_USAGE
#define MBEDTLS_X509_CHECK_EXTENDED_KEY_USAGE
#define MBEDTLS_X509_RSASSA_PSS_SUPPORT
#define MBEDTLS_TEST_SW_INET_PTON

/* --------------------------------------------------------------------- TLS */
#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_SSL_CLI_C
#define MBEDTLS_SSL_PROTO_TLS1_2
#define MBEDTLS_SSL_PROTO_TLS1_3
#define MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_EPHEMERAL_ENABLED
#define MBEDTLS_SSL_TLS1_3_COMPATIBILITY_MODE
#define MBEDTLS_SSL_KEEP_PEER_CERTIFICATE
#define MBEDTLS_SSL_SERVER_NAME_INDICATION
#define MBEDTLS_SSL_ENCRYPT_THEN_MAC
#define MBEDTLS_SSL_EXTENDED_MASTER_SECRET
#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED

#endif /* PLATREVAMP_MBEDTLS_CONFIG_H */
