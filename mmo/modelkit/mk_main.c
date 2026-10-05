/* mk_main.c -- the modelkit command line.
 *
 * Every command takes SOURCE paths in one form:
 *
 *   file.nsbmd                 a G3D file on disk (any of the seven kinds)
 *   file.narc:12               member 12 of an archive on disk
 *   game.nds:a/0/8/1           a file inside a cartridge image
 *   game.nds:a/0/8/1:12        a member of an archive inside a cartridge
 *
 * LZ10/LZ11-compressed members are expanded on the way in.
 */

#include "mk.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifdef _WIN32
#include <direct.h>
#define mkdir_one(p) _mkdir(p)
#else
#define mkdir_one(p) mkdir(p, 0777)
#endif

/* mkdir -p: every missing directory along the path */
static void mkdir_p(const char *path)
{
    char p[1024];
    snprintf(p, sizeof p, "%s", path);
    for (char *c = p + 1; *c; c++)
        if (*c == '/' || *c == '\\') {
            char keep = *c;
            *c = 0;
            mkdir_one(p);
            *c = keep;
        }
    mkdir_one(p);
}

int mk_view_main(int argc, char **argv);   /* mk_view.c, when built with SDL2 */

/* ------------------------------------------------------------ sources */
static int parse_index(const char *s, int *out)
{
    char *e;
    long v = strtol(s, &e, 10);
    if (*s == 0 || *e)
        return -1;
    *out = (int)v;
    return 0;
}

static void maybe_unlz(mk_src *s)
{
    if (mk_g3d_sniff(s->data, s->len) || (s->len >= 4 && !memcmp(s->data, "NARC", 4)))
        return;
    size_t n;
    u8 *d = mk_lz_decompress(s->data, s->len, &n);
    if (d) {
        free(s->data);
        s->data = d;
        s->len = n;
    }
    size_t off, len;
    if (!mk_g3d_sniff(s->data, s->len) && memcmp(s->data, "NARC", s->len >= 4 ? 4 : s->len) &&
        mk_g3d_embedded(s->data, s->len, &off, &len)) {
        memmove(s->data, s->data + off, len);
        s->len = len;
    }
}

/* Splits "a:b:c" from the right so Windows drive letters survive. */
int mk_src_load(const char *spec, mk_src *out, char *err, size_t ec)
{
    memset(out, 0, sizeof *out);
    snprintf(out->label, sizeof out->label, "%s", spec);
    char path[1024];
    snprintf(path, sizeof path, "%s", spec);
    char *parts[3] = {path, NULL, NULL};
    int np = 1;
    /* find the file part: the longest prefix that exists on disk */
    struct stat st;
    if (stat(path, &st) != 0) {
        char *c = strchr(path + (path[0] && path[1] == ':' ? 2 : 0), ':');
        while (c) {
            *c = 0;
            if (stat(path, &st) == 0 && S_ISREG(st.st_mode)) {
                char *rest = c + 1;
                parts[np++] = rest;
                char *c2 = strrchr(rest, ':');
                if (c2) {
                    *c2 = 0;
                    parts[np++] = c2 + 1;
                }
                break;
            }
            *c = ':';
            c = strchr(c + 1, ':');
        }
        if (np == 1) {
            snprintf(err, ec, "%s: no such file", spec);
            return -1;
        }
    }
    size_t n;
    u8 *d = mk_read_file(parts[0], &n);
    if (!d) {
        snprintf(err, ec, "%s: cannot read", parts[0]);
        return -1;
    }
    out->data = d;
    out->len = n;
    int pi = 1;
    if (pi < np && n >= 0x200 && !mk_g3d_sniff(d, n) && memcmp(d, "NARC", 4)) {
        /* a cartridge path, unless it is a number for a NARC on disk */
        int dummy;
        if (parse_index(parts[pi], &dummy) != 0) {
            mk_rom rom;
            if (mk_rom_open(parts[0], &rom)) {
                snprintf(err, ec, "%s: not a cartridge image", parts[0]);
                return -1;
            }
            int fi = mk_rom_find(&rom, parts[pi]);
            if (fi < 0) {
                snprintf(err, ec, "%s: no file %s in the cartridge", parts[0], parts[pi]);
                mk_rom_close(&rom);
                return -1;
            }
            free(out->data);
            out->len = rom.files[fi].len;
            out->data = mk_alloc(out->len);
            memcpy(out->data, rom.img + rom.files[fi].off, out->len);
            mk_rom_close(&rom);
            pi++;
        }
    }
    maybe_unlz(out);
    if (pi < np) {
        int idx;
        mk_narc nc;
        if (parse_index(parts[pi], &idx) || mk_narc_parse(out->data, out->len, &nc)) {
            snprintf(err, ec, "%s: '%s' is not a member of an archive", spec, parts[pi]);
            return -1;
        }
        if (idx < 0 || idx >= nc.count) {
            snprintf(err, ec, "%s: member %d of %d", spec, idx, nc.count);
            mk_narc_free(&nc);
            return -1;
        }
        u8 *m = mk_alloc(nc.len[idx]);
        memcpy(m, nc.img + nc.off[idx], nc.len[idx]);
        size_t ml = nc.len[idx];
        mk_narc_free(&nc);
        free(out->data);
        out->data = m;
        out->len = ml;
        maybe_unlz(out);
    }
    return 0;
}

static void load_g3d_or_die(const char *spec, mk_g3d *g)
{
    mk_src s;
    char err[512];
    if (mk_src_load(spec, &s, err, sizeof err))
        mk_die("%s", err);
    if (mk_g3d_load(s.data, s.len, g, err, sizeof err))
        mk_die("%s: %s", spec, err);
    free(s.data);
}

/* ------------------------------------------------------------ info */
static const char *prim_rule(int r)
{
    static const char *const n[] = {"standard", "maya", "si3d"};
    return r < 3 ? n[r] : "?";
}

