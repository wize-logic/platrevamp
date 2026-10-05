/*
 * platrevamp_battle3d.c -- a battler drawn as a 3D model instead of its sprite.
 *
 * A battle's Pokemon are already 3D-engine polygons: PokemonSpriteManager draws
 * each one as a textured quad under NNS_G2dSetupSoftwareSpriteCamera's
 * orthographic camera (one unit a pixel, y down, larger z nearer), and nothing
 * else in a battle uses the 3D engine but the move particles. So a species with
 * a model in a package draws that model where its quad would go: the same
 * screen point, the same depth, the sprite's own scale, hidden when the sprite
 * is hidden, and its shadow left as it is.
 *
 * A model is a package's `battle3d/<species>.nsbmd` (an NSBMD with its own
 * TEX0, as `modelkit import` and mmo/tools/portxymodel.py write it); the first
 * package in PC_MODS order that has one wins. Its motions are optional NSBCA
 * files beside it, one per role (B3D_ROLE_*): `<species>.nsbca` loops as the
 * idle, and `<species>.<role>.nsbca` plays once when the battle does that --
 * the landing when the model first appears, the physical or special attack
 * when it uses a damaging or status move (by the move's class), the hit when
 * it flickers from damage, the faint when it faints (held on its last frame,
 * then faded out as the engine slides the sprite into the ground). They play at
 * the 30 frames a second they were made for, whatever the battle draws at. The battle's draw task arms this
 * around its one call (platrevamp_battle3d_arm), so every other screen that draws
 * mon sprites -- summary, Pokedex, contests -- keeps its sprites.
 *
 * Memory: the files and animation objects are host memory, not a DS heap, and
 * are dropped when a new sprite manager (a new battle) is first seen. Texture
 * and palette VRAM come from the battle's own linked managers
 * (G3DPipeline_Init), which the battle rebuilds each time, so they are never
 * freed here. A model that does not fit draws as its sprite.
 */

#include <nitro.h>
#include <nnsys.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/graphics.h"
#include "constants/narc.h"
#include "constants/battle/battle_controller.h"
#include "generated/genders.h"
#include "pokemon.h"
#include "pokemon_sprite.h"
#include "sprite.h"
#include "sprite_system.h"
#include "move_classes.h"
#include "move_table.h"
#include "struct_defs/move_animation.h"
#include "system.h"

#define B3D_MODELS 8
#define B3D_SLOTS  4

/* How big a model is drawn. The sprite it replaces already says how big the
 * species is -- a Wailord fills its 80x80 frame, a Budew sits small in it -- so
 * the model is fitted to the opaque box of the sprite's art (measured as the
 * sheet is buffered, platrevamp_battle3d_measure). The model's picture on screen
 * is taken as the ellipsoid inside its rest box, turned and tilted as drawn
 * (a box's corners overstate a round body), and scaled so its area is the
 * art's, times B3D_FILL percent -- but never past B3D_OVER percent of the art
 * either way, so a curled Onix and a stretched one both read their size. An
 * edge the art runs off (a back sprite under the text box, a Wailord past
 * both sides) is no estimate, only a floor: the model is at least that big. The box is
 * the one portxymodel.py writes into the model: its idle pose's, not the rest
 * pose's (X's rest poses stretch a coiled Onix out). A species whose sheet was
 * never seen uses the fallback height. */
#define B3D_FILL            100
#define B3D_OVER            120
#define B3D_FALLBACK_HEIGHT 56
/* Turned toward the other side, and tipped toward the camera so the top shows
 * the way the battle's painted sprites do. Angles in the DS's 65536 units. */
#define B3D_YAW_FRONT  (-0x1400)
#define B3D_YAW_BACK   (0x8000 - 0x1400)
#define B3D_PITCH      (0x0B00)

enum {
    B3D_ROLE_IDLE,
    B3D_ROLE_LAND,
    B3D_ROLE_PHYSICAL,
    B3D_ROLE_SPECIAL,
    B3D_ROLE_HIT,
    B3D_ROLE_FAINT,
    B3D_ROLES
};

static const char *const sRoleName[B3D_ROLES] = {
    "idle", "land", "physical", "special", "hit", "faint"
};

/* A role's variants -- X keeps two idles, three landings, two of each attack
 * -- are <species>.<role>.N.nsbca beside the first (the first idle is
 * <species>.nsbca, the first of any other role <species>.<role>.nsbca). An
 * attack or a landing plays one at random; the idle loops its first, with now
 * and then one loop of another, as X's battlers fidget. A clip is
 * role * B3D_VARIANTS + variant. */
#define B3D_VARIANTS 4
#define B3D_CLIPS (B3D_ROLES * B3D_VARIANTS)
#define B3D_FIDGET 4         /* one idle loop in this many is another variant */

typedef struct {
    int species;         /* 0: empty */
    int form;            /* the form asked for (the files may be the first's) */
    char stem[16];       /* the files read: "<species>" or "<species>-<form>" */
    int failed;          /* tried and could not be drawn: the sprite stays */
    void *mdlFile, *anmFile[B3D_CLIPS];
    int variants[B3D_ROLES];
    NNSG3dResMdl *mdl;
    NNSG3dResTex *tex;
    int fitKnown;
    float fit[2][4];     /* front/back picture: x0 x1 y0 y1, model units */
    int boundSlot;       /* whose VRAM its materials point at; -1 none */
} b3d_model;

