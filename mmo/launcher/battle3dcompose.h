/*
 * battle3dcompose.h -- the X/Y battle models, made on the player's machine.
 *
 * With the settings face's 3D models option on, a battler is drawn as its
 * Pokemon X/Y model instead of its sprite (mods/platrevamp/src/platrevamp_battle3d.c).
 * The models are the cartridge's and cannot ship, so they are converted at
 * Play out of the player's own decrypted X or Y image (`rom-xy`) into the
 * package MMO_BATTLE3D_PACKAGE, by the C pipeline in mmo/xymodel/ -- the apply
 * half of pokex's pkmodel and mmo/tools/portxymodel.py, the way the other
 * composers here are the apply halves of their porters (docs/XYMODELS.md).
 *
 * The first compose reads the whole model archive (a gigabyte of the image)
 * and converts every species the client has a battle sprite for; after that a
 * stamp says the package is current and Play goes straight on.
 *
 * SDL-free, stdio and malloc only.
 */
#ifndef MMO_BATTLE3DCOMPOSE_H
#define MMO_BATTLE3DCOMPOSE_H

#include <stddef.h>

#include "launch_plan.h"

/*
 * Compose MMO_BATTLE3D_PACKAGE under the mods root when the option is on and
 * it is not current. 1: the package is there and current; 0: nothing to do or
 * nothing could be done (the option is off, or no X/Y image is chosen -- a
 * sentence in `err` for the latter); -1: the compose failed, the reason in
 * `err`. `note` gets lines of progress.
 */
int mmo_battle3dcompose_ensure(const mmo_launch_settings *s, const char *port_exe,
                               void (*note)(void *ud, const char *line), void *ud,
                               char *err, size_t errcap);

/* A one-line account of an X/Y image for the settings face: "Pokemon X",
 * or why it cannot be used. 1 when it can. */
int mmo_battle3dcompose_identify(const char *path, char *out, size_t cap);

#endif