static int cmd_info(int argc, char **argv)
{
    int verbose = 0;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-v")) {
            verbose = 1;
            continue;
        }
        mk_g3d g;
        load_g3d_or_die(argv[i], &g);
        printf("%s: %s, %d model(s), %s, %d animation(s)\n", argv[i], g.magic, g.nmodel,
               g.has_tex ? "textures" : "no textures", g.nanim);
        for (int m = 0; m < g.nmodel; m++) {
            mk_model *md = &g.models[m];
            printf("  model %d '%s': %d nodes, %d materials, %d shapes, %u verts, %u polys, "
                   "scaling %s, texmtx %d, posScale %g%s\n",
                   m, md->name.s, md->numNode, md->numMat, md->numShp, md->numVertex,
                   md->numPolygon, prim_rule(md->scalingRule), md->texMtxMode, md->posScale,
                   md->has_evp ? ", skinned" : "");
            if (!verbose)
                continue;
            for (int n = 0; n < md->numNode; n++) {
                mk_node *nd = &md->nodes[n];
                printf("    node %2d %-16s flag %04x t(%g %g %g) s(%g %g %g)%s\n", n, nd->name.s,
                       nd->flag, nd->t[0], nd->t[1], nd->t[2], nd->s[0], nd->s[1], nd->s[2],
                       nd->has_evp ? " evp" : "");
            }
            for (int k = 0; k < md->numMat; k++) {
                mk_mat *mt = &md->mats[k];
                printf("    mat %2d %-16s tex %-16s pal %-16s poly %08x tip %08x flag %04x\n", k,
                       mt->name.s, mt->texName.s, mt->palName.s, mt->polyAttr, mt->texImageParam,
                       mt->flag);
            }
            for (int k = 0; k < md->numShp; k++)
                printf("    shp %2d %-16s flag %x dl %u bytes\n", k, md->shps[k].name.s,
                       md->shps[k].flag, md->shps[k].dlLen);
            printf("    sbc:");
            for (u32 k = 0; k < md->sbcLen && k < 256; k++)
                printf(" %02x", md->sbc[k]);
            printf("\n");
        }
        if (g.has_tex) {
            printf("  %d texture(s), %d palette(s)\n", g.tex.ntex, g.tex.npal);
            if (verbose) {
                for (int t = 0; t < g.tex.ntex; t++)
                    printf("    tex %-16s %dx%d %s%s\n", g.tex.tex[t].name.s, g.tex.tex[t].w,
                           g.tex.tex[t].h, mk_texfmt_names[g.tex.tex[t].fmt],
                           g.tex.tex[t].color0 ? " color0" : "");
                for (int p = 0; p < g.tex.npal; p++)
                    printf("    pal %-16s @%u %lu colours\n", g.tex.pal[p].name.s,
                           g.tex.pal[p].offset * 8u, (unsigned long)g.tex.pal[p].avail);
            }
        }
        for (int a = 0; a < g.nanim; a++)
            printf("  anim %d '%s': %s, %d frames\n", a, g.anims[a].name.s,
                   mk_anm_kind_names[g.anims[a].kind], g.anims[a].numFrame);
        mk_g3d_free(&g);
    }
    return 0;
}

/* ------------------------------------------------------------ ls */
/* A member as G3D bytes: expanded, unwrapped from a map container. Returns
 * the bytes to use (maybe *own, to free) or NULL when it holds no G3D. */
const u8 *mk_member_g3d(const u8 *m, size_t ml, size_t *outn, u8 **own)
{
    *own = NULL;
    size_t xn, eo, el;
    if (!mk_g3d_sniff(m, ml) && (*own = mk_lz_decompress(m, ml, &xn)) != NULL) {
        m = *own;
        ml = xn;
    }
    if (mk_g3d_sniff(m, ml)) {
        *outn = ml;
        return m;
    }
    if (mk_g3d_embedded(m, ml, &eo, &el)) {
        *outn = el;
        return m + eo;
    }
    return NULL;
}

static void describe_member(const u8 *d, size_t n, char *out, size_t cap)
{
    u8 *x = NULL;
    size_t xn;
    const char *lz = "";
    if (!mk_g3d_sniff(d, n) && memcmp(d, "NARC", n >= 4 ? 4 : n) &&
        (x = mk_lz_decompress(d, n, &xn)) != NULL) {
        d = x;
        n = xn;
        lz = " (lz)";
    }
    size_t eo, el;
    const char *emb = "";
    if (n >= 4 && !mk_g3d_sniff(d, n) && memcmp(d, "NARC", 4) && mk_g3d_embedded(d, n, &eo, &el)) {
        d += eo;
        n = el;
        emb = " (in container)";
    }
    if (n >= 4 && mk_g3d_sniff(d, n)) {
        mk_g3d g;
        char err[128];
        if (mk_g3d_load(d, n, &g, err, sizeof err) == 0) {
            snprintf(out, cap, "%.4s%s%s models %d tex %d anims %d%s%s", d, lz, emb, g.nmodel,
                     g.has_tex ? g.tex.ntex : 0, g.nanim, g.nmodel ? " " : "",
                     g.nmodel ? g.models[0].name.s : "");
            mk_g3d_free(&g);
        } else
            snprintf(out, cap, "%.4s%s (unreadable: %s)", d, lz, err);
    } else if (n >= 4 && !memcmp(d, "NARC", 4)) {
        mk_narc nc;
        if (!mk_narc_parse(d, n, &nc)) {
            int g3 = 0;
            for (int i = 0; i < nc.count; i++) {
                u8 *mx;
                size_t ml;
                g3 += mk_member_g3d(nc.img + nc.off[i], nc.len[i], &ml, &mx) != NULL;
                free(mx);
            }
            snprintf(out, cap, "NARC%s %d members, %d G3D", lz, nc.count, g3);
            mk_narc_free(&nc);
        } else
            snprintf(out, cap, "NARC%s (unreadable)", lz);
    } else {
        char m[5] = {0};
        for (int i = 0; i < 4 && (size_t)i < n; i++)
            m[i] = (d[i] >= 32 && d[i] < 127) ? (char)d[i] : '.';
        snprintf(out, cap, "%s%s %lu bytes", m, lz, (unsigned long)n);
    }
    free(x);
}

static int cmd_ls(int argc, char **argv)
{
    int g3only = 0;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-g")) {
            g3only = 1;
            continue;
        }
        size_t n;
        u8 *d = mk_read_file(argv[i], &n);
        if (d && n >= 0x200 && !mk_g3d_sniff(d, n) && memcmp(d, "NARC", 4) && !strchr(argv[i] + 2, ':')) {
            mk_rom rom;
            free(d);
            if (mk_rom_open(argv[i], &rom))
                mk_die("%s: not a cartridge image", argv[i]);
            printf("%s: %.12s %.4s, %d files\n", argv[i], rom.title, rom.code, rom.count);
            for (int f = 0; f < rom.count; f++) {
                char desc[256];
                describe_member(rom.img + rom.files[f].off, rom.files[f].len, desc, sizeof desc);
                if (g3only && !strstr(desc, "G3D") && !strstr(desc, "BMD0") && !strstr(desc, "BTX0") &&
                    !strstr(desc, "BCA0") && !strstr(desc, "BTA0") && !strstr(desc, "BTP0") &&
                    !strstr(desc, "BMA0") && !strstr(desc, "BVA0"))
                    continue;
                if (g3only && strstr(desc, " 0 G3D"))
                    continue;
                printf("  %-32s %s\n", rom.files[f].path, desc);
            }
            mk_rom_close(&rom);
            continue;
        }
        free(d);
        mk_src s;
        char err[512];
        if (mk_src_load(argv[i], &s, err, sizeof err))
            mk_die("%s", err);
        mk_narc nc;
        if (s.len >= 4 && !memcmp(s.data, "NARC", 4) && !mk_narc_parse(s.data, s.len, &nc)) {
            printf("%s: NARC, %d members\n", argv[i], nc.count);
            for (int k = 0; k < nc.count; k++) {
                char desc[256];
                describe_member(nc.img + nc.off[k], nc.len[k], desc, sizeof desc);
                if (g3only && !strstr(desc, "models"))
                    continue;
                printf("  %4d %-20s %s\n", k, nc.name[k] ? nc.name[k] : "", desc);
            }
            mk_narc_free(&nc);
        } else {
            char desc[256];
            describe_member(s.data, s.len, desc, sizeof desc);
            printf("%s: %s\n", argv[i], desc);
        }
        free(s.data);
    }
    return 0;
}

