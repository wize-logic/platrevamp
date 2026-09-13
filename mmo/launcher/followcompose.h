#ifndef MMO_FOLLOWCOMPOSE_H
#define MMO_FOLLOWCOMPOSE_H

#include <stddef.h>

#include "launch_plan.h"

/*
 * Fill the follower package from one Heart Gold or Soul Silver image.
 *
 * `rom` is the player's own cartridge and `pkg` the package directory to
 * write. `mmodel_first` and `emote_at` are where this package's appended
 * members start in the two archives it grows -- allocated by the caller from
 * whatever else will be loaded beside it, because pc_modfs claims by absolute
 * index and refuses both a collision and a gap. Either below the built image's
 * own count is floored to it. Returns 0, or -1 with a reason in err.
 */
int mmo_followcompose(const char *rom, const char *pkg,
                      int mmodel_first, int emote_at,
                      char *err, size_t errcap);

/* One archive's base over a comma-separated package list: one past the
 * highest member any of them claims, or `floor_count` when none does. `root`
 * is the folder those packages live in, and `self` is the package being
 * allocated -- its own row is skipped, since nothing allocates around itself.
 *
 * Both composed packages ask here, and WHICH ROWS ARE SKIPPED DEPENDS ON WHO
 * IS ASKING. The two fills are ordered: `followers` allocates first and does
 * not see `looks`, `looks` allocates second and counts `followers`. That is
 * what keeps them off each other's members without the two chasing each
 * other's base on every Play. */
int mmo_followcompose_base(const char *root, const char *others,
                           const char *archive, int floor_count,
                           const char *self);

/*
 * The Play-time half: the follower package exists under the install's mods
 * folder with the current tables' stamp, or is filled right here from the
 * cartridge the settings name. A missing Heart Gold row is a refusal that
 * says so and nothing else; the launcher stays standing either way, and the
 * game starts without a follower rather than not at all.
 *
 * Returns 1 when the package is there to be loaded, 0 when it is not and the
 * reason is the player's to fix (no cartridge yet), -1 on a real failure.
 */
int mmo_followcompose_ensure(const mmo_launch_settings *s,
                             const char *port_exe,
                             void (*note)(void *ud, const char *line),
                             void *ud, char *err, size_t errcap);

/* Where the package lands, for the launch plan's mods list. Writes the
 * package's directory NAME (not a path), and returns 1 when the directory is
 * actually there. */
int mmo_followcompose_pkg(const mmo_launch_settings *s, const char *port_exe,
                          char *name, size_t namecap);

#endif
