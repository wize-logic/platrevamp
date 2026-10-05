/*
 * xy_compose.c -- a whole battle-model package out of one X or Y cartridge.
 *
 * Species by species: the model archive's form-0 model, read (xy_scene_load)
 * and converted (xy_convert_battle) into <pkg>/battle3d/. The package needs
 * nothing cooked -- the client reads battle3d/ straight from it -- so its
 * scaffold is a mod.toml and the digest an empty package carries. A stamp
 * beside the models says what made them, so the launcher can tell a package
 * that is current from one an older pipeline, another cartridge or other
 * budgets made.
 */

#include "xy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define xy_mkdir(p) _mkdir(p)
#else
#define xy_mkdir(p) mkdir((p), 0755)
#endif

#define ERR(...) do { snprintf(err, ec, __VA_ARGS__); goto fail; } while (0)

/* The empty package's digest: FNV-1a-64 over no files (engine/pc/modcook.py). */
#define EMPTY_DIGEST "v1 cbf29ce484222325\n"

/* The species the client draws in more than one form (their sprites are
 * pl_otherpoke's) and how many: the forms are converted beside the first, as
 * <dex>-<form>, numbered the client's way. */
static int client_forms(int dex)
{
    static const short k[][2] = {
        {201, 28},  /* Unown A-Z ! ? */
        {351, 4},   /* Castform */
        {386, 4},   /* Deoxys */
        {412, 3},   /* Burmy */
        {413, 3},   /* Wormadam */
        {421, 2},   /* Cherrim */
        {422, 2},   /* Shellos */
        {423, 2},   /* Gastrodon */
        {479, 6},   /* Rotom */
        {487, 2},   /* Giratina */
        {492, 2},   /* Shaymin */
        {493, 18},  /* Arceus */
    };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
        if (k[i][0] == dex)
            return k[i][1];
    return 1;
}

/* A client form's number in X and Y: the same everywhere but Arceus, whose
 * ??? type (form 9 here) X dropped -- Fire onwards move down one, and ???
 * takes Normal's. */
static int x_form(int dex, int form)
{
    if (dex == 493 && form >= 9)
        return form == 9 ? 0 : form - 1;
    return form;
}

static long long file_size(const char *path)
{
    FILE *f = fopen(path, "rb");
    long long n = -1;
    if (!f)
        return -1;
#ifdef _WIN32
    if (_fseeki64(f, 0, SEEK_END) == 0)
        n = _ftelli64(f);
#else
    if (fseeko(f, 0, SEEK_END) == 0)
        n = (long long)ftello(f);
#endif
    fclose(f);
    return n;
}

static void stamp_text(char *out, size_t cap, const char *game, long long size, int firstDex, int lastDex,
                       const xy_budget *b)
{
    /* the size through a double: the Windows build's msvcrt has no %lld */
    snprintf(out, cap, "xymodel %d\ngame %s\nsize %.0f\nspecies %d %d\nbudget %d %d %s %.3f\n", XY_COMPOSE_VERSION,
             game ? game : "?", (double)size, firstDex, lastDex, b->tris, b->texels, b->texfmt, b->height);
}

int xy_compose_current(const char *rom, const char *pkg, int firstDex, int lastDex, const xy_budget *b)
{
    char path[1100], want[512], have[512] = {0};
    long long size = file_size(rom);
    FILE *f;
    size_t n;
    if (size < 0)
        return 0;
    snprintf(path, sizeof path, "%s/battle3d/stamp", pkg);
    f = fopen(path, "rb");
    if (!f)
        return 0;
    n = fread(have, 1, sizeof have - 1, f);
    fclose(f);
    have[n] = 0;
    /* the game line is read back rather than opening the cartridge again */
    {
        const char *g = strstr(have, "\ngame ");
        char game[8] = "?";
        if (g)
            sscanf(g + 6, "%7s", game);
        stamp_text(want, sizeof want, game, size, firstDex, lastDex, b);
    }
    return strcmp(want, have) == 0;
}

static int write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    int ok = fputs(text, f) >= 0;
    return fclose(f) == 0 && ok ? 0 : -1;
}

int xy_compose_battle_package(const char *rom, const char *pkg, int firstDex, int lastDex, const xy_budget *b,
                              xy_note_fn note, void *ctx, char *err, size_t ec)
{
    xy_rom *r = NULL;
    xy_archive *a = NULL;
    char path[1100], line[600], e2[512];
    int made = 0, skipped = 0;
    FILE *f;

    r = xy_rom_open(rom, err, ec);
    if (!r)
        goto fail;
    if (!xy_rom_game(r))
        ERR("%s is not Pokemon X or Y", rom);
    a = xy_archive_open(r, err, ec);
    if (!a)
        goto fail;

    xy_mkdir(pkg);
    snprintf(path, sizeof path, "%s/battle3d", pkg);
    xy_mkdir(path);
    /* a stale stamp must not outlive a half-made package */
    snprintf(path, sizeof path, "%s/battle3d/stamp", pkg);
    remove(path);
    snprintf(path, sizeof path, "%s/mod.toml", pkg);
    if ((f = fopen(path, "rb")) != NULL)
        fclose(f);
    else if (write_text(path, "id = \"xymodels\"\nname = \"Pokemon X/Y battle models\"\nversion = \"1.0\"\n"))
        ERR("cannot write %s", path);
    snprintf(path, sizeof path, "%s/.cooked", pkg);
    xy_mkdir(path);
    snprintf(path, sizeof path, "%s/.cooked/digest", pkg);
    if ((f = fopen(path, "rb")) != NULL)
        fclose(f);
    else if (write_text(path, EMPTY_DIGEST))
        ERR("cannot write %s", path);

    for (int dex = firstDex; dex <= lastDex; dex++) {
        int forms = client_forms(dex), ok = 0;
        for (int form = 0; form < forms; form++) {
            int model = xy_archive_model_of(a, dex, x_form(dex, form));
            xy_scene *s;
            if (model < 0)
                continue;
            s = xy_scene_load(a, model, 0, e2, sizeof e2);
            if (!s || xy_convert_battle(s, dex, form, b, pkg, e2, sizeof e2)) {
                snprintf(line, sizeof line, "species %d form %d: %s", dex, form, e2);
                if (note)
                    note(ctx, line);
            } else if (form == 0) {
                ok = 1;
            }
            xy_scene_free(s);
        }
        if (!ok) {
            skipped++;
        } else {
            made++;
            if (note && (made % 25 == 0 || dex == lastDex)) {
                snprintf(line, sizeof line, "battle models: %d of %d species", dex - firstDex + 1, lastDex - firstDex + 1);
                note(ctx, line);
            }
        }
    }
    if (!made)
        ERR("no species could be converted from %s", rom);
    {
        char text[512];
        stamp_text(text, sizeof text, xy_rom_game(r), file_size(rom), firstDex, lastDex, b);
        snprintf(path, sizeof path, "%s/battle3d/stamp", pkg);
        if (write_text(path, text))
            ERR("cannot write %s", path);
    }
    if (note) {
        snprintf(line, sizeof line, "battle models: %d species from Pokemon %s%s", made, xy_rom_game(r),
                 skipped ? " (some skipped)" : "");
        note(ctx, line);
    }
    xy_archive_close(a);
    xy_rom_close(r);
    return 0;
fail:
    if (a)
        xy_archive_close(a);
    if (r)
        xy_rom_close(r);
    return -1;
}