/* ------------------------------------------------------------ extract */
static const char *g3d_ext(const u8 *d)
{
    static const char *const m[][2] = {{"BMD0", "nsbmd"}, {"BTX0", "nsbtx"}, {"BCA0", "nsbca"},
                                       {"BTA0", "nsbta"}, {"BTP0", "nsbtp"}, {"BMA0", "nsbma"},
                                       {"BVA0", "nsbva"}, {"NARC", "narc"}};
    for (int i = 0; i < 8; i++)
        if (!memcmp(d, m[i][0], 4))
            return m[i][1];
    return "bin";
}

static int cmd_extract(int argc, char **argv)
{
    const char *outdir = ".";
    int all = 0;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) {
            outdir = argv[++i];
            continue;
        }
        if (!strcmp(argv[i], "-a")) {
            all = 1;
            continue;
        }
        mk_src s;
        char err[512];
        if (mk_src_load(argv[i], &s, err, sizeof err))
            mk_die("%s", err);
        mkdir_p(outdir);
        mk_narc nc;
        if (s.len >= 4 && !memcmp(s.data, "NARC", 4) && !mk_narc_parse(s.data, s.len, &nc)) {
            int wrote = 0;
            for (int k = 0; k < nc.count; k++) {
                u8 *mx;
                size_t ml;
                const u8 *m = mk_member_g3d(nc.img + nc.off[k], nc.len[k], &ml, &mx);
                if (!m && all) {
                    m = nc.img + nc.off[k];
                    ml = nc.len[k];
                }
                if (m) {
                    char p[1024];
                    snprintf(p, sizeof p, "%s/%04d.%s", outdir, k, ml >= 4 ? g3d_ext(m) : "bin");
                    mk_write_file(p, m, ml);
                    wrote++;
                }
                free(mx);
            }
            printf("%s: wrote %d member(s) to %s\n", argv[i], wrote, outdir);
            mk_narc_free(&nc);
        } else {
            char p[1024];
            const char *base = strrchr(s.label, '/');
            base = base ? base + 1 : s.label;
            char clean[512];
            snprintf(clean, sizeof clean, "%s", base);
            for (char *c = clean; *c; c++)
                if (*c == ':' || *c == '/' || *c == '\\')
                    *c = '_';
            snprintf(p, sizeof p, "%s/%s.%s", outdir, clean, s.len >= 4 ? g3d_ext(s.data) : "bin");
            mk_write_file(p, s.data, s.len);
            printf("%s -> %s\n", argv[i], p);
        }
        free(s.data);
    }
    return 0;
}

/* ------------------------------------------------------------ textures */
static int cmd_textures(int argc, char **argv)
{
    const char *outdir = ".";
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) {
            outdir = argv[++i];
            continue;
        }
        mk_g3d g;
        load_g3d_or_die(argv[i], &g);
        if (!g.has_tex)
            mk_die("%s has no textures", argv[i]);
        mkdir_p(outdir);
        for (int t = 0; t < g.tex.ntex; t++) {
            const mk_tex *tx = &g.tex.tex[t];
            if (tx->fmt == MK_TEXFMT_NONE)
                continue;
            /* the palette a material pairs with this texture, else same name,
             * else the first */
            int pal = -1;
            for (int m = 0; m < g.nmodel && pal < 0; m++)
                for (int k = 0; k < g.models[m].numMat; k++)
                    if (g.models[m].mats[k].tex == t && g.models[m].mats[k].pal >= 0) {
                        pal = g.models[m].mats[k].pal;
                        break;
                    }
            for (int p = 0; p < g.tex.npal && pal < 0; p++)
                if (!strncmp(g.tex.pal[p].name.s, tx->name.s, strlen(tx->name.s)))
                    pal = p;
            if (pal < 0 && g.tex.npal && tx->fmt != MK_TEXFMT_DIRECT)
                pal = 0;
            u8 *px = mk_tex_decode(tx, pal >= 0 ? &g.tex.pal[pal] : NULL);
            char p[1024];
            snprintf(p, sizeof p, "%s/%s.png", outdir, tx->name.s);
            if (mk_png_write(p, px, tx->w, tx->h))
                mk_die("cannot write %s", p);
            free(px);
        }
        printf("%s: %d texture(s) to %s\n", argv[i], g.tex.ntex, outdir);
        mk_g3d_free(&g);
    }
    return 0;
}

/* ------------------------------------------------------------ texsets */
/* -t SOURCE: a G3D file with TEX0, or an archive of them -- then the member
 * that names the most of this model's textures wins, which is how one finds
 * a map's area set without the game's own table. */
int mk_texset_pick(const char *spec, mk_model *m, mk_g3d *out, int *member, char *err, size_t ec)
{
    mk_src s;
    if (member)
        *member = -1;
    if (mk_src_load(spec, &s, err, ec))
        return -1;
    mk_narc nc;
    int rc = 0;
    if (s.len >= 4 && !memcmp(s.data, "NARC", 4) && !mk_narc_parse(s.data, s.len, &nc)) {
        int best = -1, bestn = -1;
        for (int k = 0; k < nc.count; k++) {
            u8 *own;
            size_t ml;
            const u8 *d = mk_member_g3d(nc.img + nc.off[k], nc.len[k], &ml, &own);
            mk_g3d g;
            if (d && !mk_g3d_load(d, ml, &g, err, ec)) {
                if (g.has_tex) {
                    int n = mk_bind_textures(m, &g.tex);
                    if (n > bestn) {
                        bestn = n;
                        best = k;
                    }
                }
                mk_g3d_free(&g);
            }
            free(own);
        }
        if (best < 0) {
            snprintf(err, ec, "%s: no texture set in the archive", spec);
            rc = -1;
        } else {
            u8 *own;
            size_t ml;
            const u8 *d = mk_member_g3d(nc.img + nc.off[best], nc.len[best], &ml, &own);
            rc = mk_g3d_load(d, ml, out, err, ec);
            if (member)
                *member = best;
            free(own);
        }
        mk_narc_free(&nc);
    } else
        rc = mk_g3d_load(s.data, s.len, out, err, ec);
    free(s.data);
    if (rc)
        return -1;
    if (!out->has_tex) {
        snprintf(err, ec, "%s has no textures", spec);
        mk_g3d_free(out);
        return -1;
    }
    mk_bind_textures(m, &out->tex);
    return 0;
}

