/*
 * xy.h -- Pokemon X/Y battle models out of the player's own cartridge, in C.
 *
 * The dev pipeline is two Python tools: pokex's `tools/pkmodel.py export`
 * (the cartridge's model archive to glTF) and `mmo/tools/portxymodel.py` (that
 * glTF to Gen 4 budgets, through modelkit). A player has neither, and the
 * models are the cartridge's and cannot ship, so this library is the same
 * pipeline in C, run by the launcher on the player's machine (battle3dcompose)
 * and by `xyport` on a developer's.
 *
 * Its reading half reproduces what pkmodel's glTF export holds -- the same
 * bones, the same vertex arrays in the same order, the same materials,
 * decoded textures and sampled animations -- and was checked against the
 * Python export species by species; tests/xymodel_test.sh holds the whole
 * pipeline to the DS's limits on the species that once broke them.
 *
 * SDL-free, stdio and malloc only. Builds -m32 and native.
 */
#ifndef MMO_XY_H
#define MMO_XY_H

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------- cartridge */

/* A decrypted ("NoCrypto") X or Y image: CCI (.3ds/.cci) or CXI. The RomFS is
 * read in place, file by file; nothing is unpacked to disk. */
typedef struct xy_rom xy_rom;

xy_rom *xy_rom_open(const char *path, char *err, size_t ec);
void xy_rom_close(xy_rom *r);
/* "X" or "Y" from the title ID, or NULL when it is neither. */
const char *xy_rom_game(const xy_rom *r);
/* A RomFS file ("a/0/0/7") whole into malloc'd memory; NULL if absent. */
uint8_t *xy_rom_read(xy_rom *r, const char *path, size_t *len);

/* ---------------------------------------------------------------- archive */

/* The Pokemon model GARC (RomFS a/0/0/7): entry 0 is one record per species
 * (first model, form count, flags), then 8 LZ11-compressed entries per model
 * (pkmodel/archive.py). */
typedef struct xy_archive xy_archive;

xy_archive *xy_archive_open(xy_rom *r, char *err, size_t ec);
void xy_archive_close(xy_archive *a);
int xy_archive_models(const xy_archive *a);
/* The model index of a species' form, or -1 (pkmodel archive.find). */
int xy_archive_model_of(const xy_archive *a, int dex, int form);
/* Entry `slot` (0..7) of model `model`, decompressed; NULL if empty. */
uint8_t *xy_archive_entry(xy_archive *a, int model, int slot, size_t *len);

/* ------------------------------------------------------------------ scene */

#define XY_NAME 64

typedef struct {
    char name[XY_NAME];
    int parent;                 /* -1: a root */
    float t[3], r[3], s[3];     /* translation, Euler XYZ radians, scale */
    uint32_t flags;
} xy_bone;

/* One mesh primitive, exactly as pkmodel's glTF export writes it: positions
 * in model space (rigid and unskinned sub-meshes already moved out of bone
 * space), every vertex bound (joints index scene bones), a triangle list. */
typedef struct {
    char name[XY_NAME];         /* the glTF mesh name, "<material>_<mesh>_<sub>" */
    char node[XY_NAME];         /* mesh node (visibility group) name, "" if none */
    int material;
    int nv, ni;
    float *pos, *nrm, *uv0, *col;   /* nv*3, nv*3, nv*2, nv*4; nrm/uv0/col may be NULL */
    uint16_t *joints;           /* nv*4 */
    float *weights;             /* nv*4 */
    uint32_t *idx;              /* ni */
} xy_part;

typedef struct {
    float scale[2], rotation, translation[2];
} xy_coord;

typedef struct {
    char name[XY_NAME];
    char tex[3][XY_NAME];       /* "" when the unit has none */
    xy_coord coord[3];
    int wrap[3][2];             /* GL wrap enums: 10497 repeat, 33071 clamp, 33648 mirror */
    int alphaMode;              /* 0 opaque, 1 mask, 2 blend (the glTF export's) */
    float alphaCutoff;
    int doubleSided;
} xy_material;

typedef struct {
    char name[XY_NAME];
    int w, h;
    uint8_t *rgba;              /* w*h*4, decoded as the export's PNG holds it */
} xy_texture;

