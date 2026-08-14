/*
 * selftest.h — the in-binary known-answer suite.
 *
 * The netcode's codec and crypto primitives are pinned to published vectors in
 * the test harness (tests/), but that harness is a separate binary. This runs a
 * focused subset — one known-answer check per wire primitive — from inside the
 * shipped binary itself, so the deployable client (the CLI and the fused
 * engine+client) can prove the crypto and framing it actually links, on demand
 * and without a server. It is the fast inner gate: deterministic, offline, and
 * its exit status is the verdict.
 */
#ifndef MMO_SELFTEST_H
#define MMO_SELFTEST_H

#include <stdio.h>

/*
 * Runs every vector, printing one line per check and a per-group summary to
 * `out`. Returns the number of checks that failed — 0 when the binary's own
 * frame/CRC/HMAC/AES-CTR/ECDH agree with the standards. A caller is expected to
 * turn a non-zero result into a non-zero exit status.
 */
int platrevamp_selftest_run(FILE *out);

#endif /* MMO_SELFTEST_H */
