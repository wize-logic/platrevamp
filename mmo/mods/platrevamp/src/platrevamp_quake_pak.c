/*
 * platrevamp_quake_pak.c -- the tester's own Quake data, read out of its pack.
 *
 * The Quake source is GPL; its data is not, and none of it is in this tree or
 * in any build. Like every Quake source port, the joke mode reads the id1
 * pack of an install the person running it already has: the 1996 shareware
 * or registered pak0/pak1, or the 2021 re-release's single pak0 (which carries
 * the classic .mdl, .spr, .wav and gfx.wad beside its new formats).
 *
 * Where it looks, first hit wins, every path read through platrevamp_dev_env so
 * a release cannot be pointed at anything:
 *
 *   PLATREVAMP_QUAKE_PAK    one pack file
 *   PLATREVAMP_QUAKE_DIR    a Quake install (the folder holding id1/)
 *   <home>/Quake, <home>/Documents/Quake   (mmo_plat_home: $HOME, or
 *                        the Windows profile)
 *   ./id1, ./Quake/id1
 *
 * Every id1/pakN.pak found in that install is searched, later packs first,
 * the order Quake's own COM_AddGameDirectory gives them.
 *
 * origin: port | id Software Quake (GPLv2 or later), WinQuake/common.c
 * (COM_LoadPackFile, COM_FindFile). See mmo/docs/ORIGINS.md.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../include/endpoint.h"
#include "platrevamp_quake_pak.h"

#define MAX_PACKS 4

typedef struct {
    char name[56];
    uint32_t ofs, len;
} PakEntry;

typedef struct {
    char path[512];
    PakEntry *entries;
    uint32_t count;
} Pak;

static Pak s_packs[MAX_PACKS];
static char s_installDir[512];   /* the folder holding id1/, once known */

static void find_packs(void);
static int s_packCount;
static int s_tried;

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int open_pack(const char *path)
{
    FILE *f;
    uint8_t hdr[12], *dir;
    uint32_t dirofs, dirlen, count, i;
    Pak *p;

    if (s_packCount >= MAX_PACKS)
        return 0;
    f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "PACK", 4) != 0) {
        fclose(f);
        return 0;
    }
    dirofs = le32(hdr + 4);
    dirlen = le32(hdr + 8);
    count = dirlen / 64;
    if (count == 0 || count > 65536) {
        fclose(f);
        return 0;
    }
    dir = malloc(dirlen);
    p = &s_packs[s_packCount];
    p->entries = malloc(count * sizeof(PakEntry));
    if (dir == NULL || p->entries == NULL || fseek(f, (long)dirofs, SEEK_SET) != 0
        || fread(dir, 1, dirlen, f) != dirlen) {
        free(dir);
        free(p->entries);
        p->entries = NULL;
        fclose(f);
        return 0;
    }
    fclose(f);
    for (i = 0; i < count; i++) {
        memcpy(p->entries[i].name, dir + i * 64, 56);
        p->entries[i].name[55] = '\0';
        p->entries[i].ofs = le32(dir + i * 64 + 56);
        p->entries[i].len = le32(dir + i * 64 + 60);
    }
    free(dir);
    p->count = count;
    snprintf(p->path, sizeof p->path, "%s", path);
    s_packCount++;
    printf("platrevamp: quake: pack %s (%u files)\n", path, count);
    return 1;
}

/* Every pakN.pak of an install's id1, newest first. */
static int open_install(const char *dir)
{
    char path[512];
    int n, found = 0;

    for (n = 3; n >= 0; n--) {
        snprintf(path, sizeof path, "%s/id1/pak%d.pak", dir, n);
        found += open_pack(path);
    }
    if (found && s_installDir[0] == '\0')
        snprintf(s_installDir, sizeof s_installDir, "%s", dir);
    return found;
}

/* The install the packs came from: where id1/music/ is, for the soundtrack
 * the re-release keeps beside its pack. A lone pack named by PLATREVAMP_QUAKE_PAK
 * is taken to sit in <install>/id1/. */
const char *platrevamp_pak_install_dir(void)
{
    find_packs();
    if (s_installDir[0] == '\0' && s_packCount > 0) {
        char *slash;

        snprintf(s_installDir, sizeof s_installDir, "%s", s_packs[0].path);
        slash = strrchr(s_installDir, '/');
        if (slash == NULL)
            slash = strrchr(s_installDir, '\\');
        if (slash != NULL)
            *slash = '\0';                     /* .../id1 */
        slash = strrchr(s_installDir, '/');
        if (slash == NULL)
            slash = strrchr(s_installDir, '\\');
        if (slash != NULL)
            *slash = '\0';                     /* the install */
        else
            snprintf(s_installDir, sizeof s_installDir, ".");
    }
    return s_installDir;
}

static void find_packs(void)
{
    const char *v;

    if (s_tried)
        return;
    s_tried = 1;

    v = platrevamp_dev_env("PLATREVAMP_QUAKE_PAK");
    if (v != NULL && v[0] != '\0' && open_pack(v))
        return;
    v = platrevamp_dev_env("PLATREVAMP_QUAKE_DIR");
    if (v != NULL && v[0] != '\0' && open_install(v))
        return;
    if (!platrevamp_dev_features())
        return;
    {
        /* The home folder the client's platform layer names: $HOME, or the
         * Windows profile. */
        extern int mmo_plat_home(char *out, size_t cap);
        char home[400], dir[480];

        if (mmo_plat_home(home, sizeof home) == 0) {
            snprintf(dir, sizeof dir, "%s/Quake", home);
            if (open_install(dir))
                return;
            snprintf(dir, sizeof dir, "%s/Documents/Quake", home);
            if (open_install(dir))
                return;
        }
    }
    if (open_install("."))
        return;
    if (open_install("Quake"))
        return;
    printf("platrevamp: quake: no Quake install found (PLATREVAMP_QUAKE_DIR, ~/Quake,"
           " Documents\\Quake); flat shapes and the cartridge's sounds stand in\n");
}

int platrevamp_pak_available(void)
{
    find_packs();
    return s_packCount > 0;
}

uint8_t *platrevamp_pak_load(const char *name, uint32_t *len)
{
    int k;

    find_packs();
    for (k = 0; k < s_packCount; k++) {
        Pak *p = &s_packs[k];
        uint32_t i;

        for (i = 0; i < p->count; i++) {
            FILE *f;
            uint8_t *buf;

            if (strcmp(p->entries[i].name, name) != 0)
                continue;
            if (p->entries[i].len == 0 || p->entries[i].len > (64u << 20))
                return NULL;
            f = fopen(p->path, "rb");
            if (f == NULL)
                return NULL;
            buf = malloc(p->entries[i].len);
            if (buf == NULL || fseek(f, (long)p->entries[i].ofs, SEEK_SET) != 0
                || fread(buf, 1, p->entries[i].len, f) != p->entries[i].len) {
                free(buf);
                fclose(f);
                return NULL;
            }
            fclose(f);
            if (len != NULL)
                *len = p->entries[i].len;
            return buf;
        }
    }
    return NULL;
}
