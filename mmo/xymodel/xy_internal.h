/*
 * xy_internal.h -- the pieces of the X/Y reader the library's own files share
 * and xy.h does not show: raw RomFS access, LZ11, Game Freak pack containers,
 * the archive's model table, and the GF motion decoder with the clip slot
 * plan of pkmodel's pack_anims.
 */
#ifndef MMO_XY_INTERNAL_H
#define MMO_XY_INTERNAL_H

#include "xy.h"

/* ------------------------------------------------------------- cartridge */

/* Where RomFS file `path` lies in the image (absolute byte offset, length).
 * 0, or -1 when there is no such file. */
int xy_rom_locate(xy_rom *r, const char *path, uint64_t *off, uint64_t *size);
/* `n` bytes at absolute image offset `off`. 0, or -1 on a short read. */
int xy_rom_pread(xy_rom *r, uint64_t off, void *buf, size_t n);

/* ------------------------------------------------------------------ LZ11 */

/* Decompresses an LZ11 stream (first byte 0x11) the way pokex's
 * banner.lz11_decompress does, including its quirk of finishing the last
 * back-reference past the declared size: the result can be a few bytes longer
 * than the header says. NULL when the stream is not LZ11 or runs off its end
 * or behind the start of the output. */
uint8_t *xy_lz11_decompress(const uint8_t *src, size_t n, size_t *outlen);

/* ------------------------------------------------------------------ packs */

/* A file inside some larger buffer; the bytes are not owned. */
typedef struct {
    const uint8_t *p;
    size_t n;
} xy_blob;

/* A Game Freak pack container ("PC", "PT", "PB", "PK", "PF"): container.py's
 * Pack.parse. files[i] points into the parsed buffer, so the buffer must
 * outlive the pack; an empty slot has n == 0. */
typedef struct {
    char magic[3];              /* the two magic letters, NUL-terminated */
    int count;
    xy_blob *files;             /* count entries, malloc'd */
    xy_blob trailing;           /* bytes after the end offset */
} xy_pack;

/* container.py's is_pack: two capital letters, a count, offsets that rise,
 * start after the table and stay inside the buffer. */
int xy_is_pack(const uint8_t *p, size_t n);
/* 0, or -1 (and nothing to free) when `p` is not a pack. */
int xy_pack_parse(const uint8_t *p, size_t n, xy_pack *out);
void xy_pack_free(xy_pack *pk);

/* ---------------------------------------------------------------- archive */

/* archive.py's model_info: the species and form a model belongs to, from
 * the species table in entry 0 (dex 0 for models no species claims). */
typedef struct {
    int dex, form, flags;
} xy_model_info;

const xy_model_info *xy_archive_info(const xy_archive *a, int model);
/* The GARC entry number of a model's slot (archive.py entry_index). */
int xy_archive_entry_index(int model, int slot);

/* ----------------------------------------------------------------- motion */

/* A GF motion pack (sub-file 0 of a PB or PK pack) decoded the way
 * motion.py's MotionPack.parse does: the motion skeleton and every motion
 * slot, with the key frame tracks resolved. Owns copies of what it needs, so
 * the source bytes may go once it is parsed. */
typedef struct xy_motion_pack xy_motion_pack;

xy_motion_pack *xy_motion_pack_parse(const uint8_t *p, size_t n, char *err, size_t ec);
void xy_motion_pack_free(xy_motion_pack *mp);
/* Whether the pack has a motion in `slot` (1-based, as in the pack). */
int xy_motion_pack_has(const xy_motion_pack *mp, int slot);
/* The motion skeleton's bone count and names ("Origin" first). */
int xy_motion_pack_bones(const xy_motion_pack *mp);
const char *xy_motion_pack_bone(const xy_motion_pack *mp, int i);

/* model.py's motion_to_anim: sets out->name, kind, slot and frames (the
 * motion's frame count) and fills out->bones with one track per scene bone,
 * matched by name. A track is present when the motion animates any vector of
 * that bone; its elements the motion leaves alone hold the scene bone's rest
 * value. Samples are 0..frames, the rotation as Euler XYZ sampled per
 * element and only then turned into a quaternion (xyzw), with no hemisphere
 * correction (pkmodel applies that only when it writes glTF; see
 * xy_quat_hemisphere). Every value is computed in double and rounded to float
 * once, as numpy's float32 arrays hold them.
 *
 * With mp NULL or no motion in `slot` the clip has no bone tracks and 0
 * frames (pack_anims' Animation(label, 0, ...)). out->visible and out->uv0
 * are set NULL; the BCH visibility and UV tracks are the scene assembler's.
 * A BCH can then lengthen the clip (apply_bch_anim raises frames) while the
 * bone tracks keep frames+1 samples of the motion: pkmodel keeps them at
 * that length too, so a caller that raises out->frames must keep the
 * tracks' own length (the frames this call set) before it does.
 *
 * out->bones is calloc'd (NULL when the scene has no bones); each present
 * track's t, r and s are separate mallocs; xy_anim_free_tracks frees them.
 * 0, or -1 on allocation failure. */