static void load_texset(const char *spec, mk_model *m, mk_g3d *out)
{
    char err[512];
    int member;
    if (mk_texset_pick(spec, m, out, &member, err, sizeof err))
        mk_die("%s", err);
    if (member >= 0) {
        int n = 0;
        for (int i = 0; i < m->numMat; i++)
            n += m->mats[i].tex >= 0;
        fprintf(stderr, "texture set: %s:%d (%d of %d materials)\n", spec, member, n, m->numMat);
    }
}

/* ------------------------------------------------------------ render */
typedef struct {
    mk_g3d mdl, tex;
    int has_tex_file;
    int nanim;
    mk_g3d *anims;
} loadset;

/* Animations named by source; returns the first of each kind. */
static void pick_anims(loadset *ls, mk_scene *sc, const char *only)
{
    for (int f = 0; f < ls->nanim; f++)
        for (int a = 0; a < ls->anims[f].nanim; a++) {
            const mk_anim *an = &ls->anims[f].anims[a];
            if (only && strcmp(an->name.s, only))
                continue;
            if (!sc->anm[an->kind])
                sc->anm[an->kind] = an;
        }
    for (int a = 0; a < ls->mdl.nanim; a++) {
        const mk_anim *an = &ls->mdl.anims[a];
        if (only && strcmp(an->name.s, only))
            continue;
        if (!sc->anm[an->kind])
            sc->anm[an->kind] = an;
    }
}

int mk_render_png(const mk_model *m, const mk_texset *ts, const mk_anim *const *anm, float frame,
                  int w, int h, float yaw, float pitch, int wire, const char *out)
{
    mk_scene sc;
    mk_scene_init(&sc, m, ts);
    for (int k = 0; k < MK_ANM_KINDS; k++) {
        sc.anm[k] = anm ? anm[k] : NULL;
        sc.frame[k] = frame;
    }
    mk_drawlist d;
    mk_render_model(&sc, &d);
    mat4 view, proj;
    mk_fit_camera(&d, yaw, pitch, 1.0f, (float)w / (float)h, &view, &proj, NULL, NULL);
    mk_drawlist_free(&d);
    sc.view = view;
    mk_render_model(&sc, &d);
    mk_raster r;
    mk_raster_init(&r, w, h);
    r.wire = wire;
    mk_raster_clear(&r);
    mk_raster_draw(&r, &d, ts, &proj);
    int rc = mk_png_write(out, r.rgba, w, h);
    int np = d.npoly;
    mk_drawlist_free(&d);
    mk_raster_free(&r);
    return rc ? -1 : np;
}

static int cmd_render(int argc, char **argv)
{
    const char *out = "model.png", *texsrc = NULL, *only = NULL;
    int w = 512, h = 384, model = 0, wire = 0, sheet = 0;
    float frame = 0, yaw = 0.6f, pitch = 0.35f;
    loadset ls;
    memset(&ls, 0, sizeof ls);
    const char *mdlsrc = NULL;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) texsrc = argv[++i];
        else if (!strcmp(argv[i], "-a") && i + 1 < argc) {
            ls.anims = mk_grow(ls.anims, sizeof(mk_g3d) * (size_t)(ls.nanim + 1));
            load_g3d_or_die(argv[++i], &ls.anims[ls.nanim++]);
        } else if (!strcmp(argv[i], "-n") && i + 1 < argc) only = argv[++i];
        else if (!strcmp(argv[i], "-f") && i + 1 < argc) frame = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "-m") && i + 1 < argc) model = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-s") && i + 1 < argc) sscanf(argv[++i], "%dx%d", &w, &h);
        else if (!strcmp(argv[i], "-y") && i + 1 < argc) yaw = (float)atof(argv[++i]) * 3.14159265f / 180;
        else if (!strcmp(argv[i], "-p") && i + 1 < argc) pitch = (float)atof(argv[++i]) * 3.14159265f / 180;
        else if (!strcmp(argv[i], "-w")) wire = 1;
        else if (!strcmp(argv[i], "--sheet")) sheet = 1;
        else mdlsrc = argv[i];
    }
    if (!mdlsrc)
        mk_die("render: no model");
    load_g3d_or_die(mdlsrc, &ls.mdl);
    if (model < 0 || model >= ls.mdl.nmodel)
        mk_die("%s has no model %d", mdlsrc, model);
    const mk_texset *ts = ls.mdl.has_tex ? &ls.mdl.tex : NULL;
    mk_model *m = &ls.mdl.models[model];
    if (texsrc) {
        load_texset(texsrc, m, &ls.tex);
        ts = &ls.tex.tex;
    }
    mk_bind_textures(m, ts);
    mk_scene sc;
    mk_scene_init(&sc, m, ts);
    pick_anims(&ls, &sc, only);
    if (sheet) {
        /* 8 frames across the longest animation, in one strip */
        int nf = 1;
        for (int k = 0; k < MK_ANM_KINDS; k++)
            if (sc.anm[k] && sc.anm[k]->numFrame > nf)
                nf = sc.anm[k]->numFrame;
        int cols = 8;
        u8 *strip = mk_alloc((size_t)w * (size_t)cols * (size_t)h * 4);
        char tmp[1100];
        snprintf(tmp, sizeof tmp, "%s.tmp.png", out);
        for (int c = 0; c < cols; c++) {
            float f = (float)c * (float)(nf - 1) / (float)(cols - 1);
            mk_render_png(m, ts, sc.anm, f, w, h, yaw, pitch, wire, tmp);
            size_t n;
            u8 *png = mk_read_file(tmp, &n);
            mk_image im;
            if (!png || mk_png_decode(png, n, &im))
                mk_die("sheet: reread failed");
            for (int y = 0; y < h; y++)
                memcpy(strip + ((size_t)y * (size_t)w * (size_t)cols + (size_t)c * (size_t)w) * 4,
                       im.px + (size_t)y * (size_t)w * 4, (size_t)w * 4);
            free(im.px);
            free(png);
        }
        remove(tmp);
        mk_png_write(out, strip, w * cols, h);
        free(strip);
        printf("%s: %d frames sheet -> %s\n", mdlsrc, nf, out);
        return 0;
    }
    int np = mk_render_png(m, ts, sc.anm, frame, w, h, yaw, pitch, wire, out);
    if (np < 0)
        mk_die("cannot write %s", out);
    printf("%s: %d polygons -> %s\n", mdlsrc, np, out);
    return 0;
}

