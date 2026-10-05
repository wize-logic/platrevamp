/*
 * battle3dcompose.c -- see battle3dcompose.h.
 */

#include "battle3dcompose.h"

#include <stdio.h>
#include <string.h>

#include "platform.h"
#include "../xymodel/xy.h"

/* Species 1..649: every species the client has a battle sprite for (Platinum's
 * 493 and the 156 a Black cartridge adds). The budgets are portxymodel.py's
 * (docs/XYMODELS.md). Changing any of this changes the stamp, so a package
 * made otherwise is made again. */
#define B3D_FIRST 1
#define B3D_LAST 649
static const xy_budget sBudget = {900, 32768, "pal256", 0};

int mmo_battle3dcompose_identify(const char *path, char *out, size_t cap)
{
    char err[256];
    xy_rom *r;

    if (path == NULL || path[0] == '\0') {
        snprintf(out, cap, "no X or Y chosen");
        return 0;
    }
    r = xy_rom_open(path, err, sizeof err);
    if (r == NULL) {
        snprintf(out, cap, "%s", err);
        return 0;
    }
    if (xy_rom_game(r) == NULL) {
        snprintf(out, cap, "not Pokemon X or Y");
        xy_rom_close(r);
        return 0;
    }
    snprintf(out, cap, "Pokemon %s", xy_rom_game(r));
    xy_rom_close(r);
    return 1;
}

int mmo_battle3dcompose_ensure(const mmo_launch_settings *s, const char *port_exe,
                               void (*note)(void *ud, const char *line), void *ud,
                               char *err, size_t errcap)
{
    char root[MMO_LAUNCH_PATH], pkg[MMO_LAUNCH_PATH + 32], why[256];

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    if (!s->battle3d)
        return 0;
    if (!mmo_battle3dcompose_identify(s->rom_xy, why, sizeof why)) {
        snprintf(err, errcap, "the 3D battle models are read from your own Pokemon X or Y (%s): "
                 "choose one on the settings face and they are made next time", why);
        return 0;
    }
    mmo_launch_mods_root(s, port_exe, root, sizeof root);
    snprintf(pkg, sizeof pkg, "%s%s%s", root, mmo_plat_sep(), MMO_BATTLE3D_PACKAGE);
    if (xy_compose_current(s->rom_xy, pkg, B3D_FIRST, B3D_LAST, &sBudget))
        return 1;
    if (note != NULL)
        note(ud, "making the 3D battle models from your Pokemon X/Y (once; a few minutes)");
    if (xy_compose_battle_package(s->rom_xy, pkg, B3D_FIRST, B3D_LAST, &sBudget, note, ud, err, errcap))
        return -1;
    return 1;
}