int xy_motion_to_anim(const xy_scene *s, const xy_motion_pack *mp, int slot,
                      const char *name, const char *kind, xy_anim *out);
void xy_anim_free_tracks(xy_anim *a, int nbones);

/* What glTF export does to rotation samples before writing them: each
 * quaternion whose dot product with the previous one (already corrected) is
 * negative is negated. q is n quaternions, xyzw. */
void xy_quat_hemisphere(float *q, int n);

/* --------------------------------------------------------------- slot plan */

/* One clip of a PB or PK pack, in the order model.py's pack_anims makes them
 * (sorted by slot). */
typedef struct {
    int slot;                   /* 1-based: the motion slot, and BCH group slot-1 */
    char name[XY_NAME];         /* the fallback label: BATTLE_SLOTS / AMIE_SLOTS
                                 * or "<kind>_extraNN" */
    int motion;                 /* the motion pack has this slot */
    int nbch;                   /* BCH files of the clip, in pack order */
    xy_blob bch[4];
} xy_anim_slot;

/* The clips of a PB (kind "battle") or PK (kind "amie") pack. The pack's
 * files are G = (count - 2) / 4 groups of four BCH slots from file 2 on; a
 * clip exists for every motion in the motion pack (sub-file 0, passed parsed
 * as mp, may be NULL) and every group index with a BCH ("BCH\0") file.
 *
 * pack_anims then names the clip after the last visibility or material
 * animation in its BCHs (visibility animations of each BCH first, then
 * material ones, BCHs in order), with a leading "pm<digits>_<digits>_"
 * stripped, and only falls back to `name` when the BCHs have none; that
 * renaming needs BCH parsing and is the caller's. The clip is then
 * xy_motion_to_anim(scene, mp, slot, label, kind) followed by the BCHs'
 * apply_bch_anim.
 *
 * *out is malloc'd (NULL when there are none); returns the count, or -1 on
 * allocation failure. */
int xy_pack_anim_slots(const xy_pack *pk, const char *kind, const xy_motion_pack *mp,
                       xy_anim_slot **out);

/* ==================================================================== BCH
 * xy_bch.c: what pkmodel's bch.py and h3d.py read out of the BCH (H3D)
 * files of a Pokemon model -- the first model's skeleton, meshes, materials
 * and mesh nodes, the textures, and the visibility and material animations
 * -- plus the PICA200 decoding model.py and textures.py do on top of them.
 * xy_scene.c assembles these into an xy_scene. */

/* ------------------------------------------------------------------ PICA */

/* A PICA200 command as pica.parse splits a buffer: a consecutive-register
 * write comes out as one command per register. Parameter 0 is p0, the rest
 * follow in `more` (np - 1 of them). */
typedef struct {
    int reg;
    int index;                  /* word index of the first parameter */
    int np;
    uint32_t p0;
    const uint32_t *more;
} xy_pica_cmd;

/* The commands of `n` words; *out is malloc'd. Returns the count, -1 on
 * allocation failure. */
int xy_pica_parse(const uint32_t *w, int n, xy_pica_cmd **out);

/* The float uniforms pica.Uniforms().run(cmds, index_reg) leaves set. */
typedef struct {
    uint8_t set[256];
    float v[256][4];
} xy_pica_uniforms;

void xy_pica_uniforms_run(xy_pica_uniforms *u, const xy_pica_cmd *c, int n, int index_reg);
float xy_float24(uint32_t v);

/* --------------------------------------------------------------- the file */

#define XY_H3D_ATTRS 16

/* One vertex attribute of a mesh's interleaved buffer (decode_mesh). */
typedef struct {
    int name;                   /* 0 position, 1 normal, 2 tangent, 3 color,
                                 * 4..6 texcoord, 7 bone index, 8 bone weight */
    int format;                 /* 0 s8, 1 u8, 2 s16, 3 f32 */
    int elements;
    float scale;
} xy_h3d_attr;

typedef struct {
    int skinning;               /* 1 smooth, else rigid or none */
    int nbones;                 /* BoneIndicesCount, at most 20 */
    uint16_t bones[20];
    int mode;                   /* PRIMITIVE_CONFIG >> 8: 1 a strip */
    int nidx;
    uint32_t *idx;              /* as stored, malloc'd; NULL when none */
} xy_h3d_submesh;