/* WHERE A MODEL'S TEXTURES LIVE. Not in VRAM taken when the model is first
 * drawn: a battle's particle systems (a ball's burst, every move's effect)
 * save the frame VRAM managers' state when they start and put it back when
 * they end (particle_system.c), so anything allocated meanwhile -- a model
 * sent out under its own ball's burst -- is handed to the next effect, which
 * paints over it, a little more with every battle. Platinum reserves its
 * sprites' VRAM once at battle setup for the same reason
 * (BattleMain_InitParticleSystem); the battle reserves each battler's model
 * space right after it (platrevamp_battle3d_reserve), and a battler's model is
 * uploaded into its own space whenever the species there changes. A model is
 * at most the converter's budget: 32768 texels of 8 bits and 2136 bytes of
 * palettes (measured over all 713, 2026-10-04). */
#define B3D_TEX_BYTES  0x8000
#define B3D_PLTT_BYTES 0x900

typedef struct {
    NNSGfdTexKey tex;
    NNSGfdPlttKey pltt;
    int ok;              /* reserved this battle */
    void *holds;         /* the model whose textures it holds */
} b3d_vram;

typedef struct {
    b3d_model *model;
    NNSG3dRenderObj obj;
    NNSG3dAnmObj *anm[B3D_CLIPS];
    int role;            /* the role playing; -1 none */
    int clip;            /* the clip playing; -1 none */
    int pending;         /* a role an event asked for before the model was up */
    fx32 frame;
    u32 vblank;          /* when the frame was last advanced */
    int lift;            /* the sprite's blank rows under its feet */
    int fadeFrom;        /* the faint slide's first height, for the fade */
    int back;            /* seen from behind: the player's side */
    int said;            /* its fit has been logged */
} b3d_slot;

/* The X/Y look: every model outlined. The DS's own edge marking draws it --
 * a pixel whose polygon ID differs from the one beside it and behind it takes
 * its ID group's edge colour -- so the models get IDs of their own (group 1),
 * and while it is on, the quads and shadows still drawn as sprites take the
 * clear plane's ID (63), against which nothing is an edge. */
#define B3D_POLY_ID_BASE 8
#define B3D_CLEAR_ID     63
#define B3D_EDGE         GX_RGB(4, 3, 4)

typedef struct {
    int known;
    int w, h;            /* the art's opaque box, pixels */
    int cutW, cutH;      /* the art runs off the frame across / down */
} b3d_art;

/* A move animation's copies of a battler (BattleAnimScriptCmd_AddPokemonSprite):
 * OAM sprites that mirror the battler's sprite while the script moves, scales
 * and turns them -- Quick Attack's afterimages, a stat change's flash. They
 * are how a flat sprite was made to move; a model moves by its own motion
 * (the attack clip), so a model battler's copies show nothing: the patch
 * leaves their tiles clear instead of mirroring the battler's, and the script
 * moves empty sprites. And a script that hides the battler to let a copy
 * stand in for it would leave nothing on screen, so while a copy stands in,
 * the battler's model is drawn where the battler is, hidden or not. */
#define B3D_COPIES 5         /* BATTLE_ANIM_SCRIPT_MAX_POKEMON_SPRITES */

typedef struct {
    int battler;         /* -1: none */
    ManagedSprite *sprite;
    PokemonSprite *of;   /* the battler's own sprite */
} b3d_copy;

static b3d_copy s_copies[B3D_COPIES] = {{-1}, {-1}, {-1}, {-1}, {-1}};
/* The other kind of copy: a move animation that loads a battler into a
 * background layer to shake or turn it (LoadPokemonSpriteIntoBg) hides the
 * battler meanwhile. For a model battler the layer is loaded blank and the
 * battler here, which draw_copies draws as its model all the same. */
static PokemonSprite *s_bgStandIn[B3D_SLOTS];
static b3d_model s_models[B3D_MODELS];
static b3d_vram s_vram[B3D_SLOTS];
static int s_vramFresh;  /* reserved since the last battle armed */
static b3d_slot s_slots[B3D_SLOTS];
static b3d_art s_art[B3D_SLOTS];
static const void *s_manager;
static int s_armed;
static int s_edges;      /* a model was drawn last frame: outlines are on */
static int s_drawn;
static int s_drewSlot;   /* the slots this frame's models replaced */

static void *read_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    void *p;

    if (f == NULL)
        return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    p = n > 0 ? malloc((size_t)n + 1) : NULL;   /* +1: a text file ends in NUL */
    if (p != NULL && fread(p, 1, (size_t)n, f) != (size_t)n) {
        free(p);
        p = NULL;
    }
    if (p != NULL)
        ((char *)p)[n] = '\0';
    fclose(f);
    return p;
}

