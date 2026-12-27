/*
 * pc_zero_digest.c -- a zeroed guest map digests to one value on every host.
 *
 * Links tools/armrec/armrec_rt.c and pc/src/pc_state.c, unmodified, calls
 * armrec_mem_init(), and prints the digest of the guest space before anything
 * has written to it. pc/Makefile.arm's `zero-digest` target builds it for armhf
 * and checks it against this pin, which i386 and the old 3DS port agree on.
 */
#define STATE_ZERO_DIGEST 0x5EB738D8E177BE8FULL

#include <stdio.h>

#include "armrec_rt.h"
#include "pc_state.h"

int main(void)
{
    int i;
    int n;

    if (armrec_mem_init() != 0) {
        printf("pc_zero_digest: init failed: %s\n", armrec_mem_strerror());
        return 2;
    }

    n = armrec_region_count();
    for (i = 0; i < n; i++) {
        uint32_t base = 0;
        uint32_t size = 0;
        const char *name = NULL;

        if (!armrec_region_at(i, &base, &size, &name)) {
            continue;
        }
        printf("  region %2d: 0x%08X + 0x%06X  %s\n", i, base, size,
               name != NULL ? name : "?");
    }
    printf("pc_zero_digest: %016llX (%d regions)\n",
           (unsigned long long)pc_state_digest(), n);
    return 0;
}
