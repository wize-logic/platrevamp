/* xy_motion.c -- Game Freak's skeletal motion packs (sub-file 0 of the PB
 * and PK packs) and their sampling into per-frame bone tracks, as pokex's
 * tools/pkmodel/motion.py decodes them and model.py's motion_to_anim and
 * pack_anims turn them into clips.
 *
 * Pack: u32 count, count + 1 u32 offsets from the pack start (0: an empty
 * slot; the last is the end). Slot 0 is the motion skeleton, the rest are
 * motions.
 *
 * Skeleton: u8 bone count, u8 first bone; per bone after the first
 * ("Origin") its parent, flags and child count (u8 each); the names,
 * NUL-terminated; align 4; per bone (Origin too) a translation and a
 * rotation quaternion (7 floats), which the sampling does not use.
 *
 * Motion: u16 code count, u16 frame count; 3-bit codes, eight to a 24-bit
 * word; when the frame count passes 255 an align to 2; one key frame list
 * per code 6 or 7 (a count, then that many frame numbers, u16 when the frame
 * count passes 255 and u8 otherwise; each list implicitly starts at 0 and
 * ends at the frame count); align 4; then the values. Codes 0 and 1 are a
 * header; from the third code on every bone has nine elements --
 * translation xyz, rotation xyz (Euler, radians), scale xyz -- each one code:
 *
 *     0 constant 0     2 constant pi/2   3 constant pi   4 constant -pi/2
 *     5 constant float 6 linear keys     7 hermite keys (value, slope pairs)
 *     1 skips a whole vector (3 elements)
 *
 * Slopes are per second at 30 frames per second. */

#include "xy_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FPS 30.0
#define PI 3.14159265358979323846

typedef struct {
    int code;                   /* -1: the motion leaves the element alone */
    double value;               /* codes 0-5 */
    int nk;                     /* codes 6, 7: keys */
    int *frames;
    float *values, *slopes;
} track;

typedef struct {
    int frames;
    int nelems;                 /* elements coded: bone * 9 + element */
    track *el;
} motion;

struct xy_motion_pack {
    int nbones;
    char (*names)[XY_NAME];
    int count;                  /* slots, the skeleton's included */
    motion **motions;           /* [count]; NULL: an empty slot */
};

static const char *const battle_slots[] = {
    "ba10_waitA", "ba10_waitB", "ba10_waitC", "ba01_landA", "ba01_landB",
    "ba01_landC", "ba01_land", "ba02_megaappeal", "ba20_buturiA", "ba20_buturiB",
    "ba20_buturiC", "ba20_buturiD", "ba21_tokusyuA", "ba21_tokusyuB",
    "ba21_tokusyuC", "ba21_tokusyuD", "ba30_damageS", "ba41_down"};
static const char *const amie_slots[] = {
    "kw01_wait", "kw10_respond", "kw11_turnA", "kw11_turnB", "kw20_drowseA",
    "kw20_drowseB", "kw20_drowseC", "kw21_sleepA", "kw21_sleepB", "kw30_hate",
    "kw31_question", "kw32_happyA", "kw32_happyB", "kw32_happyC", "kw33_moveA",
    "kw33_moveB", "kw33_moveC", "kw33_moveD", "kw34_lonely", "kw35_playA",
    "kw35_playB", "kw36_mad", "kw50_eatA", "kw50_eatB", "kw50_eatC", "kw60_touch"};