typedef struct {
    int material, node, key;    /* key: layer (bits 8-9) and priority */
    xy_h3d_attr attrs[XY_H3D_ATTRS];
    int nattrs;
    int fixed_name[XY_H3D_ATTRS];   /* fixed attributes, in order */
    float fixed[XY_H3D_ATTRS][4];
    int nfixed;
    int stride;
    float pos_offset[4];
    const uint8_t *vtx;         /* the vertex buffer, NULL when none */
    size_t vtx_len;             /* up to the next buffer the commands use */
    xy_h3d_submesh *subs;
    int nsubs;
} xy_h3d_mesh;

/* A material with what build_material reads from its fragment commands. */
typedef struct {
    char name[XY_NAME];
    char tex[3][XY_NAME];       /* "" when the name is null */
    xy_coord coord[3];
    int transform[3], mapping[3];
    int wrap[3][2];             /* H3D wrap modes: 0 clamp, 1 border, 2 repeat, 3 mirror */
    int alpha_test;             /* the test is on (build_material's alpha_test) */
    int alpha_func, alpha_ref;
    int blend;                  /* after the One/Zero rule */
    int cull;                   /* 0 none, 1 front, 2 back */
    int depth_write;
    int texcoord_source[3];
    int bump_mode, bump_texture;
} xy_h3d_material;

typedef struct {
    char name[XY_NAME];
    int format;                 /* pica.TEX_FORMATS index */
    int w, h;
    const uint8_t *data;        /* NULL when the commands point at none */
    size_t len;
} xy_h3d_texture;

/* A float curve (KeyFrameGroup): keys are frame, value, in and out slope. */
typedef struct {
    int interp;                 /* 0 step, 1 linear, 2 hermite */
    int nkeys;
    double (*keys)[4];
} xy_h3d_curve;

/* An animation element. Vector contents (float, vec2, vec3, rgba, texture)
 * have n slots, each absent (0), constant (1) or a curve (2); a boolean one
 * (visibility) has its value list. Other primitive types keep neither. */
typedef struct {
    char name[XY_NAME];
    int target, prim;
    int n;
    int slot[4];
    double cval[4];
    xy_h3d_curve curve[4];
    int is_bool;
    float bool_start;
    int nbool;
    uint8_t *bools;
} xy_h3d_elem;

typedef struct {
    char name[XY_NAME];
    int type, flags;
    float frames;
    int nelems;
    xy_h3d_elem *elems;
} xy_h3d_anim;

typedef struct xy_bch {
    uint8_t *data;              /* the relocated file; buffers point into it */
    size_t len;
    int bc;
    /* Models[0], when there is one */
    int has_model;
    char model_name[XY_NAME];
    xy_bone *bones;
    int nbones;
    xy_h3d_material *mats;
    int nmats;
    xy_h3d_mesh *meshes;
    int nmeshes;
    int has_nodes;              /* a MeshNodesTree */
    char (*nodes)[XY_NAME];
    int nnodes;
    uint8_t *node_vis;          /* MeshNodesVisibility, nvis of them */
    int nvis;
    xy_h3d_texture *texs;
    int ntexs;
    xy_h3d_anim *vis_anims, *mat_anims;
    int nvis_anims, nmat_anims;
} xy_bch;

/* bch.load of a BCH (the bytes are copied). NULL with the reason in err. */
xy_bch *xy_bch_load(const uint8_t *p, size_t n, char *err, size_t ec);
void xy_bch_free(xy_bch *b);

/* -------------------------------------------------------------- decoding */

/* vertex_arrays: `count` vertices of a mesh's buffer as floats, one array
 * per attribute name (out[name], count * elems[name], malloc'd; NULL when
 * the mesh has no such attribute). 0, or -1 on allocation failure. */
int xy_h3d_vertex_arrays(const xy_h3d_mesh *m, int count, float *out[XY_H3D_ATTRS],
                         int elems[XY_H3D_ATTRS]);
/* strip_to_list into `out` (room for 3 * (n - 2)); returns the index count. */
int xy_h3d_strip_to_list(const uint32_t *idx, int n, uint32_t *out);
/* KeyFrameGroup.value. */
double xy_h3d_curve_value(const xy_h3d_curve *c, double frame);
/* textures.decode: top-down RGBA, w*h*4 malloc'd; NULL for an unknown format,
 * a size that is not a multiple of 8, or data that runs short. */
uint8_t *xy_texture_decode(const uint8_t *data, size_t len, int w, int h, int fmt);

#endif