/* ------------------------------------------------------------ dumpverts */
/* World-space vertex positions at a frame, one per line: the reference the
 * export test poses its glTF against. */
static int cmd_dumpverts(int argc, char **argv)
{
    const char *texsrc = NULL, *mdlsrc = NULL;
    float frame = 0, cam[6];
    int hasCam = 0;
    loadset ls;
    memset(&ls, 0, sizeof ls);
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-t") && i + 1 < argc) texsrc = argv[++i];
        else if (!strcmp(argv[i], "-a") && i + 1 < argc) {
            ls.anims = mk_grow(ls.anims, sizeof(mk_g3d) * (size_t)(ls.nanim + 1));
            load_g3d_or_die(argv[++i], &ls.anims[ls.nanim++]);
        } else if (!strcmp(argv[i], "-f") && i + 1 < argc) frame = (float)atof(argv[++i]);
        /* --cam ex,ey,ez,tx,ty,tz: the camera billboards face (y up) */
        else if (!strcmp(argv[i], "--cam") && i + 1 < argc)
            hasCam = sscanf(argv[++i], "%f,%f,%f,%f,%f,%f", &cam[0], &cam[1], &cam[2], &cam[3], &cam[4],
                            &cam[5]) == 6;
        else mdlsrc = argv[i];
    }
    if (!mdlsrc)
        mk_die("dumpverts: no model");
    load_g3d_or_die(mdlsrc, &ls.mdl);
    mk_model *m = &ls.mdl.models[0];
    const mk_texset *ts = ls.mdl.has_tex ? &ls.mdl.tex : NULL;
    if (texsrc) {
        load_texset(texsrc, m, &ls.tex);
        ts = &ls.tex.tex;
    }
    mk_scene sc;
    mk_scene_init(&sc, m, ts);
    pick_anims(&ls, &sc, NULL);
    for (int k = 0; k < MK_ANM_KINDS; k++)
        sc.frame[k] = frame;
    mat4 inv;
    m4_identity(&inv);
    if (hasCam) {
        float up[3] = {0, 1, 0};
        m4_lookat(&sc.view, cam, cam + 3, up);
        m4_invert(&inv, &sc.view);
    }
    mk_drawlist d;
    mk_render_model(&sc, &d);
    for (int i = 0; i < d.npoly; i++)
        for (int k = 0; k < 3; k++)
            m4_xform(&inv, d.polys[i].v[k].pos, d.polys[i].v[k].pos);
    for (int i = 0; i < d.npoly; i++)
        for (int k = 0; k < 3; k++)
            printf("%.6f %.6f %.6f %.4f %.4f\n", d.polys[i].v[k].pos[0], d.polys[i].v[k].pos[1],
                   d.polys[i].v[k].pos[2], d.polys[i].v[k].uv[0], d.polys[i].v[k].uv[1]);
    mk_drawlist_free(&d);
    return 0;
}

/* ------------------------------------------------------------ export */
static int cmd_export(int argc, char **argv)
{
    const char *out = NULL, *texsrc = NULL, *mdlsrc = NULL;
    int model = 0;
    float fps = 30;
    loadset ls;
    memset(&ls, 0, sizeof ls);
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) texsrc = argv[++i];
        else if (!strcmp(argv[i], "-a") && i + 1 < argc) {
            ls.anims = mk_grow(ls.anims, sizeof(mk_g3d) * (size_t)(ls.nanim + 1));
            load_g3d_or_die(argv[++i], &ls.anims[ls.nanim++]);
        } else if (!strcmp(argv[i], "-m") && i + 1 < argc) model = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--fps") && i + 1 < argc) fps = (float)atof(argv[++i]);
        else mdlsrc = argv[i];
    }
    if (!mdlsrc || !out)
        mk_die("export: need a model and -o out.gltf|out.glb");
    load_g3d_or_die(mdlsrc, &ls.mdl);
    if (model < 0 || model >= ls.mdl.nmodel)
        mk_die("%s has no model %d", mdlsrc, model);
    const mk_texset *ts = ls.mdl.has_tex ? &ls.mdl.tex : NULL;
    if (texsrc) {
        load_texset(texsrc, &ls.mdl.models[model], &ls.tex);
        ts = &ls.tex.tex;
    }
    mk_bind_textures(&ls.mdl.models[model], ts);
    const mk_anim **an = NULL;
    int nan = 0;
    for (int f = 0; f < ls.nanim; f++)
        for (int a = 0; a < ls.anims[f].nanim; a++) {
            an = mk_grow(an, sizeof(*an) * (size_t)(nan + 1));
            an[nan++] = &ls.anims[f].anims[a];
        }
    for (int a = 0; a < ls.mdl.nanim; a++) {
        an = mk_grow(an, sizeof(*an) * (size_t)(nan + 1));
        an[nan++] = &ls.mdl.anims[a];
    }
    mk_export_opts o = {&ls.mdl, model, ts, nan, an, fps, 0};
    size_t ol = strlen(out);
    o.binary = ol > 4 && !strcmp(out + ol - 4, ".glb");
    char err[512];
    if (mk_export_gltf(&o, out, err, sizeof err))
        mk_die("export: %s", err);
    printf("%s -> %s (%d animation(s))\n", mdlsrc, out, nan);
    return 0;
}

/* ------------------------------------------------------------ import */
static int cmd_import(int argc, char **argv)
{
    mk_import_opts o;
    memset(&o, 0, sizeof o);
    o.fps = 30;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) o.outModel = argv[++i];
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) o.outTex = argv[++i];
        else if (!strcmp(argv[i], "-A") && i + 1 < argc) o.outAnimDir = argv[++i];
        else if (!strcmp(argv[i], "-n") && i + 1 < argc) o.modelName = argv[++i];
        else if (!strcmp(argv[i], "--fps") && i + 1 < argc) o.fps = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--texfmt") && i + 1 < argc) {
            const char *f = argv[++i];
            for (int k = 1; k < 8; k++)
                if (!strcmp(f, mk_texfmt_names[k]))
                    o.texFormat = k;
            if (!o.texFormat)
                mk_die("unknown texture format %s", f);
        } else o.gltfPath = argv[i];
    }
    if (!o.gltfPath || !o.outModel)
        mk_die("import: need in.gltf|in.glb and -o out.nsbmd");
    if (o.outAnimDir)
        mkdir_p(o.outAnimDir);
    char err[512];
    if (mk_import_gltf(&o, err, sizeof err))
        mk_die("import: %s", err);
    return 0;
}

