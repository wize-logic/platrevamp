/*
 * pc_map_lamps.c -- the map's lamps, named by their materials
 * (pc_map_lamps.h).
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nitro.h>
#include <nnsys.h>

#include "pc_map_lamps.h"
#include "pc_gpu3d.h"

static int s_trace = -1;

/*
 * The names that make a material a lamp: a token found in the name after
 * its case is dropped and the chunk's own _lmNN variant suffix is cut.
 * "lamp" and "light" are the obvious ones; a town's street lamp is under
 * the name of the object it was modelled as (Jubilife's is c1_o02, the
 * same name its prop carries), which only the trace finds. A token
 * beginning "dun" is a cave's light, on at every hour. PC_LAMPS=path
 * appends rows, one `<token> <kind>` per line (kind 1 by night, 2 always),
 * for a package whose names this list does not know.
 */
struct lamp_token {
    char token[NNS_G3D_RESNAME_SIZE + 1];
    int kind;
};

/* Kind 1 is a lamp on a post (a pool on the ground), 2 a cave's light at
 * every hour, 3 a lit window or door (a smaller glow on its own wall). The
 * rows below "lamp"/"light" are what pc/lamps_survey.py's atlas found the
 * game drawing as bright by night as by day across every town, 2026-09-14;
 * the survey's generic Maya names (lambertN, single letters) are left out,
 * since a token that short would tag every model that reused it. The
 * highest kind among the tokens a name holds wins, so a door "light_a" is
 * a window and not a street lamp. */
static const struct lamp_token kOwn[] = {
    { "lamp",       1 },
    { "light",      1 },   /* c2_light_a, c5_light: Canalave's, Hearthome's */
    { "dun_light",  2 },
    { "c1_o02b",    1 },   /* Jubilife's street lamp, the bulb */
    { "h_mado",     3 },   /* a house window, every town */
    { "c1_b01_4",   3 },   /* Eterna's lit house front */
    { "c1_b03_3",   3 },   /* Jubilife's tall building, the windows */
    { "c1_s01_c",   3 },   /* Jubilife's shop front */
    { "gate_2",     3 },   /* Hearthome's gate */
    { "bf_shop1",   3 },   /* the Frontier's shop */
    { "bf_zou",     3 },
    { "gym_door00", 3 },
    { "pc_door",    3 },   /* the Center's door */
    { "light_a",    3 },   /* the Center's door light */
    /* Water, kind 4, by the whole name (a token beginning '=' must be the
     * name itself, the _lmNN suffix cut): "sea" alone would take the
     * seaside and the searock with it. */
    { "=sea",       4 },
    { "=lake",      4 },
    { "=lakep",     4 },
    { "=puddle",    4 },
    { "=puddle_b",  4 },
    { "=puddlep",   4 },
    { "=dun_sea",   4 },
    { "=asasea",    4 },
    { "=bf_lake",   4 },
    { "=bf_lakep",  4 },
    { "wfall",      4 },   /* the waterfall props */
    /* found with the catalog, 2026-10-04: Lake Acuity's own lake, and the
     * puddle variants the exact rows above missed (a cave's, the _x ones) */
    { "=l_lake",    4 },
    { "=lake_lake", 4 },
    { "=water",     4 },
    { "=water01",   4 },
    { "=water02",   4 },
    { "puddle",     4 },
    /* What the wind moves (the gl producer's PC_GPU3D_WIND): kind 5 a tree's
     * crown, 6 tall grass. Found with the atlas on Route 201, 2026-10-04: a
     * single tree is one material from root to crown (tree01, tree04_2), a
     * row of trees is two, the crowns (conttree_t) over the bases
     * (conttree_b, left still); ngrass is the flat lawn and nectgr the tall
     * grass a wild Pokemon hides in. */
    { "tree01",      5 },
    { "tree02",      5 },
    { "tree2_0",     5 },
    { "tree3_0",     5 },
    { "tree04",      5 },
    { "tree_sbt",    5 },
    { "bf_tree",     5 },
    { "g1_tree",     5 },
    { "conttree_t",  5 },
    { "conttree2_t", 5 },
    { "=conttree",   5 },
    { "nectgr",      6 },
};

#define TOKENS_MAX 128
static struct lamp_token s_tokens[TOKENS_MAX];
static int s_ntokens = -1;

static void tokens_load(void)
{
    const char *path = getenv("PC_LAMPS");
    const char *tr = getenv("PC_LAMPS_TRACE");
    size_t i;

    s_ntokens = 0;
    s_trace = tr != NULL && tr[0] != '\0' && tr[0] != '0' ? atoi(tr) : 0;
    for (i = 0; i < sizeof kOwn / sizeof kOwn[0]; i++) {
        s_tokens[s_ntokens++] = kOwn[i];
    }
    if (path != NULL && path[0] != '\0') {
        FILE *f = fopen(path, "r");
        char line[128];
        int added = 0;

        if (f == NULL) {
            fprintf(stderr, "pc-lamps: PC_LAMPS=%s cannot be opened; the"
                            " built-in names stand\n", path);
            return;
        }
        while (fgets(line, sizeof line, f) != NULL && s_ntokens < TOKENS_MAX) {
            struct lamp_token r;

            if (line[0] == '#' || line[0] == '\n') {
                continue;
            }
            if (sscanf(line, "%16s %d", r.token, &r.kind) != 2
                || r.kind < 1 || r.kind > 6) {
                fprintf(stderr, "pc-lamps: PC_LAMPS row not understood: %s",
                        line);
                continue;
            }
            for (i = 0; r.token[i] != '\0'; i++) {
                r.token[i] = (char)tolower((unsigned char)r.token[i]);
            }
            s_tokens[s_ntokens++] = r;
            added++;
        }
        fclose(f);
        fprintf(stderr, "pc-lamps: %d name(s) from PC_LAMPS beside the %d"
                        " built in\n", added, (int)(sizeof kOwn / sizeof kOwn[0]));
    }
}

