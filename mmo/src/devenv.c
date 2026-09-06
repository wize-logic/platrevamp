/* devenv.c — the two answers a build gives about itself, in a file every
 * program here can link.
 *
 * Both come from the same generated pin as the server address (endpoint.c),
 * and they used to live there with it. They cannot stay: the window and the
 * front door have doors of their own to shut -- the one-process page, the
 * screenshot the suite drives the front door with -- and neither of those
 * programs links endpoint.c, because neither has any business carrying the
 * address a session dials or the key it trusts. Linking endpoint.c into them
 * to reach a gate would put both into two more binaries for nothing.
 *
 * So the gate is the one thing all four link: the client (through
 * libplatrevamp.a, which the fused build and the app also take), the window, the
 * front door and the window's test driver. The declarations stay in
 * endpoint.h, which is where the rule for choosing between this and a plain
 * getenv is written down.
 */

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "endpoint.h"

/* Written by the Makefile into $(BUILD)/gen. Deliberately not defaulted here:
 * a build that cannot say whether it is a release should not silently pick. */
#include "endpoint_pin.h"

int platrevamp_dev_features(void)
{
#if PLATREVAMP_PIN_DEV_FEATURES
    return 1;
#else
    return 0;
#endif
}

const char *platrevamp_dev_env(const char *name)
{
    const char *v = getenv(name);

    if (platrevamp_dev_features())
        return v;

    /* Once per run, and only for a door somebody actually tried: the notice
     * must not read out the list of them to a player who set none. */
    if (v != NULL && v[0] != '\0') {
        static int said;

        if (!said) {
            said = 1;
            printf("platrevamp: %s is a development build's setting and this"
                   " build ignores it\n", name);
            fflush(stdout);
        }
    }
    return NULL;
}