/* ------------------------------------------------------------ pack */
/* Replace one member of a NARC (on disk) with a file, recompressing when the
 * original member was LZ10-compressed. */
static int cmd_pack(int argc, char **argv)
{
    if (argc < 4)
        mk_die("pack: narc index file -o out.narc");
    const char *narc = argv[0], *file = argv[2], *out = NULL;
    int idx = atoi(argv[1]);
    for (int i = 3; i < argc; i++)
        if (!strcmp(argv[i], "-o") && i + 1 < argc)
            out = argv[++i];
    if (!out)
        mk_die("pack: need -o");
    size_t n, fn;
    u8 *d = mk_read_file(narc, &n), *f = mk_read_file(file, &fn);
    if (!d || !f)
        mk_die("pack: cannot read inputs");
    mk_narc nc;
    if (mk_narc_parse(d, n, &nc))
        mk_die("%s is not a NARC", narc);
    if (idx < 0 || idx >= nc.count)
        mk_die("member %d of %d", idx, nc.count);
    u8 **mem = mk_alloc(sizeof(u8 *) * (size_t)nc.count);
    size_t *len = mk_alloc(sizeof(size_t) * (size_t)nc.count);
    for (int k = 0; k < nc.count; k++) {
        mem[k] = (u8 *)nc.img + nc.off[k];
        len[k] = nc.len[k];
    }
    u8 *packed = NULL;
    const u8 *old = mem[idx];
    if (!mk_g3d_sniff(old, len[idx]) && mk_lz_looks(old, len[idx]) && old[0] == 0x10) {
        size_t pn;
        packed = mk_lz10_compress(f, fn, &pn);
        mem[idx] = packed;
        len[idx] = pn;
    } else {
        mem[idx] = f;
        len[idx] = fn;
    }
    mk_buf b = {0};
    mk_narc_build(&b, nc.count, mem, len);
    mk_write_file(out, b.p, b.n);
    printf("%s[%d] <- %s%s -> %s\n", narc, idx, file, packed ? " (lz10)" : "", out);
    buf_free(&b);
    free(packed);
    free(mem);
    free(len);
    mk_narc_free(&nc);
    free(d);
    free(f);
    return 0;
}

/* ------------------------------------------------------------ roundtrip */
/* export -> import -> compare what both draw, at several frames. The check a
 * person runs before trusting an edit to a model, and the suite's test. */
typedef struct {
    float v[15];   /* xyz uv per corner */
    float col[12]; /* rgba per corner after lighting */
    u32 tex;       /* texture+palette names drawn, hashed */
    float key;
} rtri;

static int rtri_cmp(const void *a, const void *b)
{
    float x = ((const rtri *)a)->key, y = ((const rtri *)b)->key;
    return x < y ? -1 : x > y;
}

static int collect(const mk_model *m, const mk_texset *ts, const mk_anim *const *an, int nan, float f,
                   rtri **out, float lo[3], float hi[3])
{
    mk_scene sc;
    mk_scene_init(&sc, m, ts);
    for (int i = 0; i < nan; i++) {
        sc.anm[an[i]->kind] = an[i];
        sc.frame[an[i]->kind] = f;
    }
    mk_drawlist d;
    mk_render_model(&sc, &d);
    rtri *t = mk_alloc(sizeof(rtri) * (size_t)(d.npoly + 1));
    for (int i = 0; i < d.npoly; i++) {
        for (int k = 0; k < 3; k++) {
            memcpy(t[i].v + 5 * k, d.polys[i].v[k].pos, 12);
            /* UVs only mean something where a texture is drawn */
            if (d.polys[i].tex >= 0 && ((d.polys[i].texParam >> 26) & 7))
                memcpy(t[i].v + 5 * k + 3, d.polys[i].v[k].uv, 8);
            for (int a = 0; a < 3; a++) {
                lo[a] = fminf(lo[a], d.polys[i].v[k].pos[a]);
                hi[a] = fmaxf(hi[a], d.polys[i].v[k].pos[a]);
            }
        }
        for (int k = 0; k < 3; k++)
            memcpy(t[i].col + 4 * k, d.polys[i].v[k].col, 16);
        t[i].tex = 0;
        if (ts && d.polys[i].tex >= 0 && ((d.polys[i].texParam >> 26) & 7)) {
            const char *tn = ts->tex[d.polys[i].tex].name.s;
            const char *pn = d.polys[i].pal >= 0 ? ts->pal[d.polys[i].pal].name.s : "";
            t[i].tex = mk_crc32(mk_crc32(0, (const u8 *)tn, strlen(tn)), (const u8 *)pn, strlen(pn));
        }
        /* the corner a triangle starts at is the encoder's choice (a strip
         * starts it wherever the strip reaches it): rotate, keeping the
         * winding, so the least corner comes first */
        int first = 0;
        for (int k = 1; k < 3; k++)
            for (int c = 0; c < 5; c++)
                if (t[i].v[5 * k + c] != t[i].v[5 * first + c]) {
                    if (t[i].v[5 * k + c] < t[i].v[5 * first + c])
                        first = k;
                    break;
                }
        if (first) {
            float v[15], c[12];
            for (int k = 0; k < 3; k++) {
                memcpy(v + 5 * k, t[i].v + 5 * ((k + first) % 3), 20);
                memcpy(c + 4 * k, t[i].col + 4 * ((k + first) % 3), 16);
            }
            memcpy(t[i].v, v, sizeof v);
            memcpy(t[i].col, c, sizeof c);
        }
        t[i].key = t[i].v[0] + t[i].v[5] + t[i].v[10];
    }
    int n = d.npoly;
    mk_drawlist_free(&d);
    qsort(t, (size_t)n, sizeof(rtri), rtri_cmp);
    *out = t;
    return n;
}

