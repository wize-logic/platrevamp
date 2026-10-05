/*
 * xyport -- the battle-model package out of a Pokemon X or Y cartridge, from
 * a shell: what the launcher's battle3dcompose does at Play, for a developer.
 *
 *   xyport ROM.3ds -o PKG [--species all|N[-M][,...]] [--tris N] [--texels N] [--texfmt F]
 *   xyport --glb N.glb --species N -o PKG       (a pkmodel export, for checks)
 *
 * The package is ready for PC_MODS as written: the client reads battle3d/
 * straight from it (mmo/mods/platrevamp/src/platrevamp_battle3d.c).
 */

#include "xy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The client draws species up to the last one its battle sprites go to:
 * Platinum's 493 and the 156 a Black cartridge adds. */
#define LAST_DEX 649

static void note(void *ctx, const char *line)
{
    (void)ctx;
    printf("xyport: %s\n", line);
    fflush(stdout);
}

static int usage(void)
{
    fprintf(stderr, "usage: xyport ROM.3ds -o PKG [--species all|N[-M][,...]] [--tris N] [--texels N] [--texfmt F]\n"
                    "       xyport --glb FILE.glb --species N -o PKG\n");
    return 2;
}

int main(int argc, char **argv)
{
    const char *rom = NULL, *glb = NULL, *out = NULL, *species = "all";
    xy_budget b = {900, 32768, "pal256", 0};
    char err[512];

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "--glb") && i + 1 < argc) glb = argv[++i];
        else if (!strcmp(argv[i], "--species") && i + 1 < argc) species = argv[++i];
        else if (!strcmp(argv[i], "--tris") && i + 1 < argc) b.tris = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--texels") && i + 1 < argc) b.texels = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--texfmt") && i + 1 < argc) b.texfmt = argv[++i];
        else if (argv[i][0] != '-' && !rom) rom = argv[i];
        else return usage();
    }
    if (!out || (!rom && !glb))
        return usage();

    if (glb) {
        xy_scene *s = xy_scene_from_glb(glb, err, sizeof err);
        if (!s || xy_convert_battle(s, atoi(species), 0, &b, out, err, sizeof err)) {
            fprintf(stderr, "xyport: %s\n", err);
            return 1;
        }
        xy_scene_free(s);
        return 0;
    }

    /* a list of numbers and ranges, or all */
    if (!strcmp(species, "all")) {
        if (xy_compose_battle_package(rom, out, 1, LAST_DEX, &b, note, NULL, err, sizeof err)) {
            fprintf(stderr, "xyport: %s\n", err);
            return 1;
        }
        return 0;
    }
    char list[512];
    int failed = 0;
    snprintf(list, sizeof list, "%s", species);
    for (char *tok = strtok(list, ","); tok; tok = strtok(NULL, ",")) {
        int lo = atoi(tok), hi = lo;
        const char *dash = strchr(tok, '-');
        if (dash)
            hi = atoi(dash + 1);
        if (lo < 1 || hi < lo)
            return usage();
        if (xy_compose_battle_package(rom, out, lo, hi, &b, note, NULL, err, sizeof err)) {
            fprintf(stderr, "xyport: %s\n", err);
            failed = 1;
        }
    }
    return failed;
}