/* The first package in PC_MODS order with battle3d/<species>.<ext>. */
/* `stem` is "<species>" or "<species>-<form>" (see model_for). */
static void *package_file(const char *stem, const char *ext)
{
    const char *dir = getenv("PC_MODS_DIR");
    const char *mods = getenv("PC_MODS");
    char list[256];
    char *name, *save = NULL;

    if (dir == NULL || mods == NULL)
        return NULL;
    snprintf(list, sizeof list, "%s", mods);
    for (name = strtok_r(list, ",", &save); name != NULL; name = strtok_r(NULL, ",", &save)) {
        char path[640];
        void *p;

        snprintf(path, sizeof path, "%s/%s/battle3d/%s.%s", dir, name, stem, ext);
        p = read_file(path);
        if (p != NULL)
            return p;
    }
    return NULL;
}

static void forget_all(void)
{
    int i;

    int r;

    for (i = 0; i < B3D_SLOTS; i++) {
        for (r = 0; r < B3D_CLIPS; r++)
            free(s_slots[i].anm[r]);
        memset(&s_slots[i], 0, sizeof s_slots[i]);
        s_slots[i].pending = -1;
        s_slots[i].role = s_slots[i].clip = -1;
    }
    for (i = 0; i < B3D_MODELS; i++) {
        free(s_models[i].mdlFile);
        for (r = 0; r < B3D_CLIPS; r++)
            free(s_models[i].anmFile[r]);
        memset(&s_models[i], 0, sizeof s_models[i]);
    }
    for (i = 0; i < B3D_SLOTS; i++)
        s_vram[i].holds = NULL;
}

/* At battle setup, right after Platinum's own sprite reservation and before
 * any particle system can save the VRAM managers' state: a model's space for
 * each of `slots` battlers. A battler without one draws as its sprite. */
void platrevamp_battle3d_reserve(int slots)
{
    int i;

    memset(s_vram, 0, sizeof s_vram);
    s_vramFresh = 1;
    for (i = 0; i < slots && i < B3D_SLOTS; i++) {
        s_vram[i].tex = NNS_GfdAllocTexVram(B3D_TEX_BYTES, FALSE, 0);
        s_vram[i].pltt = NNS_GfdAllocPlttVram(B3D_PLTT_BYTES, FALSE, 0);
        s_vram[i].ok = s_vram[i].tex != NNS_GFD_ALLOC_ERROR_TEXKEY
                       && s_vram[i].pltt != NNS_GFD_ALLOC_ERROR_PLTTKEY;
        if (!s_vram[i].ok)
            printf("platrevamp: battle3d: no VRAM for battler %d's model; it draws as its sprite\n", i);
    }
}

/* Point model `m`'s materials at slot `slot`'s space, uploading its textures
 * there first if the space holds another model's. 0: the slot has no space or
 * the model does not fit it. */
static int bind_to_slot(b3d_model *m, int slot)
{
    b3d_vram *v = &s_vram[slot];
    NNSG3dResMdlSet *set;
    u32 texSize, plttSize;

    if (m->tex == NULL)
        return 1;
    if (!v->ok)
        return 0;
    if (v->holds == m && m->boundSlot == slot)
        return 1;
    texSize = NNS_G3dTexGetRequiredSize(m->tex);
    plttSize = NNS_G3dPlttGetRequiredSize(m->tex);
    if (texSize > B3D_TEX_BYTES || plttSize > B3D_PLTT_BYTES || NNS_G3dTex4x4GetRequiredSize(m->tex) > 0) {
        printf("platrevamp: battle3d: %s's textures (%lu+%lu bytes) are past a battler's space; it draws as its sprite\n",
               m->stem, (unsigned long)texSize, (unsigned long)plttSize);
        return 0;
    }
    set = NNS_G3dGetMdlSet(m->mdlFile);
    if (m->boundSlot >= 0) {
        NNSG3dTexKey t, t4;

        NNS_G3dReleaseMdlSet(set);
        NNS_G3dTexReleaseTexKey(m->tex, &t, &t4);
        NNS_G3dPlttReleasePlttKey(m->tex);
    }
    NNS_G3dTexSetTexKey(m->tex, NNS_GfdMakeTexKey(NNS_GfdGetTexKeyAddr(v->tex), texSize, FALSE), 0);
    NNS_G3dPlttSetPlttKey(m->tex, NNS_GfdMakePlttKey(NNS_GfdGetPlttKeyAddr(v->pltt), plttSize));
    if (v->holds != m) {
        NNS_G3dTexLoad(m->tex, TRUE);
        NNS_G3dPlttLoad(m->tex, TRUE);
        v->holds = m;
    }
    NNS_G3dBindMdlSet(set, m->tex);
    m->boundSlot = slot;
    return 1;
}

/* A form past the first is its own model when the package has one
 * (<species>-<form>.nsbmd and its clips) and the first form's otherwise; the
 * stem is settled once, so a form's model never takes the first's clips. */
