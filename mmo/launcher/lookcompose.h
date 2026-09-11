/*
 * lookcompose.h -- the four player looks this engine does not ship, filled
 * on the player's own machine out of their HeartGold, Black and Platinum.
 *
 * The dev pipeline is `tools/portlooks.py`; this is the same tool in C, the
 * way followcompose.c is portfollow.py and speciescompose.c the species
 * fill, and for the same reason: the pixels are the cartridges' and cannot
 * ship, so without this every install but one draws Lucas and Dawn for
 * everybody. tests/import_test.sh holds the two byte for byte.
 *
 * SDL-free, stdio and malloc only, so the test suite can drive it.
 */
#ifndef MMO_LOOKCOMPOSE_H
#define MMO_LOOKCOMPOSE_H

#include <stddef.h>

#include "launch_plan.h"

/*
 * Fill the `looks` package from the three images. `mmodel_first`,
 * `class_first` and `back_first` are where this package's appended members
 * start in the three archives it grows -- allocated by the caller from what
 * else will be loaded beside it, because pc_modfs claims by absolute index
 * and refuses both a collision and a hole; each is floored to the built
 * image's own count. `others` is "DIR:pkg,pkg" or NULL: the packages whose
 * class-name bank this one grows further, else the cartridge's own.
 * Returns 0, or -1 with a reason in err.
 */
int mmo_lookcompose(const char *hg_rom, const char *bw_rom, const char *pt_rom,
                    const char *pkg, int mmodel_first, int class_first,
                    int back_first, const char *others,
                    char *err, size_t errcap);

/*
 * The Play-time half: the package exists under the install's mods folder
 * with this build's stamp at the bases the other packages leave, or is
 * filled right here. A missing cartridge row is a refusal that says so and
 * nothing else: the game starts and every look draws as the gender's own
 * Platinum trainer, which is what the wire promised anyway.
 *
 * 1 when the package is there to be loaded, 0 when it is not and the reason
 * is the player's to fix, -1 on a real failure.
 */
int mmo_lookcompose_ensure(const mmo_launch_settings *s, const char *port_exe,
                           void (*note)(void *ud, const char *line),
                           void *ud, char *err, size_t errcap);

#endif
