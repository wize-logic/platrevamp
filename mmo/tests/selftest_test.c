/* selftest_test.c — the in-binary self-test aggregator is wired and green.
 *
 * The individual vectors are already covered exhaustively by the codec, crypto,
 * checksum and p256 suites. What is unique here is the aggregator itself — the
 * function the shipped `platrevamp-client selftest` and the fused binary call to
 * prove their own primitives — and its verdict contract: 0 means every check
 * passed. This suite pins that contract so a regression in the aggregator (a
 * dropped group, an inverted verdict) fails `make test`, not just a manual run.
 * Its per-check chatter is sent to a scratch stream to keep the suite output
 * tidy; only the returned failure count is asserted. */
#include <stdio.h>

#include "selftest.h"

static int failures;

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) {                                                             \
            printf("  ok   %s\n", msg);                                         \
        } else {                                                                \
            printf("  FAIL %s\n", msg);                                         \
            failures++;                                                         \
        }                                                                       \
    } while (0)

int selftest_tests_run(void)
{
    failures = 0;
    printf("in-binary self-test aggregator:\n");

    FILE *sink = tmpfile();          /* suppress the aggregator's own ok/FAIL lines */
    int rc = platrevamp_selftest_run(sink ? sink : stderr);
    if (sink)
        fclose(sink);

    CHECK(rc == 0, "platrevamp_selftest_run reports zero failures");

    if (failures)
        printf("selftest-agg: %d check(s) FAILED\n", failures);
    else
        printf("selftest-agg: all checks passed\n");
    return failures;
}