static b3d_model *model_for(int species, int form)
{
    b3d_model *m = NULL;
    int i;

    for (i = 0; i < B3D_MODELS; i++) {
        if (s_models[i].species == species && s_models[i].form == form)
            return s_models[i].failed ? NULL : &s_models[i];
        if (m == NULL && s_models[i].species == 0)
            m = &s_models[i];
    }
    if (m == NULL)
        return NULL;
    m->species = species;
    m->form = form;
    m->mdlFile = NULL;
    if (form > 0) {
        snprintf(m->stem, sizeof m->stem, "%d-%d", species, form);
        m->mdlFile = package_file(m->stem, "nsbmd");
    }
    if (m->mdlFile == NULL) {
        snprintf(m->stem, sizeof m->stem, "%d", species);
        m->mdlFile = package_file(m->stem, "nsbmd");
    }
    if (m->mdlFile == NULL) {
        m->failed = 1;
        return NULL;
    }
    m->mdl = NNS_G3dGetMdlByIdx(NNS_G3dGetMdlSet(m->mdlFile), 0);
    /* uploaded and bound per battler, into the space the battle reserved for
     * it (bind_to_slot) */
    m->tex = NNS_G3dGetTex(m->mdlFile);
    m->boundSlot = -1;
    {
        /* <species>.fit: its idle pose's picture from each side, measured
         * from its vertices by portxymodel.py (the box's ellipsoid is the
         * fallback) */
        char *fit = package_file(m->stem, "fit"), *line, *save = NULL;

        if (fit != NULL) {
            for (line = strtok_r(fit, "\n", &save); line != NULL; line = strtok_r(NULL, "\n", &save)) {
                char side[8];
                float v[4];

                if (sscanf(line, "%7s %f %f %f %f", side, &v[0], &v[1], &v[2], &v[3]) == 5
                    && (!strcmp(side, "front") || !strcmp(side, "back"))) {
                    memcpy(m->fit[!strcmp(side, "back")], v, sizeof v);
                    m->fitKnown |= 1 << !strcmp(side, "back");
                }
            }
            free(fit);
        }
    }
    {
        int r, v, n = 0;

        for (r = 0; r < B3D_ROLES; r++)
            for (v = 0; v < B3D_VARIANTS; v++) {
                char ext[32];

                if (v == 0)
                    snprintf(ext, sizeof ext, "%s%snsbca", r ? sRoleName[r] : "", r ? "." : "");
                else
                    snprintf(ext, sizeof ext, "%s.%d.nsbca", sRoleName[r], v + 1);
                m->anmFile[r * B3D_VARIANTS + v] = package_file(m->stem, ext);
                if (m->anmFile[r * B3D_VARIANTS + v] == NULL)
                    break;
                m->variants[r]++;
                n++;
            }
        printf("platrevamp: battle3d: species %d form %d is a model (%s, %u polygons, %d motions)\n", species, form, m->stem,
               (unsigned)m->mdl->info.numPolygon, n);
    }
    return m;
}

static u32 s_rng = 0x2545F491;

static int pick(int n)
{
    s_rng = s_rng * 1103515245u + 12345u + gSystem.vblankCounter;
    return n > 1 ? (int)((s_rng >> 16) % (u32)n) : 0;
}

/* Start variant `v` of `role` on a slot from its first frame; a role the
 * model has no motion for leaves the current one playing. */
static void play_variant(b3d_slot *s, int role, int v)
{
    b3d_model *m = s->model;
    int c = role * B3D_VARIANTS + v;

    if (m == NULL || v >= m->variants[role] || m->anmFile[c] == NULL)
        return;
    if (s->anm[c] == NULL) {
        void *anm = NNS_G3dGetAnmByIdx(m->anmFile[c], 0);

        /* a joint clip names its nodes by index: one made for a bigger
         * skeleton would write past the object NitroSystem sizes by this one */
        if (((const NNSG3dResJntAnm *)anm)->numNode > m->mdl->info.numNode) {
            printf("platrevamp: battle3d: species %d's %s clip %d is for another model; left out\n",
                   m->species, sRoleName[role], v + 1);
            free(m->anmFile[c]);
            m->anmFile[c] = NULL;
            return;
        }

        s->anm[c] = malloc(NNS_G3dAnmObjCalcSizeRequired(anm, m->mdl));
        if (s->anm[c] == NULL)
            return;
        NNS_G3dAnmObjInit(s->anm[c], anm, m->mdl, m->tex);
    }
    if (s->clip != c) {
        if (s->clip >= 0)
            NNS_G3dRenderObjRemoveAnmObj(&s->obj, s->anm[s->clip]);
        NNS_G3dRenderObjAddAnmObj(&s->obj, s->anm[c]);
    }
    s->role = role;
    s->clip = c;
    s->frame = 0;
    s->vblank = gSystem.vblankCounter;
    NNS_G3dAnmObjSetFrame(s->anm[c], 0);
}

/* `role`, in one of its variants: the idle's first, any other's at random. */
static void play(b3d_slot *s, int role)
{
    if (s->model == NULL)
        return;
    play_variant(s, role, role == B3D_ROLE_IDLE ? 0 : pick(s->model->variants[role]));
}

/* Half a clip frame per vblank: the DS's 60 to the clips' 30. A one-shot
 * clip goes back to the idle at its end; the faint stays on its last frame. */