static int cmd_roundtrip(int argc, char **argv)
{
    const char *src = NULL, *texsrc = NULL, *keep = NULL;
    float tol = 0.001f;
    loadset ls;
    memset(&ls, 0, sizeof ls);
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-t") && i + 1 < argc) texsrc = argv[++i];
        else if (!strcmp(argv[i], "-a") && i + 1 < argc) {
            ls.anims = mk_grow(ls.anims, sizeof(mk_g3d) * (size_t)(ls.nanim + 1));
            load_g3d_or_die(argv[++i], &ls.anims[ls.nanim++]);
        } else if (!strcmp(argv[i], "--tol") && i + 1 < argc) tol = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--keep") && i + 1 < argc) keep = argv[++i];
        else src = argv[i];
    }
    if (!src)
        mk_die("roundtrip: no model");
    load_g3d_or_die(src, &ls.mdl);
    mk_model *m = &ls.mdl.models[0];
    const mk_texset *ts = ls.mdl.has_tex ? &ls.mdl.tex : NULL;
    if (texsrc) {
        load_texset(texsrc, m, &ls.tex);
        ts = &ls.tex.tex;
    }
    const mk_anim **an = NULL;
    int nan = 0;
    for (int f = 0; f < ls.nanim; f++)
        for (int a = 0; a < ls.anims[f].nanim; a++) {
            an = mk_grow(an, sizeof(*an) * (size_t)(nan + 1));
            an[nan++] = &ls.anims[f].anims[a];
        }
    char dir[1024];
    if (keep)
        snprintf(dir, sizeof dir, "%s", keep);
    else {
        const char *tmp = getenv("TMPDIR");
        if (!tmp) tmp = getenv("TEMP");
        if (!tmp) tmp = "/tmp";
        /* unique per process: several round trips may run side by side */
        snprintf(dir, sizeof dir, "%s/modelkit-rt-%ld-%ld", tmp, (long)getpid(), (long)time(NULL));
    }
    mkdir_p(dir);
    char glb[1100], mdl[1100], adir[1100];
    snprintf(glb, sizeof glb, "%s/x.glb", dir);
    snprintf(mdl, sizeof mdl, "%s/x.nsbmd", dir);
    snprintf(adir, sizeof adir, "%s/anim", dir);
    mkdir_p(adir);
    mk_export_opts eo = {&ls.mdl, 0, ts, nan, an, 30, 1};
    char err[512];
    if (mk_export_gltf(&eo, glb, err, sizeof err))
        mk_die("roundtrip export: %s", err);
    mk_import_opts io;
    memset(&io, 0, sizeof io);
    io.gltfPath = glb;
    io.outModel = mdl;
    io.outAnimDir = adir;
    io.fps = 30;
    if (mk_import_gltf(&io, err, sizeof err))
        mk_die("roundtrip import: %s", err);
    mk_g3d back;
    load_g3d_or_die(mdl, &back);
    mk_model *bm = &back.models[0];
    const mk_texset *bts = back.has_tex ? &back.tex : NULL;
    if (texsrc)
        mk_bind_textures(bm, ts), bts = ts;
    /* the re-encoded animations, matched by kind and name */
    const mk_anim **ban = mk_alloc(sizeof(*ban) * (size_t)(nan + 1));
    mk_g3d *bf = mk_alloc(sizeof(mk_g3d) * (size_t)(nan * 5 + 1));
    int nbf = 0;
    static const char *const ext[] = {"nsbca", "nsbta", "nsbtp", "nsbma", "nsbva"};
    for (int i = 0; i < nan; i++) {
        char p[1300], nm[64];
        snprintf(nm, sizeof nm, "%s", an[i]->name.s);
        for (char *c = nm; *c; c++)
            if (*c == '/' || *c == '\\' || *c == ':' || *c == ' ')
                *c = '_';
        snprintf(p, sizeof p, "%s/%s.%s", adir, nm, ext[an[i]->kind]);
        size_t n;
        u8 *d = mk_read_file(p, &n);
        ban[i] = NULL;
        if (d && !mk_g3d_load(d, n, &bf[nbf], err, sizeof err) && bf[nbf].nanim) {
            ban[i] = &bf[nbf].anims[0];
            nbf++;
        }
        free(d);
        if (!ban[i]) {
            /* a clip that touches nothing in this model writes no file */
            mk_warn("animation '%s' (%s) came back empty", an[i]->name.s, mk_anm_kind_names[an[i]->kind]);
        }
    }
    int nb = 0;
    for (int i = 0; i < nan; i++)
        if (ban[i])
            ban[nb++] = ban[i];
    int maxf = 1;
    for (int i = 0; i < nan; i++)
        if (an[i]->numFrame > maxf)
            maxf = an[i]->numFrame;
    int frames[4] = {0, maxf / 3, 2 * maxf / 3, maxf - 1}, fail = 0;
    float worstG = 0, worstUV = 0;
    for (int fi = 0; fi < 4; fi++) {
        if (fi && frames[fi] == frames[fi - 1])
            continue;
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        rtri *A, *B;
        int na = collect(m, ts, an, nan, (float)frames[fi], &A, lo, hi);
        int nbt = collect(bm, bts, ban, nb, (float)frames[fi], &B, lo, hi);
        float ext = fmaxf(hi[0] - lo[0], fmaxf(hi[1] - lo[1], hi[2] - lo[2]));
        if (ext <= 0)
            ext = 1;
        if (na != nbt) {
            printf("frame %d: %d triangles before, %d after\n", frames[fi], na, nbt);
            fail = 1;
        } else {
            /* nearest triangle by summed corners, searched outward from the
             * sorted position */
            float g = 0, uv = 0, cd = 0;
            int texMiss = 0;
            for (int i = 0; i < na; i++) {
                int lo2 = 0, hi2 = na;
                while (lo2 < hi2) {
                    int mid = (lo2 + hi2) / 2;
                    if (B[mid].key < A[i].key) lo2 = mid + 1; else hi2 = mid;
                }
                float best = 1e30f;
                int bi = -1;
                for (int dir2 = -1; dir2 <= 1; dir2 += 2)
                    for (int j = dir2 < 0 ? lo2 - 1 : lo2; j >= 0 && j < na; j += dir2) {
                        float dk = fabsf(B[j].key - A[i].key);
                        if (dk > best * 3)
                            break;
                        /* cost: positions, plus UVs at one extent per 64
                         * texels, so coincident triangles of different
                         * materials pair by their texture coordinates */
                        float d = 0, du = 0;
                        for (int k = 0; k < 15; k++) {
                            if (k % 5 < 3)
                                d = fmaxf(d, fabsf(A[i].v[k] - B[j].v[k]));
                            else
                                du = fmaxf(du, fabsf(A[i].v[k] - B[j].v[k]));
                        }
                        d += du * ext / 64;
                        if (A[i].tex != B[j].tex)
                            d += ext;   /* prefer the same texture */
                        float dc = 0;
                        for (int k = 0; k < 12; k++)
                            dc = fmaxf(dc, fabsf(A[i].col[k] - B[j].col[k]));
                        d += dc * ext;   /* ...and the same colour */
                        if (d < best) {
                            best = d;
                            bi = j;
                        }
                    }
                if (bi >= 0) {
                    float d = 0, du = 0;
                    for (int k = 0; k < 15; k++) {
                        if (k % 5 < 3) d = fmaxf(d, fabsf(A[i].v[k] - B[bi].v[k]));
                        else du = fmaxf(du, fabsf(A[i].v[k] - B[bi].v[k]));
                    }
                    g = fmaxf(g, d);
                    uv = fmaxf(uv, du);
                    texMiss += A[i].tex != B[bi].tex;
                    for (int k = 0; k < 12; k++)
                        cd = fmaxf(cd, fabsf(A[i].col[k] - B[bi].col[k]));
                }
            }
            printf("frame %d: %d triangles, geometry %.5f%% of extent, uv %.3f texels, colour %.3f, "
                   "%d texture mismatch(es)\n", frames[fi], na, 100 * g / ext, uv, cd, texMiss);
            if (texMiss || cd > 2.5f / 31)
                fail = 1;
            worstG = fmaxf(worstG, g / ext);
            worstUV = fmaxf(worstUV, uv);
        }
        free(A);
        free(B);
    }
    if (worstG > tol || worstUV > 0.25f)
        fail = 1;
    /* every material's texture, decoded on both sides */
    if (ts && bts) {
        int worstPx = 0, ntex = 0;
        double diffFrac = 0;
        for (int i = 0; i < m->numMat; i++) {
            const mk_mat *ma = &m->mats[i];
            if (ma->tex < 0)
                continue;
            int tb = -1, pb = -1;
            for (int k = 0; k < bts->ntex; k++)
                if (!strcmp(bts->tex[k].name.s, ts->tex[ma->tex].name.s))
                    tb = k;
            for (int k = 0; k < bts->npal; k++)
                if (ma->pal >= 0 && !strcmp(bts->pal[k].name.s, ts->pal[ma->pal].name.s))
                    pb = k;
            const mk_tex *ta = &ts->tex[ma->tex];
            if (tb < 0 || bts->tex[tb].w != ta->w || bts->tex[tb].h != ta->h) {
                printf("texture %s: missing or resized\n", ta->name.s);
                fail = 1;
                continue;
            }
            u8 *pa = mk_tex_decode(ta, ma->pal >= 0 ? &ts->pal[ma->pal] : NULL);
            u8 *pbx = mk_tex_decode(&bts->tex[tb], pb >= 0 ? &bts->pal[pb] : NULL);
            int n = ta->w * ta->h, diff = 0;
            for (int p = 0; p < n; p++) {
                int dmax = 0;
                for (int k = 0; k < 4; k++) {
                    int dd = abs(pa[4 * p + k] - pbx[4 * p + k]);
                    /* fully transparent texels carry no colour */
                    if (k < 3 && pa[4 * p + 3] == 0 && pbx[4 * p + 3] == 0)
                        dd = 0;
                    dmax = dd > dmax ? dd : dmax;
                }
                worstPx = dmax > worstPx ? dmax : worstPx;
                diff += dmax > 8;
            }
            diffFrac = fmax(diffFrac, (double)diff / n);
            ntex++;
            free(pa);
            free(pbx);
        }
        printf("textures: %d compared, %.2f%% texels differ at most, worst channel %d\n", ntex,
               100 * diffFrac, worstPx);
        if (diffFrac > 0.02)
            fail = 1;
    }
    printf("%s: %s (%d animation(s) re-encoded of %d)\n", src, fail ? "FAIL" : "ok", nb, nan);
    for (int i = 0; i < nbf; i++)
        mk_g3d_free(&bf[i]);
    free(bf);
    free(ban);
    mk_g3d_free(&back);
    if (!keep) {
        /* tidy the scratch files */
        static const char *const ext2[] = {"nsbca", "nsbta", "nsbtp", "nsbma", "nsbva"};
        for (int i = 0; i < nan; i++)
            for (int k = 0; k < 5; k++) {
                char p[1300], nm[64];
                snprintf(nm, sizeof nm, "%s", an[i]->name.s);
                for (char *c = nm; *c; c++)
                    if (*c == '/' || *c == '\\' || *c == ':' || *c == ' ')
                        *c = '_';
                snprintf(p, sizeof p, "%s/%s.%s", adir, nm, ext2[k]);
                remove(p);
            }
        remove(glb);
        remove(mdl);
        rmdir(adir);
        rmdir(dir);
    }
    return fail;
}

