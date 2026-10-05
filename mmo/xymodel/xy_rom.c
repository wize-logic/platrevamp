/* xy_rom.c -- the player's decrypted X or Y image: the NCCH of a CCI's first
 * partition (or a bare CXI), its RomFS located through the IVFC header, and
 * single files read in place by walking the RomFS directory metadata. The
 * layout and the checks are pokex's tools/extract_rom.py. */

#define _FILE_OFFSET_BITS 64
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "xy_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MEDIA_UNIT 0x200u
#define NONE 0xFFFFFFFFu

struct xy_rom {
    FILE *f;
    uint64_t l3;                /* RomFS level 3 (the file system) */
    uint64_t data;              /* file data, absolute */
    uint8_t *dirmeta, *filemeta;
    uint32_t ndirmeta, nfilemeta;
    uint64_t title;
};

/* The images are 2 GiB and more, so every seek takes a 64-bit offset, also
 * in -m32 builds. */
static int seek64(FILE *f, uint64_t off)
{
#ifdef _WIN32
    return _fseeki64(f, (__int64)off, SEEK_SET);
#else
    return fseeko(f, (off_t)off, SEEK_SET);
#endif
}

static uint32_t rd32(const uint8_t *b)
{
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static uint64_t rd64(const uint8_t *b)
{
    return (uint64_t)rd32(b) | (uint64_t)rd32(b + 4) << 32;
}

int xy_rom_pread(xy_rom *r, uint64_t off, void *buf, size_t n)
{
    if (seek64(r->f, off) != 0)
        return -1;
    return fread(buf, 1, n, r->f) == n ? 0 : -1;
}

static uint8_t *read_alloc(xy_rom *r, uint64_t off, uint32_t n)
{
    uint8_t *b = malloc(n ? n : 1);
    if (b && xy_rom_pread(r, off, b, n) != 0) {
        free(b);
        b = NULL;
    }
    return b;
}

xy_rom *xy_rom_open(const char *path, char *err, size_t ec)
{
    uint8_t hdr[0x200], ivfc[0x60], l3h[0x28];
    uint64_t ncch = 0, romfs;
    uint32_t master, blog;
    xy_rom *r = calloc(1, sizeof *r);

    if (!r) {
        snprintf(err, ec, "out of memory");
        return NULL;
    }
    r->f = fopen(path, "rb");
    if (!r->f) {
        snprintf(err, ec, "%s: cannot open", path);
        free(r);
        return NULL;
    }
    if (xy_rom_pread(r, 0, hdr, sizeof hdr) != 0) {
        snprintf(err, ec, "%s: too short for a 3DS image", path);
        goto fail;
    }
    /* A CCI carries up to eight NCCH partitions; the game is partition 0.
     * A CXI is that NCCH on its own. */
    if (memcmp(hdr + 0x100, "NCSD", 4) == 0) {
        ncch = (uint64_t)rd32(hdr + 0x120) * MEDIA_UNIT;
        if (xy_rom_pread(r, ncch, hdr, sizeof hdr) != 0) {
            snprintf(err, ec, "%s: partition 0 lies past the end", path);
            goto fail;
        }
    }
    if (memcmp(hdr + 0x100, "NCCH", 4) != 0) {
        snprintf(err, ec, "%s: not a 3DS CCI (.3ds/.cci) or CXI image", path);
        goto fail;
    }
    /* Flag byte 7, bit 2: NoCrypto. Anything else needs the console's keys. */
    if (!(hdr[0x18F] & 0x4)) {
        snprintf(err, ec, "%s: the image is encrypted; decrypt it first (e.g. with GodMode9)",
                 path);
        goto fail;
    }
    r->title = rd64(hdr + 0x118);
    if (!rd32(hdr + 0x1B4)) {
        snprintf(err, ec, "%s: the image has no RomFS", path);
        goto fail;
    }
    romfs = ncch + (uint64_t)rd32(hdr + 0x1B0) * MEDIA_UNIT;

    /* The IVFC hash tree comes first; level 3, the file system itself,
     * starts at the first block boundary after the master hash. */
    if (xy_rom_pread(r, romfs, ivfc, sizeof ivfc) != 0 || memcmp(ivfc, "IVFC", 4) != 0) {
        snprintf(err, ec, "%s: RomFS has no IVFC header", path);
        goto fail;
    }
    master = rd32(ivfc + 0x08);
    blog = rd32(ivfc + 0x4C);
    if (blog > 30) {
        snprintf(err, ec, "%s: RomFS block size out of range", path);
        goto fail;
    }
    r->l3 = romfs + (((uint64_t)0x60 + master + ((uint64_t)1 << blog) - 1) &
                     ~(((uint64_t)1 << blog) - 1));
    if (xy_rom_pread(r, r->l3, l3h, sizeof l3h) != 0) {
        snprintf(err, ec, "%s: RomFS level 3 lies past the end", path);
        goto fail;
    }
    r->ndirmeta = rd32(l3h + 0x10);
    r->nfilemeta = rd32(l3h + 0x20);
    r->data = r->l3 + rd32(l3h + 0x24);
    r->dirmeta = read_alloc(r, r->l3 + rd32(l3h + 0x0C), r->ndirmeta);
    r->filemeta = read_alloc(r, r->l3 + rd32(l3h + 0x1C), r->nfilemeta);
    if (!r->dirmeta || !r->filemeta || r->ndirmeta < 0x18) {
        snprintf(err, ec, "%s: cannot read the RomFS directory", path);
        goto fail;
    }
    return r;
fail:
    xy_rom_close(r);
    return NULL;
}

void xy_rom_close(xy_rom *r)
{
    if (!r)
        return;
    if (r->f)
        fclose(r->f);
    free(r->dirmeta);
    free(r->filemeta);
    free(r);
}

const char *xy_rom_game(const xy_rom *r)
{
    if (r->title == 0x0004000000055D00ull)
        return "X";
    if (r->title == 0x0004000000055E00ull)
        return "Y";
    return NULL;
}

/* Whether the UTF-16LE name of `len` bytes at `u` spells the `n` bytes of
 * `s`. The cartridge's names are plain ASCII. */
static int name_is(const uint8_t *u, uint32_t len, const char *s, size_t n)
{
    size_t i;
    if (len != 2 * n)
        return 0;
    for (i = 0; i < n; i++)
        if (u[2 * i] != (uint8_t)s[i] || u[2 * i + 1] != 0)
            return 0;
    return 1;
}

/* Directory entries: parent, next sibling, first child, first file, hash
 * chain, name length, name. File entries: parent, next sibling, data offset
 * (u64), size (u64), hash chain, name length, name. The walk follows the
 * sibling chains, as extract_rom.py does, rather than the hash tables. */
int xy_rom_locate(xy_rom *r, const char *path, uint64_t *off, uint64_t *size)
{
    uint32_t dir = 0, e;
    const char *p = path;

    for (;;) {
        const char *slash = strchr(p, '/');
        size_t n = slash ? (size_t)(slash - p) : strlen(p);
        if (dir > r->ndirmeta - 0x18)
            return -1;
        if (slash) {
            if (n == 0) {           /* "a//b" or a leading slash */
                p = slash + 1;
                continue;
            }
            for (e = rd32(r->dirmeta + dir + 8); e != NONE; e = rd32(r->dirmeta + e + 4)) {
                uint32_t len;
                if (e > r->ndirmeta - 0x18)
                    return -1;
                len = rd32(r->dirmeta + e + 0x14);
                if (len > r->ndirmeta - 0x18 - e)
                    return -1;
                if (name_is(r->dirmeta + e + 0x18, len, p, n))
                    break;
            }
            if (e == NONE)
                return -1;
            dir = e;
            p = slash + 1;
            continue;
        }
        for (e = rd32(r->dirmeta + dir + 12); e != NONE; e = rd32(r->filemeta + e + 4)) {
            uint32_t len;
            if (r->nfilemeta < 0x20 || e > r->nfilemeta - 0x20)
                return -1;
            len = rd32(r->filemeta + e + 0x1C);
            if (len > r->nfilemeta - 0x20 - e)
                return -1;
            if (name_is(r->filemeta + e + 0x20, len, p, n)) {
                *off = r->data + rd64(r->filemeta + e + 8);
                *size = rd64(r->filemeta + e + 0x10);
                return 0;
            }
        }
        return -1;
    }
}

uint8_t *xy_rom_read(xy_rom *r, const char *path, size_t *len)
{
    uint64_t off, size;
    uint8_t *b;

    if (xy_rom_locate(r, path, &off, &size) != 0 || size > (uint64_t)(size_t)-1 - 1)
        return NULL;
    b = malloc(size ? (size_t)size : 1);
    if (!b)
        return NULL;
    if (xy_rom_pread(r, off, b, (size_t)size) != 0) {
        free(b);
        return NULL;
    }
    if (len)
        *len = (size_t)size;
    return b;
}