static void advance(b3d_slot *s)
{
    u32 now = gSystem.vblankCounter, dv = now - s->vblank;
    NNSG3dAnmObj *a;
    fx32 n;

    if (s->clip < 0 || (a = s->anm[s->clip]) == NULL)
        return;
    s->vblank = now;
    if (dv > 8)
        dv = 8;
    n = NNS_G3dAnmObjGetNumFrame(a);
    s->frame += (fx32)dv * (FX32_ONE / 2);
    if (s->frame >= n) {
        if (s->role == B3D_ROLE_IDLE) {
            /* a loop ends: mostly the first idle again, now and then another */
            int v = s->model->variants[B3D_ROLE_IDLE] > 1 && pick(B3D_FIDGET) == 0
                        ? 1 + pick(s->model->variants[B3D_ROLE_IDLE] - 1) : 0;

            if (v != s->clip - B3D_ROLE_IDLE * B3D_VARIANTS) {
                play_variant(s, B3D_ROLE_IDLE, v);
                return;
            }
            s->frame %= n;
        } else if (s->role == B3D_ROLE_FAINT) {
            s->frame = n - FX32_ONE;
        } else {
            play(s, B3D_ROLE_IDLE);
            return;
        }
    }
    NNS_G3dAnmObjSetFrame(a, s->frame);
}

/* What the battle scene is about to do, for each message it executes
 * (BattleSystem_ExecuteBattlerCommand, beside platrevamp_battle_present). */
void platrevamp_battle3d_present(int battler, const void *data)
{
    const u8 *d = data;
    int role = -1, slot = battler;

    if (d == NULL || battler < 0 || battler >= B3D_SLOTS)
        return;
    switch (d[0]) {
    case BATTLE_COMMAND_SET_MOVE_ANIMATION: {
        const MoveAnimation *m = data;

        /* animMode 1 is a sub-animation: a stat change, a status, a ball */
        if (m->animMode != 0 || m->move == 0)
            return;
        slot = m->attacker;
        role = MoveTable_LoadParam(m->move, MOVEATTRIBUTE_CLASS) == CLASS_PHYSICAL
            ? B3D_ROLE_PHYSICAL : B3D_ROLE_SPECIAL;
        break;
    }
    case BATTLE_COMMAND_FLICKER_BATTLER:
        role = B3D_ROLE_HIT;
        break;
    case BATTLE_COMMAND_PLAY_FAINTING_SEQUENCE:
        role = B3D_ROLE_FAINT;
        break;
    default:
        return;
    }
    if (slot < 0 || slot >= B3D_SLOTS)
        return;
    if (s_slots[slot].model != NULL)
        play(&s_slots[slot], role);
    else
        s_slots[slot].pending = role;
}

/* A copy is made of a battler (or NULL: the copy is gone). 1: the battler is
 * drawn as a model, so the copy is to show nothing. */
int platrevamp_battle3d_copy(int copy, int battler, ManagedSprite *sprite, PokemonSprite *battlerSprite)
{
    b3d_copy *cp;

    if (copy < 0 || copy >= B3D_COPIES)
        return 0;
    cp = &s_copies[copy];
    cp->battler = sprite != NULL && battlerSprite != NULL && battler >= 0 && battler < B3D_SLOTS
            && s_slots[battler].model != NULL ? battler : -1;
    cp->sprite = sprite;
    cp->of = battlerSprite;
    return cp->battler >= 0;
}

int platrevamp_battle3d_draw(PokemonSprite *sprite, int slot);

/* After the battlers, still armed: a battler the script hid behind its copy
 * is drawn as its model all the same. */
static void draw_copies(void)
{
    int c;

    for (c = 0; c < B3D_COPIES; c++) {
        b3d_copy *cp = &s_copies[c];
        int b = cp->battler;

        if (b < 0 || cp->sprite == NULL || s_slots[b].model == NULL)
            continue;
        if (!(s_drewSlot >> b & 1) && cp->of->active && !cp->of->transforms.partialDraw)
            platrevamp_battle3d_draw(cp->of, b);
    }
    for (c = 0; c < B3D_SLOTS; c++) {
        PokemonSprite *of = s_bgStandIn[c];

        if (of != NULL && s_slots[c].model != NULL && !(s_drewSlot >> c & 1) && of->active)
            platrevamp_battle3d_draw(of, c);
    }
}

/* A move animation is about to load `battler` into a background layer (or,
 * with `battler` -1, has taken every such layer down). 1: the battler is a
 * model, so the layer is to be loaded blank. */
int platrevamp_battle3d_bg_standin(int battler, PokemonSprite *sprite)
{
    int i;

    if (battler < 0) {
        for (i = 0; i < B3D_SLOTS; i++)
            s_bgStandIn[i] = NULL;
        return 0;
    }
    if (battler >= B3D_SLOTS || sprite == NULL || s_slots[battler].model == NULL)
        return 0;
    s_bgStandIn[battler] = sprite;
    return 1;
}

