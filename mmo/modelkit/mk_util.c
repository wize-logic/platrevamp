/* mk_util.c -- buffers, files, containers (LZ, NARC, NDS ROM), PNG, zlib,
 * base64, JSON and matrix math for modelkit. Self-contained so the tool builds
 * for Linux and Windows with nothing but libc (and SDL2 for the window). */

#include "mk.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* ------------------------------------------------------------------ errors */
void mk_die(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("modelkit: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(1);
}

void mk_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("modelkit: warning: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

void *mk_alloc(size_t n)
{
    void *p = calloc(1, n ? n : 1);
    if (!p)
        mk_die("out of memory (%lu bytes)", (unsigned long)n);
    return p;
}

void *mk_grow(void *p, size_t n)
{
    p = realloc(p, n ? n : 1);
    if (!p)
        mk_die("out of memory (%lu bytes)", (unsigned long)n);
    return p;
}

char *mk_strdup(const char *s)
{
    size_t n = strlen(s);
    char *d = mk_alloc(n + 1);
    memcpy(d, s, n);
    return d;
}

/* ------------------------------------------------------------------ buffers */
void buf_need(mk_buf *b, size_t extra)
{
    if (b->n + extra <= b->cap)
        return;
    size_t c = b->cap ? b->cap : 256;
    while (c < b->n + extra)
        c *= 2;
    b->p = mk_grow(b->p, c);
    memset(b->p + b->cap, 0, c - b->cap);
    b->cap = c;
}
void buf_put(mk_buf *b, const void *d, size_t n)
{
    buf_need(b, n);
    if (n)
        memcpy(b->p + b->n, d, n);
    b->n += n;
}
void buf_u8(mk_buf *b, u8 v) { buf_put(b, &v, 1); }
void buf_u16(mk_buf *b, u16 v) { u8 t[2]; wr16(t, v); buf_put(b, t, 2); }
void buf_u32(mk_buf *b, u32 v) { u8 t[4]; wr32(t, v); buf_put(b, t, 4); }
void buf_zero(mk_buf *b, size_t n)
{
    buf_need(b, n);
    memset(b->p + b->n, 0, n);
    b->n += n;
}
void buf_align(mk_buf *b, size_t a)
{
    while (b->n % a)
        buf_u8(b, 0);
}
void buf_printf(mk_buf *b, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    buf_need(b, (size_t)n + 1);
    va_start(ap, fmt);
    vsnprintf((char *)b->p + b->n, (size_t)n + 1, fmt, ap);
    va_end(ap);
    b->n += (size_t)n;
}
void buf_free(mk_buf *b)
{
    free(b->p);
    memset(b, 0, sizeof *b);
}

u8 *mk_read_file(const char *path, size_t *len)
{
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
        return NULL;
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) {
        fclose(f);
        return NULL;
    }
    u8 *d = mk_alloc((size_t)n + 1);
    if (n && fread(d, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(d);
        return NULL;
    }
    fclose(f);
    *len = (size_t)n;
    return d;
}

void mk_write_file(const char *path, const void *d, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        mk_die("cannot write %s", path);
    if (n && fwrite(d, 1, n, f) != n)
        mk_die("short write on %s", path);
    if (fclose(f) != 0)
        mk_die("cannot close %s", path);
}

/* ------------------------------------------------------------------ LZ */
int mk_lz_looks(const u8 *d, size_t n)
{
    if (n < 4 || (d[0] != 0x10 && d[0] != 0x11))
        return 0;
    u32 size = rd32(d) >> 8;
    if (size == 0 && n >= 8)
        size = rd32(d + 4);
    /* A plausible expansion: not smaller than the input's floor, not absurd. */
    return size >= 4 && size <= 64u << 20 && size >= n / 2 && size <= n * 9 + 64;
}

u8 *mk_lz_decompress(const u8 *d, size_t n, size_t *outn)
{
    if (!mk_lz_looks(d, n))
        return NULL;
    int type = d[0];
    size_t size = rd32(d) >> 8, i = 4;
    if (size == 0) {
        size = rd32(d + 4);
        i = 8;
    }
    u8 *o = mk_alloc(size);
    size_t w = 0;
    while (w < size) {
        if (i >= n)
            goto bad;
        u8 flags = d[i++];
        for (int b = 0; b < 8 && w < size; b++, flags <<= 1) {
            if (!(flags & 0x80)) {
                if (i >= n)
                    goto bad;
                o[w++] = d[i++];
                continue;
            }
            size_t len, disp;
            if (type == 0x10) {
                if (i + 2 > n)
                    goto bad;
                len = (size_t)(d[i] >> 4) + 3;
                disp = (size_t)(((d[i] & 15) << 8) | d[i + 1]) + 1;
                i += 2;
            } else {
                if (i + 2 > n)
                    goto bad;
                int hi = d[i] >> 4;
                if (hi == 0) {
                    if (i + 3 > n)
                        goto bad;
                    len = (size_t)(((d[i] & 15) << 4) | (d[i + 1] >> 4)) + 0x11;
                    disp = (size_t)(((d[i + 1] & 15) << 8) | d[i + 2]) + 1;
                    i += 3;
                } else if (hi == 1) {
                    if (i + 4 > n)
                        goto bad;
                    len = (size_t)(((d[i] & 15) << 12) | (d[i + 1] << 4) | (d[i + 2] >> 4)) + 0x111;
                    disp = (size_t)(((d[i + 2] & 15) << 8) | d[i + 3]) + 1;
                    i += 4;
                } else {
                    len = (size_t)hi + 1;
                    disp = (size_t)(((d[i] & 15) << 8) | d[i + 1]) + 1;
                    i += 2;
                }
            }
            if (disp > w)
                goto bad;
            for (size_t k = 0; k < len && w < size; k++, w++)
                o[w] = o[w - disp];
        }
    }
    *outn = size;
    return o;
bad:
    free(o);
    return NULL;
}

u8 *mk_lz10_compress(const u8 *d, size_t n, size_t *outn)
{
    mk_buf b = {0};
    buf_u32(&b, (u32)(n << 8 | 0x10));
    size_t i = 0;
    while (i < n) {
        size_t flagpos = b.n;
        buf_u8(&b, 0);
        u8 flags = 0;
        for (int k = 0; k < 8 && i < n; k++) {
            size_t best = 0, bestd = 0;
            size_t maxd = i < 4096 ? i : 4096;
            /* disp >= 2: the BIOS/VRAM-safe decoder reads a halfword behind */
            for (size_t dd = 2; dd <= maxd; dd++) {
                size_t l = 0;
                while (l < 18 && i + l < n && d[i + l] == d[i + l - dd])
                    l++;
                if (l > best) {
                    best = l;
                    bestd = dd;
                    if (l == 18)
                        break;
                }
            }
            if (best >= 3) {
                flags |= (u8)(0x80 >> k);
                buf_u8(&b, (u8)(((best - 3) << 4) | ((bestd - 1) >> 8)));
                buf_u8(&b, (u8)((bestd - 1) & 255));
                i += best;
            } else {
                buf_u8(&b, d[i++]);
            }
        }
        b.p[flagpos] = flags;
    }
    buf_align(&b, 4);
    *outn = b.n;
    return b.p;
}

/* ------------------------------------------------------------------ NARC */
int mk_narc_parse(const u8 *d, size_t n, mk_narc *out)
{
    memset(out, 0, sizeof *out);
    if (n < 16 || memcmp(d, "NARC", 4) != 0)
        return -1;
    size_t p = rd16(d + 12);
    const u8 *fat = NULL, *fnt = NULL, *img = NULL;
    u32 fntlen = 0;
    while (p + 8 <= n) {
        u32 sz = rd32(d + p + 4);
        if (sz < 8 || p + sz > n)
            break;
        if (!memcmp(d + p, "BTAF", 4))
            fat = d + p;
        else if (!memcmp(d + p, "BTNF", 4)) {
            fnt = d + p + 8;
            fntlen = sz - 8;
        } else if (!memcmp(d + p, "GMIF", 4))
            img = d + p + 8;
        p += sz;
    }
    if (!fat || !img)
        return -1;
    int count = rd16(fat + 8);
    out->count = count;
    out->img = img;
    out->off = mk_alloc(sizeof(u32) * (size_t)(count + 1));
    out->len = mk_alloc(sizeof(u32) * (size_t)(count + 1));
    out->name = mk_alloc(sizeof(char *) * (size_t)(count + 1));
    size_t imgmax = n - (size_t)(img - d);
    for (int i = 0; i < count; i++) {
        u32 s = rd32(fat + 12 + 8 * i), e = rd32(fat + 16 + 8 * i);
        if (e < s || e > imgmax) {
            mk_narc_free(out);
            return -1;
        }
        out->off[i] = s;
        out->len[i] = e - s;
    }
    /* Names: only the flat root directory form appears in these games. */
    if (fnt && fntlen >= 8 && rd16(fnt + 6) == 1) {
        u32 so = rd32(fnt);
        int id = rd16(fnt + 4);
        size_t q = so;
        while (q < fntlen && id < count) {
            int l = fnt[q++];
            if (l == 0 || (l & 0x80))
                break;
            if (q + (size_t)l > fntlen)
                break;
            char *nm = mk_alloc((size_t)l + 1);
            memcpy(nm, fnt + q, (size_t)l);
            out->name[id++] = nm;
            q += (size_t)l;
        }
    }
    return 0;
}

void mk_narc_free(mk_narc *n)
{
    if (n->name)
        for (int i = 0; i < n->count; i++)
            free(n->name[i]);
    free(n->name);
    free(n->off);
    free(n->len);
    memset(n, 0, sizeof *n);
}

void mk_narc_build(mk_buf *out, int count, u8 *const *data, const size_t *len)
{
    size_t fatsz = 12 + 8 * (size_t)count, fntsz = 16;
    size_t imgsz = 0;
    for (int i = 0; i < count; i++)
        imgsz = (imgsz + len[i] + 3) & ~(size_t)3;
    size_t total = 16 + fatsz + fntsz + 8 + imgsz;
    buf_put(out, "NARC", 4);
    buf_u16(out, 0xFFFE);
    buf_u16(out, 0x0100);
    buf_u32(out, (u32)total);
    buf_u16(out, 16);
    buf_u16(out, 3);
    buf_put(out, "BTAF", 4);
    buf_u32(out, (u32)fatsz);
    buf_u16(out, (u16)count);
    buf_u16(out, 0);
    size_t o = 0;
    for (int i = 0; i < count; i++) {
        buf_u32(out, (u32)o);
        buf_u32(out, (u32)(o + len[i]));
        o = (o + len[i] + 3) & ~(size_t)3;
    }
    buf_put(out, "BTNF", 4);
    buf_u32(out, (u32)fntsz);
    buf_u32(out, 4);
    buf_u16(out, 0);
    buf_u16(out, 1);
    buf_put(out, "GMIF", 4);
    buf_u32(out, (u32)(8 + imgsz));
    for (int i = 0; i < count; i++) {
        buf_put(out, data[i], len[i]);
        while (out->n % 4)
            buf_u8(out, 0xFF);
    }
}

/* ------------------------------------------------------------------ ROM */
static void rom_walk(mk_rom *rom, const u8 *fnt, size_t fntlen, int dir, const char *prefix,
                     int depth)
{
    if (depth > 32 || (size_t)(dir & 0xFFF) * 8 + 8 > fntlen)
        return;
    const u8 *e = fnt + (dir & 0xFFF) * 8;
    size_t q = rd32(e);
    int id = rd16(e + 4);
    while (q < fntlen) {
        int l = fnt[q++];
        if (l == 0)
            break;
        int isdir = l & 0x80;
        l &= 0x7F;
        if (q + (size_t)l > fntlen)
            break;
        char path[1024];
        snprintf(path, sizeof path, "%s%s%.*s", prefix, *prefix ? "/" : "", l, fnt + q);
        q += (size_t)l;
        if (isdir) {
            if (q + 2 > fntlen)
                break;
            int sub = rd16(fnt + q);
            q += 2;
            rom_walk(rom, fnt, fntlen, sub, path, depth + 1);
        } else {
            if (id < rom->count && !rom->files[id].path)
                rom->files[id].path = mk_strdup(path);
            id++;
        }
    }
}

int mk_rom_open(const char *path, mk_rom *rom)
{
    memset(rom, 0, sizeof *rom);
    rom->img = mk_read_file(path, &rom->len);
    if (!rom->img || rom->len < 0x200)
        return -1;
    const u8 *h = rom->img;
    memcpy(rom->title, h, 12);
    memcpy(rom->code, h + 12, 4);
    u32 fnto = rd32(h + 0x40), fntl = rd32(h + 0x44);
    u32 fato = rd32(h + 0x48), fatl = rd32(h + 0x4C);
    if ((size_t)fnto + fntl > rom->len || (size_t)fato + fatl > rom->len)
        return -1;
    rom->count = (int)(fatl / 8);
    rom->files = mk_alloc(sizeof(mk_romfile) * (size_t)(rom->count + 1));
    for (int i = 0; i < rom->count; i++) {
        u32 s = rd32(h + fato + 8 * i), e = rd32(h + fato + 8 * i + 4);
        if (e < s || e > rom->len)
            s = e = 0;
        rom->files[i].off = s;
        rom->files[i].len = e - s;
    }
    rom_walk(rom, h + fnto, fntl, 0xF000, "", 0);
    for (int i = 0; i < rom->count; i++)
        if (!rom->files[i].path) {
            char nm[32];
            snprintf(nm, sizeof nm, "#%d", i);   /* overlays and the like */
            rom->files[i].path = mk_strdup(nm);
        }
    return 0;
}

void mk_rom_close(mk_rom *rom)
{
    for (int i = 0; i < rom->count; i++)
        free(rom->files[i].path);
    free(rom->files);
    free(rom->img);
    memset(rom, 0, sizeof *rom);
}

int mk_rom_find(const mk_rom *rom, const char *path)
{
    while (*path == '/')
        path++;
    for (int i = 0; i < rom->count; i++)
        if (!strcmp(rom->files[i].path, path))
            return i;
    return -1;
}

/* ------------------------------------------------------------------ CRC */
u32 mk_crc32(u32 crc, const u8 *d, size_t n)
{
    static u32 t[256];
    static int init;
    if (!init) {
        for (u32 i = 0; i < 256; i++) {
            u32 c = i;
            for (int k = 0; k < 8; k++)
                c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        init = 1;
    }
    crc = ~crc;
    for (size_t i = 0; i < n; i++)
        crc = t[(crc ^ d[i]) & 255] ^ (crc >> 8);
    return ~crc;
}

static u32 adler32(const u8 *d, size_t n)
{
    u32 a = 1, b = 0;
    for (size_t i = 0; i < n; i++) {
        a = (a + d[i]) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

/* ------------------------------------------------------------------ inflate */
typedef struct {
    const u8 *p;
    size_t n, i;
    u32 bits;
    int nb;
} bitin;
static int bi_get(bitin *b, int n)
{
    while (b->nb < n) {
        if (b->i >= b->n)
            return -1;
        b->bits |= (u32)b->p[b->i++] << b->nb;
        b->nb += 8;
    }
    int v = (int)(b->bits & ((1u << n) - 1));
    b->bits >>= n;
    b->nb -= n;
    return v;
}
typedef struct {
    u16 count[16];
    u16 sym[320];
} huff;
static int huff_build(huff *h, const u8 *len, int n)
{
    u16 offs[16];
    memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; i++)
        h->count[len[i]]++;
    h->count[0] = 0;
    offs[1] = 0;
    for (int i = 1; i < 15; i++)
        offs[i + 1] = (u16)(offs[i] + h->count[i]);
    for (int i = 0; i < n; i++)
        if (len[i])
            h->sym[offs[len[i]]++] = (u16)i;
    return 0;
}
static int huff_dec(bitin *b, const huff *h)
{
    int code = 0, first = 0, index = 0;
    for (int l = 1; l < 16; l++) {
        int bit = bi_get(b, 1);
        if (bit < 0)
            return -1;
        code |= bit;
        int count = h->count[l];
        if (code - count < first)
            return h->sym[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}
static const u16 lbase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                              35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const u8 lext[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                            3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const u16 dbase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
                              257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
                              8193, 12289, 16385, 24577};
static const u8 dext[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                            7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

int mk_inflate(const u8 *in, size_t n, mk_buf *out)
{
    if (n < 2 || (in[0] & 15) != 8 || ((in[0] << 8) | in[1]) % 31)
        return -1;
    bitin b = {in + 2, n - 2, 0, 0, 0};
    int last;
    do {
        last = bi_get(&b, 1);
        int type = bi_get(&b, 2);
        if (last < 0 || type < 0)
            return -1;
        if (type == 0) {
            b.bits = 0;
            b.nb = 0;
            if (b.i + 4 > b.n)
                return -1;
            int len = rd16(b.p + b.i);
            b.i += 4;
            if (b.i + (size_t)len > b.n)
                return -1;
            buf_put(out, b.p + b.i, (size_t)len);
            b.i += (size_t)len;
            continue;
        }
        huff lh, dh;
        u8 lens[320];
        if (type == 1) {
            int i = 0;
            for (; i < 144; i++) lens[i] = 8;
            for (; i < 256; i++) lens[i] = 9;
            for (; i < 280; i++) lens[i] = 7;
            for (; i < 288; i++) lens[i] = 8;
            huff_build(&lh, lens, 288);
            for (i = 0; i < 30; i++) lens[i] = 5;
            huff_build(&dh, lens, 30);
        } else if (type == 2) {
            int hlit = bi_get(&b, 5) + 257, hdist = bi_get(&b, 5) + 1, hclen = bi_get(&b, 4) + 4;
            static const u8 ord[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            u8 cl[19] = {0};
            for (int i = 0; i < hclen; i++)
                cl[ord[i]] = (u8)bi_get(&b, 3);
            huff ch;
            huff_build(&ch, cl, 19);
            int i = 0;
            while (i < hlit + hdist) {
                int s = huff_dec(&b, &ch);
                if (s < 0)
                    return -1;
                if (s < 16)
                    lens[i++] = (u8)s;
                else {
                    int rep, v = 0;
                    if (s == 16) {
                        if (!i)
                            return -1;
                        v = lens[i - 1];
                        rep = 3 + bi_get(&b, 2);
                    } else if (s == 17)
                        rep = 3 + bi_get(&b, 3);
                    else
                        rep = 11 + bi_get(&b, 7);
                    if (i + rep > hlit + hdist)
                        return -1;
                    while (rep--)
                        lens[i++] = (u8)v;
                }
            }
            huff_build(&lh, lens, hlit);
            huff_build(&dh, lens + hlit, hdist);
        } else
            return -1;
        for (;;) {
            int s = huff_dec(&b, &lh);
            if (s < 0)
                return -1;
            if (s < 256) {
                buf_u8(out, (u8)s);
                continue;
            }
            if (s == 256)
                break;
            s -= 257;
            if (s >= 29)
                return -1;
            int len = lbase[s] + bi_get(&b, lext[s]);
            int ds = huff_dec(&b, &dh);
            if (ds < 0 || ds >= 30)
                return -1;
            size_t dist = (size_t)(dbase[ds] + bi_get(&b, dext[ds]));
            if (dist > out->n)
                return -1;
            buf_need(out, (size_t)len);
            for (int k = 0; k < len; k++, out->n++)
                out->p[out->n] = out->p[out->n - dist];
        }
    } while (!last);
    return 0;
}

/* ------------------------------------------------------------------ deflate */
typedef struct {
    mk_buf *o;
    u32 bits;
    int nb;
} bitout;
static void bo_put(bitout *b, u32 v, int n)
{
    b->bits |= v << b->nb;
    b->nb += n;
    while (b->nb >= 8) {
        buf_u8(b->o, (u8)b->bits);
        b->bits >>= 8;
        b->nb -= 8;
    }
}
static void bo_huff(bitout *b, u32 code, int len)
{
    u32 r = 0;
    for (int i = 0; i < len; i++)
        r |= ((code >> i) & 1) << (len - 1 - i);
    bo_put(b, r, len);
}
static void fixed_lit(bitout *b, int s)
{
    if (s < 144)
        bo_huff(b, 0x30 + (u32)s, 8);
    else if (s < 256)
        bo_huff(b, 0x190 + (u32)(s - 144), 9);
    else if (s < 280)
        bo_huff(b, (u32)(s - 256), 7);
    else
        bo_huff(b, 0xC0 + (u32)(s - 280), 8);
}

void mk_deflate_zlib(mk_buf *out, const u8 *in, size_t n)
{
    buf_u8(out, 0x78);
    buf_u8(out, 0x01);
    bitout b = {out, 0, 0};
    bo_put(&b, 1, 1);
    bo_put(&b, 1, 2);   /* fixed Huffman */
    enum { HB = 15, HS = 1 << HB, WIN = 32768, CHAIN = 48 };
    int *head = mk_alloc(sizeof(int) * HS);
    int *prev = mk_alloc(sizeof(int) * WIN);
    for (int i = 0; i < HS; i++)
        head[i] = -1;
    size_t i = 0;
#define HASH(p) ((((u32)in[p] << 10) ^ ((u32)in[(p) + 1] << 5) ^ in[(p) + 2]) & (HS - 1))
    while (i < n) {
        int best = 0;
        size_t bestd = 0;
        if (i + 3 <= n) {
            u32 h = HASH(i);
            int c = head[h], steps = 0;
            while (c >= 0 && i - (size_t)c <= WIN - 1 && steps++ < CHAIN) {
                int l = 0;
                while (l < 258 && i + (size_t)l < n && in[c + l] == in[i + (size_t)l])
                    l++;
                if (l > best) {
                    best = l;
                    bestd = i - (size_t)c;
                }
                c = prev[c & (WIN - 1)];
            }
            prev[i & (WIN - 1)] = head[h];
            head[h] = (int)i;
        }
        if (best >= 3) {
            int s = 0;
            while (s < 28 && lbase[s + 1] <= best)
                s++;
            fixed_lit(&b, 257 + s);
            bo_put(&b, (u32)(best - lbase[s]), lext[s]);
            int ds = 0;
            while (ds < 29 && dbase[ds + 1] <= bestd)
                ds++;
            bo_huff(&b, (u32)ds, 5);
            bo_put(&b, (u32)(bestd - dbase[ds]), dext[ds]);
            for (size_t k = 1; k < (size_t)best; k++) {
                size_t p = i + k;
                if (p + 3 <= n) {
                    u32 h = HASH(p);
                    prev[p & (WIN - 1)] = head[h];
                    head[h] = (int)p;
                }
            }
            i += (size_t)best;
        } else {
            fixed_lit(&b, in[i]);
            i++;
        }
    }
#undef HASH
    fixed_lit(&b, 256);
    if (b.nb)
        bo_put(&b, 0, 8 - b.nb);
    free(head);
    free(prev);
    u32 a = adler32(in, n);
    buf_u8(out, (u8)(a >> 24));
    buf_u8(out, (u8)(a >> 16));
    buf_u8(out, (u8)(a >> 8));
    buf_u8(out, (u8)a);
}

/* ------------------------------------------------------------------ PNG */
static void png_chunk(mk_buf *o, const char *type, const u8 *d, size_t n)
{
    u8 t[4];
    t[0] = (u8)(n >> 24); t[1] = (u8)(n >> 16); t[2] = (u8)(n >> 8); t[3] = (u8)n;
    buf_put(o, t, 4);
    size_t at = o->n;
    buf_put(o, type, 4);
    buf_put(o, d, n);
    u32 c = mk_crc32(0, o->p + at, n + 4);
    t[0] = (u8)(c >> 24); t[1] = (u8)(c >> 16); t[2] = (u8)(c >> 8); t[3] = (u8)c;
    buf_put(o, t, 4);
}

void mk_png_encode(mk_buf *out, const u8 *rgba, int w, int h)
{
    static const u8 sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    buf_put(out, sig, 8);
    u8 ihdr[13];
    ihdr[0] = (u8)(w >> 24); ihdr[1] = (u8)(w >> 16); ihdr[2] = (u8)(w >> 8); ihdr[3] = (u8)w;
    ihdr[4] = (u8)(h >> 24); ihdr[5] = (u8)(h >> 16); ihdr[6] = (u8)(h >> 8); ihdr[7] = (u8)h;
    ihdr[8] = 8; ihdr[9] = 6; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    png_chunk(out, "IHDR", ihdr, 13);
    size_t stride = (size_t)w * 4;
    u8 *raw = mk_alloc((stride + 1) * (size_t)h);
    for (int y = 0; y < h; y++) {
        /* Sub filter: cheap and much smaller for flat texture art */
        u8 *r = raw + (stride + 1) * (size_t)y;
        const u8 *s = rgba + stride * (size_t)y;
        r[0] = 1;
        for (size_t x = 0; x < stride; x++)
            r[1 + x] = (u8)(s[x] - (x >= 4 ? s[x - 4] : 0));
    }
    mk_buf z = {0};
    mk_deflate_zlib(&z, raw, (stride + 1) * (size_t)h);
    png_chunk(out, "IDAT", z.p, z.n);
    png_chunk(out, "IEND", NULL, 0);
    buf_free(&z);
    free(raw);
}

int mk_png_write(const char *path, const u8 *rgba, int w, int h)
{
    mk_buf b = {0};
    mk_png_encode(&b, rgba, w, h);
    FILE *f = fopen(path, "wb");
    if (!f) {
        buf_free(&b);
        return -1;
    }
    int ok = fwrite(b.p, 1, b.n, f) == b.n;
    ok &= fclose(f) == 0;
    buf_free(&b);
    return ok ? 0 : -1;
}

static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }

int mk_png_decode(const u8 *d, size_t n, mk_image *img)
{
    static const u8 sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    memset(img, 0, sizeof *img);
    if (n < 8 || memcmp(d, sig, 8))
        return -1;
    size_t p = 8;
    int w = 0, h = 0, depth = 0, ct = 0, interlace = 0;
    u8 pal[256][4];
    int npal = 0;
    for (int i = 0; i < 256; i++)
        pal[i][0] = pal[i][1] = pal[i][2] = 0, pal[i][3] = 255;
    int trns = -1;    /* gray/RGB transparent key, packed */
    u16 trnsrgb[3] = {0};
    mk_buf z = {0};
    while (p + 12 <= n) {
        u32 len = be32(d + p);
        const u8 *t = d + p + 4, *c = d + p + 8;
        if (p + 12 + len > n)
            break;
        if (!memcmp(t, "IHDR", 4) && len >= 13) {
            w = (int)be32(c);
            h = (int)be32(c + 4);
            depth = c[8];
            ct = c[9];
            interlace = c[12];
        } else if (!memcmp(t, "PLTE", 4)) {
            npal = (int)(len / 3);
            for (int i = 0; i < npal && i < 256; i++)
                pal[i][0] = c[3 * i], pal[i][1] = c[3 * i + 1], pal[i][2] = c[3 * i + 2];
        } else if (!memcmp(t, "tRNS", 4)) {
            if (ct == 3)
                for (u32 i = 0; i < len && i < 256; i++)
                    pal[i][3] = c[i];
            else if (ct == 0 && len >= 2) {
                trns = 1;
                trnsrgb[0] = trnsrgb[1] = trnsrgb[2] = (u16)(c[0] << 8 | c[1]);
            } else if (ct == 2 && len >= 6) {
                trns = 1;
                for (int k = 0; k < 3; k++)
                    trnsrgb[k] = (u16)(c[2 * k] << 8 | c[2 * k + 1]);
            }
        } else if (!memcmp(t, "IDAT", 4))
            buf_put(&z, c, len);
        else if (!memcmp(t, "IEND", 4))
            break;
        p += 12 + len;
    }
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384 || interlace) {
        buf_free(&z);
        return -1;
    }
    int chans = ct == 0 ? 1 : ct == 2 ? 3 : ct == 3 ? 1 : ct == 4 ? 2 : ct == 6 ? 4 : 0;
    if (!chans || (depth != 8 && depth != 16 && !(depth < 8 && (ct == 0 || ct == 3)))) {
        buf_free(&z);
        return -1;
    }
    int bpp_bits = chans * depth;
    size_t stride = ((size_t)w * (size_t)bpp_bits + 7) / 8;
    int bpp = (bpp_bits + 7) / 8;
    mk_buf raw = {0};
    if (mk_inflate(z.p, z.n, &raw) || raw.n < (stride + 1) * (size_t)h) {
        buf_free(&z);
        buf_free(&raw);
        return -1;
    }
    buf_free(&z);
    u8 *cur = mk_alloc(stride), *prv = mk_alloc(stride);
    img->w = w;
    img->h = h;
    img->px = mk_alloc((size_t)w * (size_t)h * 4);
    for (int y = 0; y < h; y++) {
        const u8 *r = raw.p + (stride + 1) * (size_t)y;
        int f = r[0];
        for (size_t x = 0; x < stride; x++) {
            int a = x >= (size_t)bpp ? cur[x - (size_t)bpp] : 0, b = prv[x],
                c = x >= (size_t)bpp ? prv[x - (size_t)bpp] : 0, v = r[1 + x];
            switch (f) {
            case 1: v += a; break;
            case 2: v += b; break;
            case 3: v += (a + b) / 2; break;
            case 4: {
                int pp = a + b - c, pa = abs(pp - a), pb = abs(pp - b), pc = abs(pp - c);
                v += pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
                break;
            }
            }
            cur[x] = (u8)v;
        }
        for (int x = 0; x < w; x++) {
            u8 *o = img->px + ((size_t)y * (size_t)w + (size_t)x) * 4;
            int s[4];
            if (depth < 8) {
                int per = 8 / depth, sh = 8 - depth * (x % per + 1);
                int v = (cur[x / per] >> sh) & ((1 << depth) - 1);
                if (ct == 3) {
                    memcpy(o, pal[v], 4);
                } else {
                    int g = v * 255 / ((1 << depth) - 1);
                    o[0] = o[1] = o[2] = (u8)g;
                    o[3] = (trns > 0 && v == trnsrgb[0]) ? 0 : 255;
                }
                continue;
            }
            for (int k = 0; k < chans; k++)
                s[k] = depth == 16 ? (cur[(size_t)(x * chans + k) * 2] << 8 | cur[(size_t)(x * chans + k) * 2 + 1])
                                   : cur[(size_t)x * (size_t)chans + (size_t)k];
            int sh = depth == 16 ? 8 : 0;
            switch (ct) {
            case 0:
                o[0] = o[1] = o[2] = (u8)(s[0] >> sh);
                o[3] = (trns > 0 && s[0] == trnsrgb[0]) ? 0 : 255;
                break;
            case 2:
                o[0] = (u8)(s[0] >> sh); o[1] = (u8)(s[1] >> sh); o[2] = (u8)(s[2] >> sh);
                o[3] = (trns > 0 && s[0] == trnsrgb[0] && s[1] == trnsrgb[1] && s[2] == trnsrgb[2]) ? 0 : 255;
                break;
            case 3:
                memcpy(o, pal[s[0] & 255], 4);
                break;
            case 4:
                o[0] = o[1] = o[2] = (u8)(s[0] >> sh);
                o[3] = (u8)(s[1] >> sh);
                break;
            case 6:
                for (int k = 0; k < 4; k++)
                    o[k] = (u8)(s[k] >> sh);
                break;
            }
        }
        u8 *t = prv; prv = cur; cur = t;
    }
    free(cur);
    free(prv);
    buf_free(&raw);
    return 0;
}

/* ------------------------------------------------------------------ base64 */
static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
void mk_base64(mk_buf *out, const u8 *d, size_t n)
{
    for (size_t i = 0; i < n; i += 3) {
        u32 v = (u32)d[i] << 16 | (i + 1 < n ? (u32)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        char c[4] = {b64[v >> 18], b64[(v >> 12) & 63], i + 1 < n ? b64[(v >> 6) & 63] : '=',
                     i + 2 < n ? b64[v & 63] : '='};
        buf_put(out, c, 4);
    }
}
int mk_unbase64(const char *s, size_t n, mk_buf *out)
{
    u32 acc = 0;
    int nb = 0;
    for (size_t i = 0; i < n; i++) {
        const char *q = strchr(b64, s[i]);
        if (s[i] == '=' || isspace((unsigned char)s[i]))
            continue;
        if (!q || !s[i])
            return -1;
        acc = acc << 6 | (u32)(q - b64);
        nb += 6;
        if (nb >= 8) {
            nb -= 8;
            buf_u8(out, (u8)(acc >> nb));
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ JSON */
typedef struct {
    const char *s;
    size_t n, i;
    char *err;
    size_t errcap;
    int failed;
} jp;
static void jfail(jp *p, const char *m)
{
    if (!p->failed && p->err)
        snprintf(p->err, p->errcap, "json: %s at byte %lu", m, (unsigned long)p->i);
    p->failed = 1;
}
static void jws(jp *p)
{
    while (p->i < p->n && isspace((unsigned char)p->s[p->i]))
        p->i++;
}
static mk_json *jnew(int t)
{
    mk_json *j = mk_alloc(sizeof *j);
    j->type = t;
    return j;
}
static void jutf8(mk_buf *b, u32 c)
{
    if (c < 0x80)
        buf_u8(b, (u8)c);
    else if (c < 0x800) {
        buf_u8(b, (u8)(0xC0 | c >> 6));
        buf_u8(b, (u8)(0x80 | (c & 63)));
    } else if (c < 0x10000) {
        buf_u8(b, (u8)(0xE0 | c >> 12));
        buf_u8(b, (u8)(0x80 | ((c >> 6) & 63)));
        buf_u8(b, (u8)(0x80 | (c & 63)));
    } else {
        buf_u8(b, (u8)(0xF0 | c >> 18));
        buf_u8(b, (u8)(0x80 | ((c >> 12) & 63)));
        buf_u8(b, (u8)(0x80 | ((c >> 6) & 63)));
        buf_u8(b, (u8)(0x80 | (c & 63)));
    }
}
static char *jstring(jp *p)
{
    mk_buf b = {0};
    p->i++;
    while (p->i < p->n && p->s[p->i] != '"') {
        char c = p->s[p->i++];
        if (c == '\\' && p->i < p->n) {
            char e = p->s[p->i++];
            switch (e) {
            case 'n': buf_u8(&b, '\n'); break;
            case 't': buf_u8(&b, '\t'); break;
            case 'r': buf_u8(&b, '\r'); break;
            case 'b': buf_u8(&b, '\b'); break;
            case 'f': buf_u8(&b, '\f'); break;
            case 'u': {
                u32 c1 = 0;
                if (p->i + 4 > p->n) { jfail(p, "bad escape"); break; }
                sscanf(p->s + p->i, "%4x", &c1);
                p->i += 4;
                if (c1 >= 0xD800 && c1 < 0xDC00 && p->i + 6 <= p->n && p->s[p->i] == '\\') {
                    u32 c2 = 0;
                    sscanf(p->s + p->i + 2, "%4x", &c2);
                    p->i += 6;
                    c1 = 0x10000 + ((c1 - 0xD800) << 10) + (c2 - 0xDC00);
                }
                jutf8(&b, c1);
                break;
            }
            default: buf_u8(&b, (u8)e);
            }
        } else
            buf_u8(&b, (u8)c);
    }
    if (p->i >= p->n)
        jfail(p, "unterminated string");
    p->i++;
    buf_u8(&b, 0);
    return (char *)b.p;
}
static mk_json *jvalue(jp *p, int depth)
{
    jws(p);
    if (p->failed || p->i >= p->n || depth > 200) {
        jfail(p, "unexpected end");
        return jnew(JS_NULL);
    }
    char c = p->s[p->i];
    if (c == '{' || c == '[') {
        int obj = c == '{';
        mk_json *j = jnew(obj ? JS_OBJ : JS_ARR);
        int cap = 0;
        p->i++;
        jws(p);
        if (p->i < p->n && p->s[p->i] == (obj ? '}' : ']')) {
            p->i++;
            return j;
        }
        while (!p->failed) {
            char *key = NULL;
            if (obj) {
                jws(p);
                if (p->i >= p->n || p->s[p->i] != '"') {
                    jfail(p, "expected key");
                    break;
                }
                key = jstring(p);
                jws(p);
                if (p->i >= p->n || p->s[p->i] != ':') {
                    free(key);
                    jfail(p, "expected ':'");
                    break;
                }
                p->i++;
            }
            mk_json *v = jvalue(p, depth + 1);
            if (j->n == cap) {
                cap = cap ? cap * 2 : 8;
                j->kids = mk_grow(j->kids, sizeof(mk_json *) * (size_t)cap);
                if (obj)
                    j->keys = mk_grow(j->keys, sizeof(char *) * (size_t)cap);
            }
            j->kids[j->n] = v;
            if (obj)
                j->keys[j->n] = key;
            j->n++;
            jws(p);
            if (p->i < p->n && p->s[p->i] == ',') {
                p->i++;
                continue;
            }
            if (p->i < p->n && p->s[p->i] == (obj ? '}' : ']')) {
                p->i++;
                break;
            }
            jfail(p, "expected ',' or close");
        }
        return j;
    }
    if (c == '"') {
        mk_json *j = jnew(JS_STR);
        j->str = jstring(p);
        return j;
    }
    if (!strncmp(p->s + p->i, "true", 4)) { p->i += 4; return jnew(JS_TRUE); }
    if (!strncmp(p->s + p->i, "false", 5)) { p->i += 5; return jnew(JS_FALSE); }
    if (!strncmp(p->s + p->i, "null", 4)) { p->i += 4; return jnew(JS_NULL); }
    char tmp[64];
    size_t k = 0;
    while (p->i < p->n && k < 63 && strchr("+-0123456789.eE", p->s[p->i]))
        tmp[k++] = p->s[p->i++];
    tmp[k] = 0;
    if (!k) {
        jfail(p, "bad value");
        return jnew(JS_NULL);
    }
    mk_json *j = jnew(JS_NUM);
    j->num = strtod(tmp, NULL);
    return j;
}
mk_json *mk_json_parse(const char *s, size_t n, char *err, size_t errcap)
{
    jp p = {s, n, 0, err, errcap, 0};
    mk_json *j = jvalue(&p, 0);
    if (p.failed) {
        mk_json_free(j);
        return NULL;
    }
    return j;
}
void mk_json_free(mk_json *j)
{
    if (!j)
        return;
    for (int i = 0; i < j->n; i++) {
        mk_json_free(j->kids[i]);
        if (j->keys)
            free(j->keys[i]);
    }
    free(j->kids);
    free(j->keys);
    free(j->str);
    free(j);
}
mk_json *js_get(const mk_json *o, const char *key)
{
    if (!o || o->type != JS_OBJ)
        return NULL;
    for (int i = 0; i < o->n; i++)
        if (!strcmp(o->keys[i], key))
            return o->kids[i];
    return NULL;
}
mk_json *js_at(const mk_json *a, int i)
{
    if (!a || a->type != JS_ARR || i < 0 || i >= a->n)
        return NULL;
    return a->kids[i];
}
double js_num(const mk_json *j, double d) { return j && j->type == JS_NUM ? j->num : d; }
int js_int(const mk_json *j, int d) { return j && j->type == JS_NUM ? (int)j->num : d; }
const char *js_str(const mk_json *j, const char *d) { return j && j->type == JS_STR ? j->str : d; }
int js_len(const mk_json *j) { return j && (j->type == JS_ARR || j->type == JS_OBJ) ? j->n : 0; }

/* ------------------------------------------------------------------ math */
#define M(a, r, c) ((a)->m[(c) * 4 + (r)])
void m4_identity(mat4 *a)
{
    memset(a, 0, sizeof *a);
    a->m[0] = a->m[5] = a->m[10] = a->m[15] = 1;
}
void m4_mul(mat4 *out, const mat4 *a, const mat4 *b)
{
    mat4 t;
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++) {
            float s = 0;
            for (int k = 0; k < 4; k++)
                s += M(a, r, k) * M(b, k, c);
            M(&t, r, c) = s;
        }
    *out = t;
}
int m4_invert(mat4 *out, const mat4 *a)
{
    const float *m = a->m;
    float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    double det = (double)m[0] * inv[0] + (double)m[1] * inv[4] + (double)m[2] * inv[8] + (double)m[3] * inv[12];
    if (fabs(det) < 1e-20) {
        m4_identity(out);
        return -1;
    }
    for (int i = 0; i < 16; i++)
        out->m[i] = (float)(inv[i] / det);
    return 0;
}
void m4_xform(const mat4 *a, const float v[3], float o[3])
{
    float r[3];
    for (int i = 0; i < 3; i++)
        r[i] = M(a, i, 0) * v[0] + M(a, i, 1) * v[1] + M(a, i, 2) * v[2] + M(a, i, 3);
    memcpy(o, r, sizeof r);
}
void m4_xform_dir(const mat4 *a, const float v[3], float o[3])
{
    float r[3];
    for (int i = 0; i < 3; i++)
        r[i] = M(a, i, 0) * v[0] + M(a, i, 1) * v[1] + M(a, i, 2) * v[2];
    memcpy(o, r, sizeof r);
}
void quat_to_m3(const float q[4], float r[9])
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    r[0] = 1 - 2 * (y * y + z * z); r[1] = 2 * (x * y + z * w);     r[2] = 2 * (x * z - y * w);
    r[3] = 2 * (x * y - z * w);     r[4] = 1 - 2 * (x * x + z * z); r[5] = 2 * (y * z + x * w);
    r[6] = 2 * (x * z + y * w);     r[7] = 2 * (y * z - x * w);     r[8] = 1 - 2 * (x * x + y * y);
}
void m3_to_quat(const float r[9], float q[4])
{
    /* r column-major: element (row i, col j) = r[j*3+i] */
#define R(i, j) r[(j) * 3 + (i)]
    float tr = R(0, 0) + R(1, 1) + R(2, 2);
    if (tr > 0) {
        float s = sqrtf(tr + 1) * 2;
        q[3] = 0.25f * s;
        q[0] = (R(2, 1) - R(1, 2)) / s;
        q[1] = (R(0, 2) - R(2, 0)) / s;
        q[2] = (R(1, 0) - R(0, 1)) / s;
    } else if (R(0, 0) > R(1, 1) && R(0, 0) > R(2, 2)) {
        float s = sqrtf(1 + R(0, 0) - R(1, 1) - R(2, 2)) * 2;
        q[3] = (R(2, 1) - R(1, 2)) / s;
        q[0] = 0.25f * s;
        q[1] = (R(0, 1) + R(1, 0)) / s;
        q[2] = (R(0, 2) + R(2, 0)) / s;
    } else if (R(1, 1) > R(2, 2)) {
        float s = sqrtf(1 + R(1, 1) - R(0, 0) - R(2, 2)) * 2;
        q[3] = (R(0, 2) - R(2, 0)) / s;
        q[0] = (R(0, 1) + R(1, 0)) / s;
        q[1] = 0.25f * s;
        q[2] = (R(1, 2) + R(2, 1)) / s;
    } else {
        float s = sqrtf(1 + R(2, 2) - R(0, 0) - R(1, 1)) * 2;
        q[3] = (R(1, 0) - R(0, 1)) / s;
        q[0] = (R(0, 2) + R(2, 0)) / s;
        q[1] = (R(1, 2) + R(2, 1)) / s;
        q[2] = 0.25f * s;
    }
#undef R
    float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (l > 0)
        for (int i = 0; i < 4; i++)
            q[i] /= l;
    else
        q[0] = q[1] = q[2] = 0, q[3] = 1;
}
void m4_from_trs(mat4 *a, const float t[3], const float q[4], const float s[3])
{
    float r[9];
    quat_to_m3(q, r);
    m4_identity(a);
    for (int c = 0; c < 3; c++)
        for (int i = 0; i < 3; i++)
            M(a, i, c) = r[c * 3 + i] * s[c];
    M(a, 0, 3) = t[0];
    M(a, 1, 3) = t[1];
    M(a, 2, 3) = t[2];
}
void m4_to_trs(const mat4 *a, float t[3], float q[4], float s[3])
{
    float r[9];
    t[0] = M(a, 0, 3);
    t[1] = M(a, 1, 3);
    t[2] = M(a, 2, 3);
    int zero[3], nz = 0;
    for (int c = 0; c < 3; c++) {
        s[c] = sqrtf(M(a, 0, c) * M(a, 0, c) + M(a, 1, c) * M(a, 1, c) + M(a, 2, c) * M(a, 2, c));
        zero[c] = s[c] < 1e-9f;
        nz += zero[c];
        for (int i = 0; i < 3; i++)
            r[c * 3 + i] = zero[c] ? 0 : M(a, i, c) / s[c];
    }
    /* a flattened axis (scale 0) keeps a proper rotation: rebuild it from
     * the other two, or pick any frame when two are gone */
    if (nz == 1) {
        int c = zero[0] ? 0 : zero[1] ? 1 : 2, u = (c + 1) % 3, v = (c + 2) % 3;
        r[c * 3 + 0] = r[u * 3 + 1] * r[v * 3 + 2] - r[u * 3 + 2] * r[v * 3 + 1];
        r[c * 3 + 1] = r[u * 3 + 2] * r[v * 3 + 0] - r[u * 3 + 0] * r[v * 3 + 2];
        r[c * 3 + 2] = r[u * 3 + 0] * r[v * 3 + 1] - r[u * 3 + 1] * r[v * 3 + 0];
    } else if (nz >= 2) {
        for (int i = 0; i < 9; i++)
            r[i] = (i % 4 == 0);
        if (nz == 2) {
            int c = !zero[0] ? 0 : !zero[1] ? 1 : 2;
            for (int i = 0; i < 3; i++)
                r[c * 3 + i] = M(a, i, c) / s[c];
            /* complete an orthonormal frame around column c */
            float *x = &r[c * 3], h[3] = {fabsf(x[0]) < 0.9f ? 1.0f : 0.0f, fabsf(x[0]) < 0.9f ? 0.0f : 1.0f, 0};
            int u = (c + 1) % 3, v = (c + 2) % 3;
            float *y = &r[u * 3], *z = &r[v * 3];
            z[0] = x[1] * h[2] - x[2] * h[1];
            z[1] = x[2] * h[0] - x[0] * h[2];
            z[2] = x[0] * h[1] - x[1] * h[0];
            float l = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
            for (int i = 0; i < 3; i++)
                z[i] /= l;
            y[0] = z[1] * x[2] - z[2] * x[1];
            y[1] = z[2] * x[0] - z[0] * x[2];
            y[2] = z[0] * x[1] - z[1] * x[0];
        }
    }
    /* a reflection goes into the scale so the rotation stays proper */
    float det = r[0] * (r[4] * r[8] - r[7] * r[5]) - r[3] * (r[1] * r[8] - r[7] * r[2]) +
                r[6] * (r[1] * r[5] - r[4] * r[2]);
    if (det < 0) {
        s[0] = -s[0];
        for (int i = 0; i < 3; i++)
            r[i] = -r[i];
    }
    m3_to_quat(r, q);
}
void m4_perspective(mat4 *a, float fovy, float aspect, float zn, float zf)
{
    float f = 1.0f / tanf(fovy / 2);
    memset(a, 0, sizeof *a);
    M(a, 0, 0) = f / aspect;
    M(a, 1, 1) = f;
    M(a, 2, 2) = (zf + zn) / (zn - zf);
    M(a, 2, 3) = 2 * zf * zn / (zn - zf);
    M(a, 3, 2) = -1;
}
void m4_lookat(mat4 *a, const float e[3], const float c[3], const float up[3])
{
    float f[3] = {c[0] - e[0], c[1] - e[1], c[2] - e[2]};
    float l = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (int i = 0; i < 3; i++)
        f[i] /= l;
    float s[3] = {f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0]};
    l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    for (int i = 0; i < 3; i++)
        s[i] /= l;
    float u[3] = {s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0]};
    m4_identity(a);
    for (int i = 0; i < 3; i++) {
        M(a, 0, i) = s[i];
        M(a, 1, i) = u[i];
        M(a, 2, i) = -f[i];
    }
    M(a, 0, 3) = -(s[0] * e[0] + s[1] * e[1] + s[2] * e[2]);
    M(a, 1, 3) = -(u[0] * e[0] + u[1] * e[1] + u[2] * e[2]);
    M(a, 2, 3) = f[0] * e[0] + f[1] * e[1] + f[2] * e[2];
}
#undef M