/* ------------------------------------------------------------ main */
static void usage(void)
{
    puts("modelkit -- Nitro G3D (Gen 4/5 Pokemon) model and animation toolkit\n"
         "\n"
         "  modelkit ls [-g] ROM.nds|FILE.narc|SOURCE   list files/members (-g: G3D only)\n"
         "  modelkit info [-v] SOURCE...                describe G3D files\n"
         "  modelkit extract [-a] [-o DIR] SOURCE...    write G3D members out (-a: all)\n"
         "  modelkit textures [-o DIR] SOURCE           every texture as PNG\n"
         "  modelkit render SOURCE [-t TEX] [-a ANIM]... [-n NAME] [-f FRAME] [-m MODEL]\n"
         "                  [-s WxH] [-y YAW] [-p PITCH] [-w] [--sheet] -o out.png\n"
         "  modelkit export SOURCE [-t TEX] [-a ANIM]... [-m MODEL] [--fps N] -o out.gltf|.glb\n"
         "  modelkit import in.gltf|in.glb -o out.nsbmd [-t out.nsbtx] [-A animdir]\n"
         "                  [-n NAME] [--fps N] [--texfmt FMT]\n"
         "  modelkit pack FILE.narc INDEX FILE -o out.narc   replace an archive member\n"
         "  modelkit roundtrip SOURCE [-t TEX] [-a ANIM]... [--tol F] [--keep DIR]\n"
         "                  export, re-import and compare what both draw\n"
         "  modelkit view SOURCE [-t TEX] [-a ANIM]...   interactive viewer (SDL2 builds)\n"
         "\n"
         "SOURCE: file | file.narc:N | game.nds:path | game.nds:path:N");
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        usage();
        return 1;
    }
    const char *c = argv[1];
    argc -= 2;
    argv += 2;
    if (!strcmp(c, "info")) return cmd_info(argc, argv);
    if (!strcmp(c, "ls")) return cmd_ls(argc, argv);
    if (!strcmp(c, "extract")) return cmd_extract(argc, argv);
    if (!strcmp(c, "textures")) return cmd_textures(argc, argv);
    if (!strcmp(c, "render")) return cmd_render(argc, argv);
    if (!strcmp(c, "export")) return cmd_export(argc, argv);
    if (!strcmp(c, "import")) return cmd_import(argc, argv);
    if (!strcmp(c, "pack")) return cmd_pack(argc, argv);
    if (!strcmp(c, "view")) return mk_view_main(argc, argv);
    if (!strcmp(c, "dumpverts")) return cmd_dumpverts(argc, argv);
    if (!strcmp(c, "roundtrip")) return cmd_roundtrip(argc, argv);
    usage();
    return 1;
}