/* The kind a material's name makes it: 0 none, 1 lit by night, 2 always. */
static int lamp_kind(const char *name)
{
    char n[NNS_G3D_RESNAME_SIZE + 1];
    char *lm;
    int i, kind = 0;

    if (s_ntokens < 0) {
        tokens_load();
    }
    for (i = 0; i < NNS_G3D_RESNAME_SIZE; i++) {
        n[i] = name[i] != '\0' ? (char)tolower((unsigned char)name[i]) : '\0';
    }
    n[NNS_G3D_RESNAME_SIZE] = '\0';
    /* the chunk's variant suffix: _lm and digits at the end */
    lm = strstr(n, "_lm");
    if (lm != NULL && lm[3] >= '0' && lm[3] <= '9') {
        *lm = '\0';
    }
    for (i = 0; i < s_ntokens; i++) {
        const char *tok = s_tokens[i].token;
        int hit = tok[0] == '=' ? strcmp(n, tok + 1) == 0
                                : strstr(n, tok) != NULL;

        if (hit && s_tokens[i].kind > kind) {
            kind = s_tokens[i].kind;
        }
    }
    return kind;
}

/* THE ATLAS (PC_LAMPS_VIEW=2): every material the field draws gets an
 * index of its own instead of a kind, printed once with its name, and the
 * producer writes the index into the picture in place of the colour -- so
 * a script can read off which material sits where on the screen, and how
 * bright the game itself draws it by night against by day, which is what
 * makes a lamp a lamp. The index is the polygon's, so the pools are off. */
static int s_atlas = -1;
static char s_atlas_names[254][NNS_G3D_RESNAME_SIZE + 1];
static int s_atlas_n;

static int atlas_index(const char *name)
{
    int i;

    for (i = 0; i < s_atlas_n; i++) {
        if (strncmp(s_atlas_names[i], name, NNS_G3D_RESNAME_SIZE) == 0) {
            return i + 1;
        }
    }
    if (s_atlas_n == 254) {
        return 0;
    }
    memcpy(s_atlas_names[s_atlas_n], name, NNS_G3D_RESNAME_SIZE);
    s_atlas_names[s_atlas_n][NNS_G3D_RESNAME_SIZE] = '\0';
    s_atlas_n++;
    fprintf(stderr, "pc-lamps: atlas %d %.16s\n", s_atlas_n, name);
    return s_atlas_n;
}

static void lamp_trace(const NNSG3dResName *nm, int kind)
{
    static char seen[256][NNS_G3D_RESNAME_SIZE + 1];
    static int nseen;
    int i;

    for (i = 0; i < nseen; i++) {
        if (strncmp(seen[i], nm->name, NNS_G3D_RESNAME_SIZE) == 0) {
            return;
        }
    }
    if (nseen == 256) {
        return;
    }
    memcpy(seen[nseen], nm->name, NNS_G3D_RESNAME_SIZE);
    seen[nseen][NNS_G3D_RESNAME_SIZE] = '\0';
    nseen++;
    fprintf(stderr, "pc-lamps: material %.16s is %s\n", nm->name,
            kind == 6 ? "tall grass" : kind == 5 ? "a tree's crown"
            : kind == 4 ? "water" : kind == 3 ? "a lit window"
            : kind == 2 ? "a light at every hour"
            : kind == 1 ? "a lamp lit by night" : "not a lamp");
}

static int name_kind(const NNSG3dResName *nm);

static void lamp_cb(NNSG3dRS *rs)
{
    const NNSG3dResName *nm;
    int kind;

    if (rs->pResMat == NULL) {
        return;
    }
    nm = NNS_G3dGetResNameByIdx(&rs->pResMat->dict, rs->currentMat);
    kind = name_kind(nm);
    if (s_trace && !s_atlas && (s_trace > 1 || kind != 0)) {
        lamp_trace(nm, kind);
    }
    pc_gpu3d_lamp_material(kind);
}

static int name_kind(const NNSG3dResName *nm)
{
    if (s_ntokens < 0) {
        tokens_load();                  /* and the trace level with it */
    }
    if (s_atlas < 0) {
        const char *av = getenv("PC_LAMPS_VIEW");

        s_atlas = av != NULL && atoi(av) == 2;
    }
    if (s_atlas) {
        return atlas_index(nm->name);
    }
    return lamp_kind(nm->name);
}

void pc_map_lamps_material(const NNSG3dResMdl *model, int matID)
{
    const NNSG3dResName *nm;
    int kind;

    if (model == NULL) {
        pc_gpu3d_lamp_hold(0);
        return;
    }
    nm = NNS_G3dGetResNameByIdx(&NNS_G3dGetMat(model)->dict, (u32)matID);
    kind = name_kind(nm);
    if (s_trace && (s_trace > 1 || kind != 0)) {
        lamp_trace(nm, kind);
    }
    pc_gpu3d_lamp_hold(kind);
}

void pc_map_lamps_watch(NNSG3dRenderObj *renderObj)
{
    NNS_G3dRenderObjSetCallBack(renderObj, lamp_cb, NULL, NNS_G3D_SBC_MAT,
                                NNS_G3D_SBC_CALLBACK_TIMING_C);
}
