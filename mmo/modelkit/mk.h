/* mk.h -- modelkit: the Nitro G3D model and animation toolkit.
 *
 * Gen 4 (Diamond/Pearl/Platinum, HeartGold/SoulSilver) and Gen 5 (Black/White)
 * draw every 3D thing through NitroSystem's G3D runtime, so one reader covers
 * both: NSBMD models, NSBTX texture sets and the five animation kinds (NSBCA
 * joints, NSBTA texture SRT, NSBTP texture pattern, NSBMA material colour,
 * NSBVA visibility). The decoders follow NitroSystem's own g3d sources under
 * decomp/pokeplatinum/subprojects/NitroSystem-071126.1 rule for rule; where a
 * function here mirrors one there, the comment names it.
 *
 * Everything is little-endian file bytes parsed into the structs below. The
 * render path (mk_render.c) runs a model's SBC bytecode and display lists the
 * way the hardware would, so the viewer, the PNG snapshot and the glTF export
 * all see the same geometry.
 */
#ifndef MK_H
#define MK_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int16_t s16;
typedef int32_t s32;

/* ------------------------------------------------------------- utilities */
void mk_die(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
void mk_warn(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void *mk_alloc(size_t n);
void *mk_grow(void *p, size_t n);
char *mk_strdup(const char *s);

static inline u16 rd16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static inline u32 rd32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static inline s16 rds16(const u8 *p) { return (s16)rd16(p); }
static inline s32 rds32(const u8 *p) { return (s32)rd32(p); }
static inline void wr16(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static inline void wr32(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }

/* A growable byte buffer: every writer in the tool builds into one. */
typedef struct {
    u8 *p;
    size_t n, cap;
} mk_buf;
void buf_need(mk_buf *b, size_t extra);
void buf_put(mk_buf *b, const void *d, size_t n);
void buf_u8(mk_buf *b, u8 v);
void buf_u16(mk_buf *b, u16 v);
void buf_u32(mk_buf *b, u32 v);
void buf_zero(mk_buf *b, size_t n);
void buf_align(mk_buf *b, size_t a);
void buf_printf(mk_buf *b, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void buf_free(mk_buf *b);

u8 *mk_read_file(const char *path, size_t *len);
void mk_write_file(const char *path, const void *d, size_t n);

/* ------------------------------------------------------------- containers */
/* LZ10/LZ11 (BIOS-style, 0x10/0x11 header): NULL when the bytes are not one. */
u8 *mk_lz_decompress(const u8 *d, size_t n, size_t *outn);
int mk_lz_looks(const u8 *d, size_t n);
/* LZ10 compressor, for writing a member back into a compressed archive. */
u8 *mk_lz10_compress(const u8 *d, size_t n, size_t *outn);

typedef struct {
    int count;
    u32 *off, *len;      /* member byte ranges inside the image */
    char **name;         /* NULL entries when the archive has no names */
    const u8 *img;       /* start of the FIMG payload */
} mk_narc;
int mk_narc_parse(const u8 *d, size_t n, mk_narc *out);
void mk_narc_free(mk_narc *n);
/* Rebuild a NARC from member blobs (names dropped: retail Pokemon NARCs are
 * anonymous). */
void mk_narc_build(mk_buf *out, int count, u8 *const *data, const size_t *len);

typedef struct {
    char *path;          /* "a/0/8/1" */
    u32 off, len;
} mk_romfile;
typedef struct {
    u8 *img;
    size_t len;
    char title[13];
    char code[5];
    int count;
    mk_romfile *files;
} mk_rom;
int mk_rom_open(const char *path, mk_rom *rom);
void mk_rom_close(mk_rom *rom);
int mk_rom_find(const mk_rom *rom, const char *path);

/* ------------------------------------------------------------- images */
/* RGBA8 images. PNG writer is truecolour+alpha, stored or fixed-Huffman
 * deflate; the reader takes any non-interlaced 8-bit PNG (gray, RGB, RGBA,
 * palette, gray+alpha). */
typedef struct {
    int w, h;
    u8 *px;
} mk_image;
void mk_png_encode(mk_buf *out, const u8 *rgba, int w, int h);
int mk_png_write(const char *path, const u8 *rgba, int w, int h);
int mk_png_decode(const u8 *d, size_t n, mk_image *img);
/* zlib for PNG: inflate is mmo/src/deflate.c's, deflate is ours. */
int mk_inflate(const u8 *in, size_t n, mk_buf *out);
void mk_deflate_zlib(mk_buf *out, const u8 *in, size_t n);
u32 mk_crc32(u32 crc, const u8 *d, size_t n);
void mk_base64(mk_buf *out, const u8 *d, size_t n);
int mk_unbase64(const char *s, size_t n, mk_buf *out);

/* ------------------------------------------------------------- JSON */
enum { JS_NULL, JS_FALSE, JS_TRUE, JS_NUM, JS_STR, JS_ARR, JS_OBJ };
typedef struct mk_json mk_json;
struct mk_json {
    int type;
    double num;
    char *str;           /* JS_STR value; key names live in keys[] */
    int n;               /* children */
    mk_json **kids;
    char **keys;         /* JS_OBJ only */
};
mk_json *mk_json_parse(const char *s, size_t n, char *err, size_t errcap);
void mk_json_free(mk_json *j);
mk_json *js_get(const mk_json *o, const char *key);
mk_json *js_at(const mk_json *a, int i);
double js_num(const mk_json *j, double dflt);
int js_int(const mk_json *j, int dflt);
const char *js_str(const mk_json *j, const char *dflt);
int js_len(const mk_json *j);

/* ------------------------------------------------------------- math */
typedef struct { float m[16]; } mat4;   /* column-major, column vectors */
void m4_identity(mat4 *a);
void m4_mul(mat4 *out, const mat4 *a, const mat4 *b);   /* out = a*b */
int m4_invert(mat4 *out, const mat4 *a);
void m4_xform(const mat4 *a, const float v[3], float out[3]);
void m4_xform_dir(const mat4 *a, const float v[3], float out[3]);
void m4_from_trs(mat4 *a, const float t[3], const float q[4], const float s[3]);
void m4_to_trs(const mat4 *a, float t[3], float q[4], float s[3]);
void m3_to_quat(const float r[9], float q[4]);  /* r column-major 3x3 */
void quat_to_m3(const float q[4], float r[9]);
void m4_perspective(mat4 *a, float fovy, float aspect, float zn, float zf);
void m4_lookat(mat4 *a, const float eye[3], const float at[3], const float up[3]);

/* ------------------------------------------------------------- G3D model */
#define MK_NAME 16
typedef struct { char s[MK_NAME + 1]; } mk_name;
void mk_name_read(mk_name *n, const u8 *p);

/* One dictionary as the file holds it: names and the per-entry data slot. */
typedef struct {
    int count;
    int unit;            /* bytes per data slot */
    mk_name *names;
    const u8 **data;     /* pointer to each entry's data slot in the file */
} mk_dict;
int mk_dict_read(const u8 *base, size_t avail, mk_dict *d);
void mk_dict_free(mk_dict *d);
int mk_dict_find(const mk_dict *d, const char *name);

enum {
    MK_TEXFMT_NONE = 0, MK_TEXFMT_A3I5, MK_TEXFMT_PAL4, MK_TEXFMT_PAL16,
    MK_TEXFMT_PAL256, MK_TEXFMT_COMP4x4, MK_TEXFMT_A5I3, MK_TEXFMT_DIRECT
};
extern const char *const mk_texfmt_names[8];

typedef struct {
    mk_name name;
    u32 param;           /* texImageParam from the dictionary */
    u32 extra;           /* extraParam: original width/height */
    int fmt, w, h, color0;
    const u8 *data;      /* texel bytes */
    size_t size;
    const u8 *idx4x4;    /* 4x4 palette-index words, COMP4x4 only */
} mk_tex;
typedef struct {
    mk_name name;
    u16 offset;          /* 8-byte units */
    u16 flag;            /* bit 0: 4-colour palette */
    const u8 *data;      /* colours from this palette to the end of the block */
    size_t avail;        /* colours available from data */
} mk_pal;
typedef struct {
    int ntex, npal;
    mk_tex *tex;
    mk_pal *pal;
} mk_texset;

typedef struct {
    mk_name name;
    u16 flag;            /* NNSG3dSRTFlag */
    float t[3];
    float r[9];          /* column-major 3x3 */
    float s[3], invs[3];
    /* envelope inverse bind, when the model has one */
    int has_evp;
    mat4 invM;
    float invN[9];
} mk_node;

typedef struct {
    mk_name name;
    u16 itemTag, flag;
    u32 diffAmb, specEmi, polyAttr, polyAttrMask, texImageParam, texImageParamMask;
    u16 texPlttBase, origW, origH;
    float magW, magH;
    float scaleS, scaleT, sinR, cosR, transS, transT;
    int tex, pal;        /* index into the bound texset, -1 none */
    mk_name texName, palName;
} mk_mat;

typedef struct {
    mk_name name;
    u16 itemTag;
    u32 flag;
    const u8 *dl;
    u32 dlLen;
} mk_shp;

typedef struct {
    mk_name name;
    u8 sbcType, scalingRule, texMtxMode;
    int numNode, numMat, numShp;
    u8 firstUnusedMtxStackID;
    float posScale, invPosScale;
    u16 numVertex, numPolygon, numTriangle, numQuad;
    float box[6];
    float boxPosScale;
    const u8 *sbc;
    u32 sbcLen;
    mk_node *nodes;
    mk_mat *mats;
    mk_shp *shps;
    int has_evp;
} mk_model;

/* Animation kinds share one header; each kind's payload is decoded lazily at
 * evaluation time straight from the file bytes, the way the runtime does. */
enum { MK_ANM_JNT, MK_ANM_SRT, MK_ANM_PAT, MK_ANM_MAT, MK_ANM_VIS, MK_ANM_KINDS };
extern const char *const mk_anm_kind_names[MK_ANM_KINDS];
typedef struct {
    int kind;
    mk_name name;
    const u8 *base;      /* the NNSG3dRes*Anm struct */
    size_t avail;
    int numFrame;
    u32 flag;            /* interpolation option bits */
    int numNode;         /* JNT, VIS */
    mk_dict dict;        /* SRT, PAT, MAT: material name -> track */
    int texMtxMode;      /* SRT */
} mk_anim;

/* A loaded G3D file: any of the seven kinds, possibly with several blocks. */
typedef struct {
    u8 *bytes;           /* owned copy */
    size_t len;
    char magic[5];
    int nmodel;
    mk_model *models;
    mk_texset tex;       /* TEX0 if present */
    int has_tex;
    int nanim;
    mk_anim *anims;
} mk_g3d;
int mk_g3d_load(const u8 *d, size_t n, mk_g3d *out, char *err, size_t errcap);
void mk_g3d_free(mk_g3d *g);
int mk_g3d_sniff(const u8 *d, size_t n);   /* 1 when d is a G3D file */
int mk_g3d_embedded(const u8 *d, size_t n, size_t *off, size_t *len);

/* Bind a model's materials to texture/palette entries by name, as
 * NNS_G3dBindMdlSet does. Returns how many materials found their texture. */
int mk_bind_textures(mk_model *m, const mk_texset *ts);

/* Texture decode to RGBA8 (w*h*4), with the given palette or NULL. */
u8 *mk_tex_decode(const mk_tex *t, const mk_pal *p);
static inline void rgb555(u16 c, u8 *o)
{
    int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
    o[0] = (u8)(r << 3 | r >> 2);
    o[1] = (u8)(g << 3 | g >> 2);
    o[2] = (u8)(b << 3 | b >> 2);
}

/* ------------------------------------------------------------- animation */
typedef struct {
    int flag;            /* MK_JNT_* */
    float t[3];
    float r[9];
    float s[3], invs[3];
} mk_jnt_result;
enum { MK_JNT_TRANS_ZERO = 1, MK_JNT_ROT_ZERO = 2, MK_JNT_SCALE_ONE = 4 };
/* Fills from the animation; returns 0 when this node has no track (the caller
 * then uses the model's own SRT). */
int mk_anim_jnt(const mk_anim *a, const mk_model *m, int node, float frame, mk_jnt_result *r);
/* Per-material results: these patch the material state the SBC MAT command
 * would send. Return 0 when the material is untouched by the animation. */
typedef struct {
    int has_srt;
    float scaleS, scaleT, sinR, cosR, transS, transT;
    int has_pat;
    mk_name texName, palName;
    int pat_has_pal;
    int has_col;
    u16 diff, amb, spec, emi;
    u8 alpha;
} mk_mat_result;
int mk_anim_mat(const mk_anim *a, const char *matName, int frame, mk_mat_result *r);
int mk_anim_vis(const mk_anim *a, int node, int frame, int *visible);
/* Which nodes a joint animation drives, for the exporter. */
int mk_anim_jnt_node(const mk_anim *a, int dataIdx);

/* ------------------------------------------------------------- render */
/* A render scene: a model, the texset it draws with, and the animations
 * applied at one frame. */
typedef struct {
    const mk_model *mdl;
    const mk_texset *tex;
    const mk_anim *anm[MK_ANM_KINDS];
    float frame[MK_ANM_KINDS];
    /* lights (DS LIGHT_VECTOR/LIGHT_COLOR) in view space */
    float lightDir[4][3];
    u16 lightColor[4];
    int lightOn[4];
    mat4 view;           /* camera; the model root is identity */
    int drawHidden;      /* export: also draw invisible nodes and alpha-0 materials */
} mk_scene;
void mk_scene_init(mk_scene *s, const mk_model *m, const mk_texset *t);

/* What the GX emulator produces: polygons in view space with their state,
 * and (for export) each vertex's file-space data and its matrix provenance. */
#define MK_MAX_INFL 8
typedef struct {
    int n;
    s16 node[MK_MAX_INFL];   /* -1 = model root */
    float w[MK_MAX_INFL];
    mat4 off[MK_MAX_INFL];   /* matrix = sum w * World(node) * off */
} mk_prov;
typedef struct {
    float pos[3];        /* view space */
    float nrm[3];        /* view space, 0 when none */
    float col[4];        /* 0..1 after lighting */
    float uv[2];         /* texels after the texture matrix */
    /* export-side raw data */
    float fpos[3];       /* as the display list gave it (times posScale) */
    float fnrm[3];
    float fuv[2];        /* before the texture matrix */
    float fcol[3];       /* COLOR command colour, before lighting */
    int has_nrm, has_col, has_uv;
    int col_last;        /* a COLOR command followed the last NORMAL: it set the colour */
    int prov;            /* index into mk_drawlist.provs */
} mk_vtx;
typedef struct {
    int mat;             /* model material index */
    int shp;
    int node;            /* current node when the SHP ran */
    u32 polyAttr, texParam, plttBase;
    int tex, pal;        /* texset indices or -1 */
    float texMtx[6];     /* the 2x3 affine actually applied, for export */
    int nvtx;            /* 3 */
    mk_vtx v[3];
} mk_poly;
typedef struct {
    int npoly, cap;
    mk_poly *polys;
    int nprov, provcap;
    mk_prov *provs;
    mat4 *world;         /* per node world matrix at this frame */
    mat4 *local;         /* per node: the joint matrix its NODEDESC multiplied in */
    mat4 *sscTC, *sscRS; /* local = sscTC * sscRS: translation (with Maya segment
                          * scale compensation) and rotation*scale */
    int *visible;        /* per node */
    int nnode;
    /* per-material state at this frame (for export) */
    mk_mat *matState;
} mk_drawlist;
void mk_render_model(const mk_scene *s, mk_drawlist *out);
void mk_billboard(const mat4 *viewSpace, int yOnly, mat4 *out);
/* Node parents (and billboard modes, 1 BB / 2 BBY) from the SBC. */
int mk_sbc_parents(const mk_model *m, int *parent, int *billboard);
int mk_sbc_scan(const mk_model *m, int *parent, int *billboard, int *inheritBillboard, int *segmentScale);
void mk_drawlist_free(mk_drawlist *d);

/* Software rasterizer: a DS-faithful enough picture into an RGBA buffer. */
typedef struct {
    int w, h;
    u8 *rgba;
    float *depth;
    u32 clear;
    int wire, nolight, notex;
    /* decoded texture cache, keyed (tex,pal) */
    int ncache;
    struct mk_texcache { int tex, pal; int w, h; u8 *px; } *cache;
} mk_raster;
void mk_raster_init(mk_raster *r, int w, int h);
void mk_raster_free(mk_raster *r);
void mk_raster_clear(mk_raster *r);
void mk_raster_draw(mk_raster *r, const mk_drawlist *d, const mk_texset *ts, const mat4 *proj);
void mk_raster_line(mk_raster *r, const mat4 *proj, const float a[3], const float b[3], u32 rgba);

/* Fit a camera to the drawlist's bounds; yaw/pitch in radians, dist scale. */
void mk_fit_camera(const mk_drawlist *d, float yaw, float pitch, float zoom, float aspect,
                   mat4 *view, mat4 *proj, float center[3], float *radius);

/* ------------------------------------------------------------- sources */
/* SOURCE strings (mk_main.c): file | file.narc:N | game.nds:path[:N]. */
typedef struct {
    u8 *data;
    size_t len;
    char label[512];
} mk_src;
int mk_src_load(const char *spec, mk_src *out, char *err, size_t errcap);
/* A member as G3D bytes (expanded, unwrapped from a map container); NULL when
 * it holds none. *own is freed by the caller. */
const u8 *mk_member_g3d(const u8 *m, size_t ml, size_t *outn, u8 **own);
/* -t SOURCE: a TEX0 file, or the archive member naming most of m's textures. */
int mk_texset_pick(const char *spec, mk_model *m, mk_g3d *out, int *member, char *err, size_t errcap);
void mk_text(u8 *rgba, int w, int h, int x, int y, int scale, u32 color, const char *t);

/* ------------------------------------------------------------- export/import */
typedef struct {
    const mk_g3d *mdlFile;
    int model;
    const mk_texset *tex;
    int nanim;
    const mk_anim **anims;
    float fps;
    int binary;          /* .glb */
} mk_export_opts;
int mk_export_gltf(const mk_export_opts *o, const char *path, char *err, size_t errcap);

typedef struct {
    const char *gltfPath;
    const char *outModel;    /* .nsbmd (with TEX0 embedded unless outTex) */
    const char *outTex;      /* optional separate .nsbtx */
    const char *outAnimDir;  /* directory for .nsbca/.nsbta/.nsbtp/.nsbma/.nsbva */
    const char *modelName;
    float fps;
    int texFormat;           /* force a format, 0 = auto */
    int quiet;               /* no progress lines on stdout */
} mk_import_opts;
int mk_import_gltf(const mk_import_opts *o, char *err, size_t errcap);

/* Dictionary writer (Patricia tree as NNS_G3dGetResDictIdxByName walks it). */
void mk_dict_write(mk_buf *b, int count, const char *const *names, int unit, const u8 *data);

#endif