static uint32_t rd32(const uint8_t *b)
{
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static uint16_t rd16(const uint8_t *b)
{
    return (uint16_t)(b[0] | b[1] << 8);
}

static float rdf(const uint8_t *b)
{
    uint32_t u = rd32(b);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

/* ----------------------------------------------------------------- decode */

static void motion_free(motion *m)
{
    int i;
    if (!m)
        return;
    for (i = 0; i < m->nelems; i++) {
        free(m->el[i].frames);
        free(m->el[i].values);
        free(m->el[i].slopes);
    }
    free(m->el);
    free(m);
}

void xy_motion_pack_free(xy_motion_pack *mp)
{
    int i;
    if (!mp)
        return;
    for (i = 0; i < mp->count; i++)
        motion_free(mp->motions ? mp->motions[i] : NULL);
    free(mp->motions);
    free(mp->names);
    free(mp);
}

/* The key frame lists, before the values they index. */
typedef struct {
    int n;
    int *f;
} keylist;

static motion *parse_motion(const uint8_t *b, size_t n, size_t p)
{
    int ncodes, frames, i, f16, nkl = 0, kl = 0, elem = 0;
    uint8_t *codes = NULL;
    keylist *lists = NULL;
    motion *m = NULL;
    uint32_t cur = 0;

    if (p + 4 > n)
        return NULL;
    ncodes = rd16(b + p);
    frames = rd16(b + p + 2);
    p += 4;
    codes = malloc(ncodes ? (size_t)ncodes : 1);
    if (!codes)
        return NULL;
    for (i = 0; i < ncodes; i++) {
        if ((i & 7) == 0) {
            if (p + 3 > n)
                goto bad;
            cur = (uint32_t)b[p] | (uint32_t)b[p + 1] << 8 | (uint32_t)b[p + 2] << 16;
            p += 3;
        }
        codes[i] = cur & 7;
        cur >>= 3;
        if (codes[i] > 5)
            nkl++;
    }
    f16 = frames > 0xFF;
    if (f16 && (p & 1))
        p++;
    lists = calloc(nkl ? (size_t)nkl : 1, sizeof *lists);
    if (!lists)
        goto bad;
    for (i = 0; i < nkl; i++) {
        int c, k;
        if (f16) {
            if (p + 2 > n)
                goto bad;
            c = rd16(b + p);
            p += 2;
            if (p + 2 * (size_t)c > n)
                goto bad;
        } else {
            if (p + 1 > n)
                goto bad;
            c = b[p++];
            if (p + (size_t)c > n)
                goto bad;
        }
        lists[i].n = c + 2;
        lists[i].f = malloc(sizeof(int) * (size_t)(c + 2));
        if (!lists[i].f)
            goto bad;
        lists[i].f[0] = 0;
        for (k = 0; k < c; k++) {
            lists[i].f[k + 1] = f16 ? rd16(b + p) : b[p];
            p += f16 ? 2 : 1;
        }
        lists[i].f[c + 1] = frames;
    }
    p = (p + 3) & ~(size_t)3;

    m = calloc(1, sizeof *m);
    if (!m)
        goto bad;
    m->frames = frames;
    /* Every code but a skip is one element, a skip three: that bounds the
     * element count before the walk. */
    for (i = 2; i < ncodes; i++)
        m->nelems += codes[i] == 1 ? 3 : 1;
    m->el = calloc(m->nelems ? (size_t)m->nelems : 1, sizeof *m->el);
    if (!m->el)
        goto bad;
    for (i = 0; i < m->nelems; i++)
        m->el[i].code = -1;
    for (i = 2; i < ncodes; i++) {
        int c = codes[i];
        track *t;
        if (c == 1) {
            elem += 3;
            continue;
        }
        t = &m->el[elem++];
        t->code = c;
        if (c == 0)
            t->value = 0.0;
        else if (c == 2)
            t->value = PI * 0.5;
        else if (c == 3)
            t->value = PI;
        else if (c == 4)
            t->value = -PI * 0.5;
        else if (c == 5) {
            if (p + 4 > n)
                goto bad;
            t->value = rdf(b + p);
            p += 4;
        } else {
            keylist *l = &lists[kl++];
            int per = c == 6 ? 1 : 2, k;
            if (kl > nkl || p + 4 * (size_t)per * (size_t)l->n > n)
                goto bad;
            t->nk = l->n;
            t->frames = l->f;
            l->f = NULL;
            t->values = malloc(sizeof(float) * (size_t)l->n);
            if (!t->values)
                goto bad;
            if (c == 7) {
                t->slopes = malloc(sizeof(float) * (size_t)l->n);
                if (!t->slopes)
                    goto bad;
            }
            for (k = 0; k < l->n; k++) {
                t->values[k] = rdf(b + p);
                if (c == 7)
                    t->slopes[k] = rdf(b + p + 4);
                p += 4 * (size_t)per;
            }
        }
    }
    for (i = 0; i < nkl; i++)
        free(lists[i].f);
    free(lists);
    free(codes);
    return m;
bad:
    if (lists)
        for (i = 0; i < nkl; i++)
            free(lists[i].f);
    free(lists);
    free(codes);
    motion_free(m);
    return NULL;
}

xy_motion_pack *xy_motion_pack_parse(const uint8_t *b, size_t n, char *err, size_t ec)
{
    xy_motion_pack *mp = calloc(1, sizeof *mp);
    size_t p;
    int i, cnt, nraw;

    if (!mp) {
        snprintf(err, ec, "out of memory");
        return NULL;
    }
    if (n < 4)
        goto bad;
    cnt = (int)rd32(b);
    if (cnt == 0) {
        /* an empty pack: just Origin, no motions */
    } else if (cnt < 0 || (size_t)cnt + 1 > (n - 4) / 4)
        goto bad;
    mp->count = cnt;
    mp->motions = calloc(cnt ? (size_t)cnt : 1, sizeof *mp->motions);
    if (!mp->motions)
        goto bad;

    /* The skeleton: only the names matter here. A count of 0 still leaves
     * the implicit Origin. */
    p = cnt ? rd32(b + 4) : 0;
    if (!cnt) {
        mp->nbones = 1;
        mp->names = calloc(1, sizeof *mp->names);
        if (!mp->names)
            goto bad;
        strcpy(mp->names[0], "Origin");
        return mp;
    }
    if (p + 2 > n)
        goto bad;
    nraw = b[p];
    mp->nbones = nraw ? nraw : 1;
    mp->names = calloc((size_t)mp->nbones, sizeof *mp->names);
    if (!mp->names)
        goto bad;
    strcpy(mp->names[0], "Origin");
    p += 2 + 3 * (size_t)(mp->nbones - 1);
    for (i = 1; i < mp->nbones; i++) {
        const uint8_t *z;
        size_t len;
        if (p > n)
            goto bad;
        z = memchr(b + p, 0, n - p);
        if (!z)
            goto bad;
        len = (size_t)(z - (b + p));
        if (len >= XY_NAME)
            len = XY_NAME - 1;
        memcpy(mp->names[i], b + p, len);
        p = (size_t)(z - b) + 1;
    }
    p = (p + 3) & ~(size_t)3;
    if (p + 28 * (size_t)nraw > n)
        goto bad;

    for (i = 1; i < cnt; i++) {
        uint32_t o = rd32(b + 4 + 4 * (size_t)i);
        if (!o)
            continue;
        mp->motions[i] = parse_motion(b, n, o);
        if (!mp->motions[i])
            goto bad;
    }
    return mp;
bad:
    snprintf(err, ec, "damaged motion pack");
    xy_motion_pack_free(mp);
    return NULL;
}

int xy_motion_pack_has(const xy_motion_pack *mp, int slot)
{
    return mp && slot > 0 && slot < mp->count && mp->motions[slot];
}

int xy_motion_pack_bones(const xy_motion_pack *mp)
{
    return mp ? mp->nbones : 0;
}

const char *xy_motion_pack_bone(const xy_motion_pack *mp, int i)
{
    return mp && i >= 0 && i < mp->nbones ? mp->names[i] : NULL;
}

/* --------------------------------------------------------------- sampling */

/* motion.py's Track.sample: the bracketing keys by bisection, then a lerp
 * or a cubic Hermite with the slopes scaled from per second to per frame. */
static double sample(const track *t, int frame)
{
    const int *f = t->frames;
    const float *v = t->values;
    int lo = 0, hi = t->nk - 1, d;
    double u, s0, s1, u2, u3;

    if (t->code <= 5)
        return t->value;
    if (frame <= f[0])
        return v[0];
    if (frame >= f[t->nk - 1])
        return v[t->nk - 1];
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (f[mid] <= frame)
            lo = mid;
        else
            hi = mid;
    }
    d = f[hi] - f[lo];
    if (d == 0)
        return v[lo];
    u = (double)(frame - f[lo]) / d;
    if (t->code == 6)
        return v[lo] + ((double)v[hi] - v[lo]) * u;
    s0 = t->slopes[lo] / FPS;
    s1 = t->slopes[hi] / FPS;
    u2 = u * u;
    u3 = u * u * u;
    return (2 * u3 - 3 * u2 + 1) * v[lo] + (-2 * u3 + 3 * u2) * v[hi] +
           (u3 - 2 * u2 + u) * s0 * d + (u3 - u2) * s1 * d;
}

/* model.py's euler_to_quat (Rz * Ry * Rx, xyzw), in double. */
static void euler_quat(const float r[3], float q[4])
{
    double hx = r[0] * 0.5f, hy = r[1] * 0.5f, hz = r[2] * 0.5f;
    double cx = cos(hx), sx = sin(hx), cy = cos(hy), sy = sin(hy);
    double cz = cos(hz), sz = sin(hz);
    q[3] = (float)(cz * cy * cx + sz * sy * sx);
    q[0] = (float)(cz * cy * sx - sz * sy * cx);
    q[1] = (float)(cz * sy * cx + sz * cy * sx);
    q[2] = (float)(sz * cy * cx - cz * sy * sx);
}

void xy_anim_free_tracks(xy_anim *a, int nbones)
{
    int i;
    if (!a->bones)
        return;
    for (i = 0; i < nbones; i++) {
        free(a->bones[i].t);
        free(a->bones[i].r);
        free(a->bones[i].s);
    }
    free(a->bones);
    a->bones = NULL;
}

static void copy_name(char *dst, size_t cap, const char *src)
{
    size_t n = src ? strlen(src) : 0;
    if (n >= cap)
        n = cap - 1;
    if (n)
        memcpy(dst, src, n);
    dst[n] = 0;
}

int xy_motion_to_anim(const xy_scene *s, const xy_motion_pack *mp, int slot,
                      const char *name, const char *kind, xy_anim *out)
{
    const motion *m = xy_motion_pack_has(mp, slot) ? mp->motions[slot] : NULL;
    int nb, bi, F, e, f;

    memset(out, 0, sizeof *out);
    copy_name(out->name, sizeof out->name, name);
    copy_name(out->kind, sizeof out->kind, kind);
    out->slot = slot;
    if (s->nbones > 0) {
        out->bones = calloc((size_t)s->nbones, sizeof *out->bones);
        if (!out->bones)
            return -1;
    }
    if (!m)
        return 0;
    F = out->frames = m->frames;
    nb = (m->nelems + 8) / 9;
    /* Bones in motion order; a later motion bone of the same name replaces
     * an earlier one's track, as the Python dict assignment does. */
    for (bi = 0; bi < nb && bi < mp->nbones; bi++) {
        const track *tr = &m->el[9 * bi];
        int any = 0, sb = -1, k;
        xy_track *o;
        for (e = 0; e < 9 && 9 * bi + e < m->nelems; e++)
            any |= tr[e].code >= 0;
        if (!any)
            continue;
        for (k = 0; k < s->nbones; k++)
            if (strcmp(s->bones[k].name, mp->names[bi]) == 0) {
                sb = k;
                break;
            }
        if (sb < 0)
            continue;
        o = &out->bones[sb];
        free(o->t);
        free(o->r);
        free(o->s);
        o->present = 1;
        o->t = malloc(sizeof(float) * 3 * (size_t)(F + 1));
        o->r = malloc(sizeof(float) * 4 * (size_t)(F + 1));
        o->s = malloc(sizeof(float) * 3 * (size_t)(F + 1));
        if (!o->t || !o->r || !o->s) {
            xy_anim_free_tracks(out, s->nbones);
            return -1;
        }
        for (f = 0; f <= F; f++) {
            float v[9];
            for (e = 0; e < 9; e++) {
                const xy_bone *rest = &s->bones[sb];
                const float base = e < 3 ? rest->t[e] : e < 6 ? rest->r[e - 3] : rest->s[e - 6];
                v[e] = 9 * bi + e < m->nelems && tr[e].code >= 0 ? (float)sample(&tr[e], f)
                                                                   : base;
            }
            memcpy(o->t + 3 * f, v, sizeof(float) * 3);
            euler_quat(v + 3, o->r + 4 * f);
            memcpy(o->s + 3 * f, v + 6, sizeof(float) * 3);
        }
    }
    return 0;
}

void xy_quat_hemisphere(float *q, int n)
{
    int i, k;
    for (i = 1; i < n; i++) {
        double d = 0;
        for (k = 0; k < 4; k++)
            d += (double)q[4 * i + k] * q[4 * (i - 1) + k];
        if (d < 0)
            for (k = 0; k < 4; k++)
                q[4 * i + k] = -q[4 * i + k];
    }
}

/* ------------------------------------------------------------- slot plan */

static int cmp_int(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return x < y ? -1 : x > y;
}

static int is_bch(xy_blob f)
{
    return f.n >= 4 && memcmp(f.p, "BCH\0", 4) == 0;
}

int xy_pack_anim_slots(const xy_pack *pk, const char *kind, const xy_motion_pack *mp,
                       xy_anim_slot **out)
{
    const char *const *names = strcmp(kind, "battle") == 0 ? battle_slots : amie_slots;
    int nnames = strcmp(kind, "battle") == 0 ? (int)(sizeof battle_slots / sizeof *battle_slots)
                                             : (int)(sizeof amie_slots / sizeof *amie_slots);
    int G, i, k, ns = 0, cap, nout = 0;
    int *slots;
    xy_anim_slot *o;

    *out = NULL;
    if (!pk || pk->count == 0)
        return 0;
    G = pk->count >= 2 ? (pk->count - 2) / 4 : 0;
    cap = G + (mp ? mp->count : 0) + 1;
    slots = malloc(sizeof(int) * (size_t)cap);
    if (!slots)
        return -1;
    for (i = 1; mp && i < mp->count; i++)
        if (mp->motions[i])
            slots[ns++] = i;
    for (i = 0; i < G; i++)
        for (k = 0; k < 4; k++)
            if (is_bch(pk->files[2 + k * G + i])) {
                slots[ns++] = i + 1;
                break;
            }
    qsort(slots, (size_t)ns, sizeof *slots, cmp_int);
    o = calloc(ns ? (size_t)ns : 1, sizeof *o);
    if (!o) {
        free(slots);
        return -1;
    }
    for (i = 0; i < ns; i++) {
        int s = slots[i], idx = s - 1;
        xy_anim_slot *a;
        if (i && s == slots[i - 1])
            continue;
        a = &o[nout++];
        a->slot = s;
        a->motion = xy_motion_pack_has(mp, s);
        if (idx < nnames)
            copy_name(a->name, sizeof a->name, names[idx]);
        else
            snprintf(a->name, sizeof a->name, "%s_extra%02d", kind, idx - nnames + 1);
        if (idx < G)
            for (k = 0; k < 4; k++)
                if (is_bch(pk->files[2 + k * G + idx]))
                    a->bch[a->nbch++] = pk->files[2 + k * G + idx];
    }
    free(slots);
    *out = o;
    return nout;
}