void platrevamp_battle3d_arm(const void *manager, int on)
{
    if (on && manager != s_manager) {
        forget_all();
        /* a reservation is the battle's that made it: one left from an
         * earlier battle points at VRAM this one has handed out */
        if (!s_vramFresh)
            memset(s_vram, 0, sizeof s_vram);
        s_vramFresh = 0;
        memset(s_art, 0, sizeof s_art);
        for (int c = 0; c < B3D_COPIES; c++)
            s_copies[c].battler = -1;
        memset(s_bgStandIn, 0, sizeof s_bgStandIn);
        s_manager = manager;
        s_edges = 0;
    }
    if (on) {
        static const GXRgb edges[8] = {
            B3D_EDGE, B3D_EDGE, B3D_EDGE, B3D_EDGE, B3D_EDGE, B3D_EDGE, B3D_EDGE, B3D_EDGE
        };

        s_drawn = 0;
        s_drewSlot = 0;
        if (s_edges) {
            G3X_SetEdgeColorTable(edges);
        }
        G3X_EdgeMarking(s_edges ? TRUE : FALSE);
    } else {
        draw_copies();
        s_edges = s_drawn;
    }
    s_armed = on;
}

/* Whether slot `slot` is a battler drawn as a model. Its sprite's art is then
 * only what the model is fitted to, so the sheet's own motion -- Black's live
 * loop, a baked strip -- holds its resting pose (platrevamp_sprite.c): every pose
 * the loop laid would be measured again and the model would swell and shrink
 * with it. */
int platrevamp_battle3d_holds(int slot)
{
    return s_armed && slot >= 0 && slot < B3D_SLOTS && s_slots[slot].model != NULL;
}

/* Whether slot `slot` was just drawn as a model: its sprite shadow is left
 * out too (the painted ellipse does not fit a model). */
int platrevamp_battle3d_drew(int slot)
{
    return s_armed && slot >= 0 && slot < B3D_SLOTS && (s_drewSlot >> slot & 1);
}

/* The polygon ID a sprite quad or shadow is drawn with: its own, unless the
 * models' outlines are on (see B3D_CLEAR_ID). */
int platrevamp_battle3d_polygon_id(int id)
{
    return s_armed && s_edges ? B3D_CLEAR_ID : id;
}

/* A slot's sheet is being buffered (the decrypted 160x80 4bpp pair, index 0
 * clear): keep the opaque box of its first frame, the size the art says. */