typedef struct {
    int present;                /* a track for this bone */
    float *t, *r, *s;           /* (frames+1)*3, (frames+1)*4 quaternion xyzw, (frames+1)*3 */
} xy_track;

typedef struct {
    char name[XY_NAME];         /* "ba10_waitA01", as the export names it */
    char kind[16];              /* "battle", "amie", "face" */
    int slot;
    int frames;                 /* samples are 0..frames, at 30 per second */
    xy_track *bones;            /* one per scene bone */
    /* mesh-node visibility, per node in scene order: (frames+1) of 0/1, NULL
     * when the clip leaves the node alone */
    uint8_t **visible;
    /* UV translation of texture unit 0, per material: (frames+1)*2, NULL when
     * the clip has none for it */
    float **uv0;
} xy_anim;

typedef struct {
    char name[XY_NAME];         /* "pm0025_00" */
    int dex, form;
    xy_bone *bones;
    int nbones;
    xy_part *parts;
    int nparts;
    xy_material *mats;
    int nmats;
    xy_texture *texs;
    int ntexs;
    char (*nodes)[XY_NAME];     /* mesh nodes (visibility groups) */
    uint8_t *nodeVisible;
    int nnodes;
    xy_anim *anims;
    int nanims;
} xy_scene;

/* A model and its battle (PB) and Pokemon-Amie (PK) animations, as
 * `pkmodel.load(archive, model)` gives them (shiny 0: the normal textures).
 * Face (PF) clips are not read. NULL with the reason in `err`. */
xy_scene *xy_scene_load(xy_archive *a, int model, int shiny, char *err, size_t ec);
void xy_scene_free(xy_scene *s);

/* Bone `i`'s local and world matrices at rest (column-major 4x4, as the
 * export's node TRS gives them), and Euler XYZ to a quaternion (xyzw) the way
 * pkmodel's model.euler_to_quat does. */
void xy_bone_local(const xy_bone *b, float m[16]);
void xy_scene_world(const xy_scene *s, float *world /* nbones*16 */);
void xy_euler_to_quat(const float r[3], float q[4]);

/* The developer's way in: a scene from pkmodel's own glTF export of a model
 * (`pkmodel.py export N -o N.glb`), so the converter can be run on exactly
 * what the Python one reads. NULL with the reason in `err`. */
xy_scene *xy_scene_from_glb(const char *path, char *err, size_t ec);

/* -------------------------------------------------------------- converter */

typedef struct {
    int tris;                   /* triangle budget (900) */
    int texels;                 /* texture budget (32768) */
    const char *texfmt;         /* modelkit format name ("pal256") */
    float height;               /* rest height in game units; 0: 1 m = 16 */
} xy_budget;

/* One species into `dir`/battle3d/<dex>.nsbmd, .fit and the role clips
 * (portxymodel.py --species, through modelkit's importer); a `form` past the
 * first is <dex>-<form>.*, numbered as the client numbers it. 0, or -1 with
 * the reason in `err`. */
int xy_convert_battle(const xy_scene *s, int dex, int form, const xy_budget *b, const char *dir, char *err, size_t ec);

/* ---------------------------------------------------------------- compose */

/* What the battle package is built with. Bumped whenever the pipeline would
 * write different files, so a package made by an older one is made again. */
#define XY_COMPOSE_VERSION 2

typedef void (*xy_note_fn)(void *ctx, const char *line);

/* Every species from `firstDex` to `lastDex` (form 0) of the cartridge at
 * `rom` into the package directory `pkg`: battle3d/<dex>.* per species
 * xy_convert_battle wrote, a mod.toml and an empty-content digest if the
 * package has none yet, and battle3d/stamp naming the cartridge, range,
 * budgets and XY_COMPOSE_VERSION. A species that cannot be converted is noted
 * and skipped. `note` (may be NULL) gets a line of progress. 0, or -1 with the
 * reason in `err` when nothing could be made. */
int xy_compose_battle_package(const char *rom, const char *pkg, int firstDex, int lastDex, const xy_budget *b,
                              xy_note_fn note, void *ctx, char *err, size_t ec);
/* 1 when `pkg` already holds what xy_compose_battle_package would write for
 * this cartridge, range and budgets. */
int xy_compose_current(const char *rom, const char *pkg, int firstDex, int lastDex, const xy_budget *b);

#endif
