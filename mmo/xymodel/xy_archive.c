/* xy_archive.c -- the Pokemon model GARC (RomFS a/0/0/7), LZ11 and the Game
 * Freak pack containers, as pokex's tools/garc.py, tools/banner.py and
 * tools/pkmodel/{archive,container}.py read them.
 *
 * The GARC is a gigabyte, so only its tables are read at open; an entry's
 * bytes are fetched from the image when asked for. */

#include "xy_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILES_PER_MODEL 8
#define FIRST_MODEL_ENTRY 4

struct xy_archive {
    xy_rom *rom;
    uint64_t off, size;         /* the GARC in the image */
    uint64_t base;              /* FIMB file data, relative to the GARC */
    int count;                  /* entries */
    uint32_t *start, *length;   /* each entry's first sub-file; length 0: none */
    uint8_t *has;               /* the entry has a sub-file at all */
    int nmodels;
    xy_model_info *info;
};

static uint32_t rd32(const uint8_t *b)
{
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static uint16_t rd16(const uint8_t *b)
{
    return (uint16_t)(b[0] | b[1] << 8);
}

/* ------------------------------------------------------------------ LZ11 */

/* A flag byte governs the next eight items, high bit first: a literal byte,
 * or a back-reference whose first nibble picks the form -- 0: 8-bit length
 * + 0x11, 1: 16-bit length + 0x111, else the nibble + 1 -- and a 12-bit
 * distance + 1. A reference is copied whole even when it overruns the
 * declared size, as the Python decoder does. */
uint8_t *xy_lz11_decompress(const uint8_t *src, size_t n, size_t *outlen)
{
    size_t size, cap, o = 0, i = 4;
    uint8_t *out;

    if (n < 4 || src[0] != 0x11)
        return NULL;
    size = (size_t)src[1] | (size_t)src[2] << 8 | (size_t)src[3] << 16;
    cap = size + 0x10110 + 1;
    out = malloc(cap);
    if (!out)
        return NULL;
    while (o < size) {
        int bit;
        uint8_t flags;
        if (i >= n)
            goto bad;
        flags = src[i++];
        for (bit = 0; bit < 8 && o < size; bit++) {
            if (flags & (0x80 >> bit)) {
                size_t length, disp, k;
                uint8_t b0;
                if (i + 1 >= n)
                    goto bad;
                b0 = src[i];
                if (b0 >> 4 == 0) {
                    if (i + 2 >= n)
                        goto bad;
                    length = (((size_t)(b0 & 0xF) << 4) | (src[i + 1] >> 4)) + 0x11;
                    disp = ((size_t)(src[i + 1] & 0xF) << 8 | src[i + 2]) + 1;
                    i += 3;
                } else if (b0 >> 4 == 1) {
                    if (i + 3 >= n)
                        goto bad;
                    length = (((size_t)(b0 & 0xF) << 12) | ((size_t)src[i + 1] << 4) |
                              (src[i + 2] >> 4)) + 0x111;
                    disp = ((size_t)(src[i + 2] & 0xF) << 8 | src[i + 3]) + 1;
                    i += 4;
                } else {
                    length = (size_t)(b0 >> 4) + 1;
                    disp = ((size_t)(b0 & 0xF) << 8 | src[i + 1]) + 1;
                    i += 2;
                }
                if (disp > o)
                    goto bad;
                for (k = 0; k < length; k++, o++)
                    out[o] = out[o - disp];
            } else {
                if (i >= n)
                    goto bad;
                out[o++] = src[i++];
            }
        }
    }
    *outlen = o;
    return out;
bad:
    free(out);
    return NULL;
}

/* ------------------------------------------------------------------ packs */

int xy_is_pack(const uint8_t *p, size_t n)
{
    size_t c, i, table;
    uint32_t prev = 0;

    if (n < 8 || p[0] < 'A' || p[0] > 'Z' || p[1] < 'A' || p[1] > 'Z')
        return 0;
    c = rd16(p + 2);
    table = 4 + 4 * (c + 1);
    if (n < table)
        return 0;
    for (i = 0; i <= c; i++) {
        uint32_t o = rd32(p + 4 + 4 * i);
        if (i && o < prev)
            return 0;
        prev = o;
    }
    return prev <= n && rd32(p + 4) >= table;
}

/* Two letters, a u16 count, count + 1 offsets (the last is the end); file i
 * runs from offset i to offset i + 1. */
int xy_pack_parse(const uint8_t *p, size_t n, xy_pack *out)
{
    int i;

    memset(out, 0, sizeof *out);
    if (!xy_is_pack(p, n))
        return -1;
    out->magic[0] = (char)p[0];
    out->magic[1] = (char)p[1];
    out->count = rd16(p + 2);
    out->files = calloc(out->count ? (size_t)out->count : 1, sizeof *out->files);
    if (!out->files)
        return -1;
    for (i = 0; i < out->count; i++) {
        uint32_t a = rd32(p + 4 + 4 * i), b = rd32(p + 8 + 4 * i);
        out->files[i].p = p + a;
        out->files[i].n = b - a;
    }
    out->trailing.p = p + rd32(p + 4 + 4 * out->count);
    out->trailing.n = n - (size_t)(out->trailing.p - p);
    return 0;
}

void xy_pack_free(xy_pack *pk)
{
    free(pk->files);
    memset(pk, 0, sizeof *pk);
}

/* ---------------------------------------------------------------- archive */

/* GARC v4: "CRAG" header (0x1C bytes: magic, header size, BOM, version,
 * chunk count, data offset, total size, largest file), FATO "OTAF" (a u16
 * count and each entry's offset into FATB's records), FATB "BTAF" (per
 * entry a mask of present sub-files, then start/end/length of each), then
 * FIMB "BMIF" whose data starts at the header's data offset. pkmodel reads
 * the first present sub-file of every entry. */
static int garc_tables(xy_archive *a, char *err, size_t ec)
{
    uint8_t h[0x1C], fh[12];
    uint8_t *fato = NULL, *fatb = NULL;
    uint32_t hsize, fato_size, fatb_size;
    int i, ok = -1;

    if (a->size < sizeof h || xy_rom_pread(a->rom, a->off, h, sizeof h) != 0)
        goto bad;
    if (memcmp(h, "CRAG", 4) != 0 || rd16(h + 10) != 0x0400) {
        snprintf(err, ec, "a/0/0/7: not a GARC v4");
        return -1;
    }
    hsize = rd32(h + 4);
    a->base = rd32(h + 0x10);
    if ((uint64_t)hsize + 12 > a->size || xy_rom_pread(a->rom, a->off + hsize, fh, 12) != 0 ||
        memcmp(fh, "OTAF", 4) != 0)
        goto bad;
    fato_size = rd32(fh + 4);
    a->count = rd16(fh + 8);
    if (fato_size < 12 + 4 * (uint32_t)a->count || (uint64_t)hsize + fato_size + 12 > a->size)
        goto bad;
    fato = malloc(fato_size);
    if (!fato || xy_rom_pread(a->rom, a->off + hsize, fato, fato_size) != 0)
        goto bad;
    if (xy_rom_pread(a->rom, a->off + hsize + fato_size, fh, 12) != 0 ||
        memcmp(fh, "BTAF", 4) != 0)
        goto bad;
    fatb_size = rd32(fh + 4);
    if (fatb_size < 12 || (uint64_t)hsize + fato_size + fatb_size > a->size)
        goto bad;
    fatb = malloc(fatb_size);
    if (!fatb || xy_rom_pread(a->rom, a->off + hsize + fato_size, fatb, fatb_size) != 0)
        goto bad;
    a->start = calloc(a->count ? (size_t)a->count : 1, sizeof *a->start);
    a->length = calloc(a->count ? (size_t)a->count : 1, sizeof *a->length);
    a->has = calloc(a->count ? (size_t)a->count : 1, 1);
    if (!a->start || !a->length || !a->has)
        goto bad;
    for (i = 0; i < a->count; i++) {
        uint32_t p = 12 + rd32(fato + 12 + 4 * i), mask;
        if (p > fatb_size - 4)
            goto bad;
        mask = rd32(fatb + p);
        if (!mask)
            continue;
        if (p + 16 > fatb_size)
            goto bad;
        a->has[i] = 1;
        a->start[i] = rd32(fatb + p + 4);
        a->length[i] = rd32(fatb + p + 12);
    }
    ok = 0;
bad:
    if (ok)
        snprintf(err, ec, "a/0/0/7: damaged GARC tables");
    free(fato);
    free(fatb);
    return ok;
}

/* An entry's raw (still compressed) bytes, clipped to the GARC the way a
 * Python slice is. */
static uint8_t *entry_raw(xy_archive *a, int i, size_t *len)
{
    uint64_t s, e;
    uint8_t *b;

    *len = 0;
    if (i < 0 || i >= a->count || !a->has[i])
        return NULL;
    s = a->base + a->start[i];
    e = s + a->length[i];
    if (e > a->size)
        e = a->size;
    if (s > e)
        s = e;
    b = malloc(e - s ? (size_t)(e - s) : 1);
    if (!b)
        return NULL;
    if (xy_rom_pread(a->rom, a->off + s, b, (size_t)(e - s)) != 0) {
        free(b);
        return NULL;
    }
    *len = (size_t)(e - s);
    return b;
}

/* archive.py's decompress: an entry starting with 0x11 is LZ11; one that
 * fails to decode is handed back as stored. */
static uint8_t *entry_data(xy_archive *a, int i, size_t *len)
{
    size_t n, dn;
    uint8_t *b = entry_raw(a, i, &n), *d;

    if (!b)
        return NULL;
    *len = n;
    if (n && b[0] == 0x11) {
        d = xy_lz11_decompress(b, n, &dn);
        if (d) {
            free(b);
            *len = dn;
            return d;
        }
    }
    return b;
}

/* Entry 0 holds one record per species from dex 1: the first model (u16),
 * the form count (u8) and flags (u8). The table ends at the first record
 * with no forms or with forms past the last model. A later species claiming
 * a model overrides an earlier one, as the Python's assignment order does. */
static int species_table(xy_archive *a, char *err, size_t ec)
{
    size_t n, i;
    uint8_t *t = entry_data(a, 0, &n);

    a->nmodels = a->count >= FIRST_MODEL_ENTRY ? (a->count - FIRST_MODEL_ENTRY) / FILES_PER_MODEL
                                                : 0;
    a->info = calloc(a->nmodels ? (size_t)a->nmodels : 1, sizeof *a->info);
    if (!t || !a->info) {
        free(t);
        snprintf(err, ec, "a/0/0/7: no species table");
        return -1;
    }
    for (i = 0; 4 * i + 4 <= n; i++) {
        int start = rd16(t + 4 * i), count = t[4 * i + 2], flags = t[4 * i + 3], f;
        if (count == 0 || start + count > a->nmodels)
            break;
        for (f = 0; f < count; f++) {
            a->info[start + f].dex = (int)i + 1;
            a->info[start + f].form = f;
            a->info[start + f].flags = flags;
        }
    }
    free(t);
    return 0;
}

xy_archive *xy_archive_open(xy_rom *r, char *err, size_t ec)
{
    xy_archive *a = calloc(1, sizeof *a);

    if (!a) {
        snprintf(err, ec, "out of memory");
        return NULL;
    }
    a->rom = r;
    if (xy_rom_locate(r, "a/0/0/7", &a->off, &a->size) != 0) {
        snprintf(err, ec, "the image has no a/0/0/7 (not Pokemon X or Y?)");
        free(a);
        return NULL;
    }
    if (garc_tables(a, err, ec) != 0 || species_table(a, err, ec) != 0) {
        xy_archive_close(a);
        return NULL;
    }
    return a;
}

void xy_archive_close(xy_archive *a)
{
    if (!a)
        return;
    free(a->start);
    free(a->length);
    free(a->has);
    free(a->info);
    free(a);
}

int xy_archive_models(const xy_archive *a)
{
    return a->nmodels;
}

const xy_model_info *xy_archive_info(const xy_archive *a, int model)
{
    return model >= 0 && model < a->nmodels ? &a->info[model] : NULL;
}

int xy_archive_entry_index(int model, int slot)
{
    return FIRST_MODEL_ENTRY + FILES_PER_MODEL * model + slot;
}

/* archive.find with a dex number: the first model, in index order, whose
 * species and form match. */
int xy_archive_model_of(const xy_archive *a, int dex, int form)
{
    int m;
    for (m = 0; m < a->nmodels; m++)
        if (a->info[m].dex == dex && a->info[m].form == form)
            return m;
    return -1;
}

uint8_t *xy_archive_entry(xy_archive *a, int model, int slot, size_t *len)
{
    size_t n = 0;
    uint8_t *b;

    if (len)
        *len = 0;
    if (model < 0 || model >= a->nmodels || slot < 0 || slot >= FILES_PER_MODEL)
        return NULL;
    b = entry_data(a, xy_archive_entry_index(model, slot), &n);
    if (b && n == 0) {
        free(b);
        return NULL;
    }
    if (len)
        *len = n;
    return b;
}