void platrevamp_battle3d_measure(int slot, const unsigned char *rawPair)
{
    int x, y, x0 = 80, y0 = 80, x1 = -1, y1 = -1;

    if (slot < 0 || slot >= B3D_SLOTS || rawPair == NULL)
        return;
    for (y = 0; y < 80; y++)
        for (x = 0; x < 80; x++) {
            int b = rawPair[y * 80 + x / 2];

            if ((x & 1 ? b >> 4 : b & 15) == 0)
                continue;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
    s_art[slot].known = x1 >= x0;
    s_art[slot].w = x1 - x0 + 1;
    s_art[slot].h = y1 - y0 + 1;
    /* a back sprite's lower half runs off its frame, under the text box: an
     * edge the art touches says nothing about the species' size */
    s_art[slot].cutW = x0 == 0 || x1 == 79;
    s_art[slot].cutH = y0 == 0 || y1 == 79;
}

/* Draw slot `slot`'s model as a sprite whose frame is centred on (x, yc) at
 * depth z, scaled (sx, sy). 0: not drawn. */
static int draw_model(b3d_slot *s, int slot, int x, int yc, int z, float sx, float sy, int alpha,
                      int polygonID)
{
    int back = s->back, feet, k;
    fx32 scale;
    float half[2], mid[2], fs, box[6];
    VecFx32 eye = {0, 0, 0}, up = {0, FX32_ONE, 0}, at = {0, 0, -FX32_ONE};
    VecFx32 trans, sc;
    MtxFx33 yaw, pitch, rot;

    if (!bind_to_slot(s->model, slot))
        return 0;
    /* the art's feet, above the frame's bottom edge */
    feet = yc + (int)(((MON_SPRITE_FRAME_HEIGHT_TILES * TILE_HEIGHT_PIXELS / 2) - s->lift) * sy);
    MTX_RotY33(&yaw, FX_SinIdx((u16)(back ? B3D_YAW_BACK : B3D_YAW_FRONT)),
               FX_CosIdx((u16)(back ? B3D_YAW_BACK : B3D_YAW_FRONT)));
    MTX_RotX33(&pitch, FX_SinIdx(B3D_PITCH), FX_CosIdx(B3D_PITCH));
    MTX_Concat33(&yaw, &pitch, &rot);

    /* the rest box, turned and tilted as it will be drawn, against the art */
    fs = FX_FX32_TO_F32(s->model->mdl->info.boxPosScale);
    box[0] = FX_FX16_TO_F32(s->model->mdl->info.boxX) * fs;
    box[1] = FX_FX16_TO_F32(s->model->mdl->info.boxY) * fs;
    box[2] = FX_FX16_TO_F32(s->model->mdl->info.boxZ) * fs;
    box[3] = FX_FX16_TO_F32(s->model->mdl->info.boxW) * fs;
    box[4] = FX_FX16_TO_F32(s->model->mdl->info.boxH) * fs;
    box[5] = FX_FX16_TO_F32(s->model->mdl->info.boxD) * fs;
    /* the ellipsoid in the rest box, turned and tilted (row vectors, v' = v *
     * rot, as NNS applies a base rotation): its centre and half extents */
    for (k = 0; k < 2; k++) {
        float e = 0;
        int a;

        mid[k] = 0;
        for (a = 0; a < 3; a++) {
            float r = FX_FX32_TO_F32(rot.m[a][k]);

            mid[k] += (box[a] + box[a + 3] / 2) * r;
            e += (box[a + 3] / 2 * r) * (box[a + 3] / 2 * r);
        }
        half[k] = sqrtf(e);
    }
    if (s->model->fitKnown & (1 << back)) {
        const float *v = s->model->fit[back];

        mid[0] = (v[0] + v[1]) / 2;
        mid[1] = (v[2] + v[3]) / 2;
        half[0] = (v[1] - v[0]) / 2;
        half[1] = (v[3] - v[2]) / 2;
    }
    if (half[0] <= 0 || half[1] <= 0 || sx <= 0 || sy <= 0)
        return 0;
    {
        float fw = s_art[slot].w * sx / (2 * half[0]), fh = s_art[slot].h * sy / (2 * half[1]);
        float f, cap, least = 0;

        /* an edge the art runs off says only "at least this big" */
        if (s_art[slot].known && s_art[slot].cutW)
            least = fw;
        if (s_art[slot].known && s_art[slot].cutH && fh > least)
            least = fh;
        if (!s_art[slot].known) {
            f = B3D_FALLBACK_HEIGHT * sy / (2 * half[1]);
            cap = f;
        } else if (s_art[slot].cutW && s_art[slot].cutH) {
            f = cap = least;
        } else if (s_art[slot].cutH) {
            f = cap = fw;
        } else if (s_art[slot].cutW) {
            f = cap = fh;
        } else {
            f = sqrtf(fw * fh);
            cap = fw < fh ? fw : fh;
        }
        f = f * B3D_FILL / 100.0f;
        cap = cap * B3D_OVER / 100.0f;
        if (f > cap)
            f = cap;
        if (f < least)
            f = least;
        if (f <= 0)
            return 0;
        if (!s->said && sx == 1.0f) {
            s->said = 1;
            printf("platrevamp: battle3d: species %d %s: art %dx%d%s%s, picture %.1fx%.1f -> x%.2f\n",
                   s->model->species, back ? "back" : "front", s_art[slot].w, s_art[slot].h,
                   s_art[slot].cutW ? " cut across" : "", s_art[slot].cutH ? " cut below" : "",
                   2 * half[0], 2 * half[1], f);
        }
        scale = FX_F32_TO_FX32(f);
    }

    /* the sprite camera with y turned up, so the model's winding is kept */
    NNS_G3dGlbOrthoW(0, -192 * FX32_ONE, 0, 256 * FX32_ONE, -1024 * FX32_ONE, 1024 * FX32_ONE, 1024 * FX32_ONE);
    NNS_G3dGlbLookAt(&eye, &up, &at);
    NNS_G3dGlbLightVector(GX_LIGHTID_0, -FX16_ONE / 3, -FX16_ONE / 2, -FX16_ONE * 3 / 4);
    NNS_G3dGlbLightColor(GX_LIGHTID_0, GX_RGB(31, 31, 31));
    trans.x = x * FX32_ONE;
    /* the ellipsoid's lowest point on the feet */
    trans.y = -feet * FX32_ONE - FX_Mul(FX_F32_TO_FX32(mid[1] - half[1]), scale);
    trans.z = z * FX32_ONE;
    sc.x = sc.y = sc.z = scale;
    NNS_G3dGlbSetBaseTrans(&trans);
    NNS_G3dGlbSetBaseRot(&rot);
    NNS_G3dGlbSetBaseScale(&sc);
    NNS_G3dMdlSetMdlPolygonIDAll(s->model->mdl, polygonID);
    NNS_G3dMdlSetMdlAlphaAll(s->model->mdl, alpha);
    NNS_G3dGlbFlush();
    NNS_G3dDraw(&s->obj);
    s_drawn = 1;
    NNS_G3dGeFlushBuffer();

    /* leave the global state the way the next user expects it */
    trans.x = trans.y = trans.z = 0;
    sc.x = sc.y = sc.z = FX32_ONE;
    MTX_Identity33(&rot);
    NNS_G3dGlbSetBaseTrans(&trans);
    NNS_G3dGlbSetBaseRot(&rot);
    NNS_G3dGlbSetBaseScale(&sc);
    NNS_G2dSetupSoftwareSpriteCamera();
    return 1;
}

/* The species whose sprites live in pl_otherpoke rather than pl_pokegra --
 * the ones with forms -- by where BuildPokemonSpriteTemplate puts them: a
 * member's species, side and form. Eggs are not Pokemon to draw. 0: none. */
static int other_sprite(int c, int *species, int *back, int *form)
{
    static const struct {
        short first, count, species, layout;   /* layout 0: face/2 + form*2; 1: face*2 + form (4 forms); 2: face + form (2 forms) */
    } k[] = {
        {0, 8, 386, 0},     /* Deoxys */
        {8, 56, 201, 0},    /* Unown */
        {64, 8, 351, 1},    /* Castform */
        {72, 6, 412, 0},    /* Burmy */
        {78, 6, 413, 0},    /* Wormadam */
        {84, 4, 422, 2},    /* Shellos */
        {88, 4, 423, 2},    /* Gastrodon */
        {92, 4, 421, 2},    /* Cherrim */
        {96, 36, 493, 0},   /* Arceus */
        {134, 4, 492, 0},   /* Shaymin */
        {138, 12, 479, 0},  /* Rotom */
        {150, 4, 487, 0},   /* Giratina */
    };
    unsigned i;

    for (i = 0; i < sizeof k / sizeof k[0]; i++) {
        int o = c - k[i].first;

        if (o < 0 || o >= k[i].count)
            continue;
        *species = k[i].species;
        switch (k[i].layout) {
        case 0: *back = o % 2 == 0; *form = o / 2; break;
        case 1: *back = o < 4; *form = o % 4; break;
        default: *back = o < 2; *form = o % 2; break;
        }
        return 1;
    }
    return 0;
}

/* Draw slot `slot`'s model in place of its full-size quad. Returns 0 when the
 * sprite should be drawn as usual. */
int platrevamp_battle3d_draw(PokemonSprite *sprite, int slot)
{
    PokemonSpriteTemplate *t = &sprite->template;
    PokemonSpriteTransforms *tf = &sprite->transforms;
    b3d_slot *s;
    int species, back, form, alpha = 31;

    if (!s_armed || slot < 0 || slot >= B3D_SLOTS)
        return 0;
    if (t->narcID == NARC_INDEX_POKETOOL__POKEGRA__PL_POKEGRA) {
        species = t->character / 6;
        back = (t->character % 6) < 2;
        form = 0;
    } else if (t->narcID != NARC_INDEX_POKETOOL__POKEGRA__PL_OTHERPOKE
               || !other_sprite(t->character, &species, &back, &form)) {
        return 0;
    }
    s = &s_slots[slot];
    if (s->model == NULL || s->model->species != species || s->model->form != form) {
        b3d_model *m = model_for(species, form);
        int r, pending = s->pending;

        for (r = 0; r < B3D_CLIPS; r++)
            free(s->anm[r]);
        memset(s, 0, sizeof *s);
        s->role = -1;
        s->clip = -1;
        s->pending = -1;
        if (m == NULL)
            return 0;
        s->model = m;
        /* the battle placed the sprite this many rows lower so the art's feet
         * meet the platform (LoadPokemonSpriteYOffset); the feet are there */
        s->lift = LoadPokemonSpriteYOffset((u16)species,
                                           t->narcID == NARC_INDEX_POKETOOL__POKEGRA__PL_POKEGRA && (t->character & 1)
                                               ? GENDER_MALE : GENDER_FEMALE,
                                           back ? 0 : 2, (u8)form, t->personality);
        NNS_G3dRenderObjInit(&s->obj, m->mdl);
        /* first seen: it has just landed, unless the battle already asked */
        play(s, B3D_ROLE_IDLE);
        play(s, pending >= 0 ? pending : B3D_ROLE_LAND);
    }
    advance(s);

    /* a partial draw -- the faint's slide into the ground, a Dig, a Sketch --
     * is the sprite cut to a window; the model fades with the share of the
     * sprite still drawn, and draws as nothing at the end. Never the sprite. */
    if (tf->partialDraw) {
        int full = s->role == B3D_ROLE_FAINT ? s->fadeFrom : MON_SPRITE_FRAME_HEIGHT_TILES * TILE_HEIGHT_PIXELS;

        if (s->role == B3D_ROLE_FAINT && tf->drawHeight > s->fadeFrom)
            s->fadeFrom = full = tf->drawHeight;
        alpha = full > 0 ? 31 * tf->drawHeight / full : 0;
        alpha = alpha > 31 ? 31 : alpha;
        if (alpha <= 0) {
            s_drewSlot |= 1 << slot;
            return 1;
        }
    }

    s->back = back;
    if (!draw_model(s, slot, tf->xCenter + tf->xOffset, tf->yCenter + tf->yOffset - sprite->shadow.height,
                    tf->zCenter + tf->zOffset, (float)tf->scaleX / (1 << MON_AFFINE_SHIFT),
                    (float)tf->scaleY / (1 << MON_AFFINE_SHIFT), alpha, B3D_POLY_ID_BASE + slot))
        return 0;
    s_drewSlot |= 1 << slot;
    /* the shadow after this is drawn with whatever colours and attributes
     * are current: the sprite's, as the loop set them before the model */
    G3_MaterialColorDiffAmb(GX_RGB(tf->diffuseR, tf->diffuseG, tf->diffuseB),
                            GX_RGB(tf->ambientR, tf->ambientG, tf->ambientB), TRUE);
    G3_MaterialColorSpecEmi(GX_RGB(16, 16, 16), GX_RGB(0, 0, 0), FALSE);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE,
                   platrevamp_battle3d_polygon_id(sprite->polygonID), tf->alpha, 0);
    return 1;
}
