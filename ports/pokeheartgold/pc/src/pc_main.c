/* Entry point of the native build.
 *
 * A placeholder for now: it maps guest memory, runs armrec's initialisers so
 * every recompiled function and data blob lands at its guest address, and
 * stops there. What belongs here next -- and lives in the pokediamond port
 * this tree's pipeline is modelled on -- is the boot sequence: registers at
 * their reset values, crt0's work done by hand, then a jump into the
 * recompiled crt0/NitroMain with a real frame loop around it.
 */

#include <stdio.h>

#include "armrec_rt.h"

/* Generated into each armrec run's armrec_init.c; not in the header because
 * the runtime compiles without a run's output. */
extern void armrec_init_all(void);
extern void armrec_bind_externs(void);

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    armrec_mem_init();
    armrec_init_all();
    armrec_bind_externs();
    fprintf(stderr,
            "pokeheartgold pc: memory mapped, %s translations registered; "
            "no boot sequence yet\n", "armrec");
    return 0;
}
