/* pc port: a battler's OBJ image follows its texture.
 *
 * The battle keeps an OBJ-tiled copy of every battler's picture (the `tiles`
 * of its PokemonSpriteData, filled from the archive once, when the sprite is
 * built), and the animation scripts build their OBJ copies of a battler from
 * it: the three-frame cover while a move's particles load, the stat-change
 * flash, Harden's sheen, Superpower's silhouette. On the cartridge that copy
 * and the software sprite show the same picture, so a copy sits on its sprite
 * unseen. A sprite whose picture changes while a copy is up -- a mod's looping
 * Gen 5 sheet, laid into the texture frame by frame -- leaves the copy on the
 * frame it was taken from, and the player sees a still of the mon sitting on
 * top of the moving one for as long as the copy lives: every move's first
 * frames, and the whole of a stat change.
 *
 * So the tiles are a mirror. Each time the sprite manager buffers a sprite's
 * sheet it re-tiles frame 0 -- the pair a mod lays the current frame into --
 * into that sprite's tiles, and every copy attached to the sprite has the new
 * tiles queued into its character VRAM for the same VBlank the texture goes
 * up in. A copy is attached when a script adds it and detached when the script
 * removes it or frees the copies' manager. A sheet that never changes tiles to
 * what the archive gave, so nothing moves for the cartridge's own sprites.
 */
#include <nitro.h>
#include <nnsys.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/graphics.h"
#include "pokemon_sprite.h"
#include "vram_transfer.h"

#include "pc_sprite_mirror.h"

/* PC_MIRROR_TRACE=1 says what the mirror does, once per event, on stderr. */
static int trace(void)
{
    static int on = -1;

    if (on < 0) {
        on = getenv("PC_MIRROR_TRACE") != NULL;
    }
    return on;
}

#define MIRRORS     8
#define ATTACH_MAX  6
#define FRAME_TILES (MON_SPRITE_FRAME_WIDTH_TILES * MON_SPRITE_FRAME_HEIGHT_TILES)
#define FRAME_BYTES (FRAME_TILES * TILE_SIZE_4BPP)
/* A sheet is two frames side by side: 160 pixels, 80 bytes to a row. */
#define SHEET_ROW   (2 * MON_SPRITE_FRAME_WIDTH_TILES * TILE_WIDTH_4BPP)

struct mirror {
    struct PokemonSprite *sprite;
    u8 *tiles;
    u32 addr[ATTACH_MAX];
    int attached;
};

static struct mirror s_mirror[MIRRORS];

/* The cell a copy is laid out in -- character_sprite.c's SUB_REGION_ORDER: the
 * 64x64 block, then the strips down the right and along the bottom, each
 * region row-major in tiles. */
static const struct { u8 x, y, w, h; } s_region[] = {
    { 0, 0, 8, 8 }, { 8, 0, 2, 4 }, { 8, 4, 2, 4 },
    { 0, 8, 4, 2 }, { 4, 8, 4, 2 }, { 8, 8, 2, 2 },
};

static struct mirror *find(const struct PokemonSprite *sprite)
{
    int i;

    for (i = 0; i < MIRRORS; i++) {
        if (s_mirror[i].sprite == sprite) {
            return &s_mirror[i];
        }
    }
    return NULL;
}

void pc_sprite_mirror_set(struct PokemonSprite *sprite, u8 *tiles)
{
    struct mirror *m;

    if (sprite == NULL) {
        return;
    }
    m = find(sprite);
    if (tiles == NULL) {
        if (m != NULL) {
            memset(m, 0, sizeof *m);
        }
        return;
    }
    if (m == NULL) {
        m = find(NULL);
        if (m == NULL) {
            m = &s_mirror[0];   /* eight is more than a battle holds */
        }
        memset(m, 0, sizeof *m);
        m->sprite = sprite;
    }
    m->tiles = tiles;
    if (trace()) {
        fprintf(stderr, "pc-mirror: sprite %p mirrors tiles %p\n", (void *)sprite, (void *)tiles);
    }
}

/* Frame 0 of a freshly buffered sheet, tiled the way the battle's tiles are. */
static void tile_frame0(const u8 *raw, u8 *out)
{
    int r, ty, tx, row;

    for (r = 0; r < (int)(sizeof s_region / sizeof s_region[0]); r++) {
        for (ty = s_region[r].y; ty < s_region[r].y + s_region[r].h; ty++) {
            for (tx = s_region[r].x; tx < s_region[r].x + s_region[r].w; tx++) {
                for (row = 0; row < TILE_HEIGHT_PIXELS; row++) {
                    memcpy(out, raw + (ty * TILE_HEIGHT_PIXELS + row) * SHEET_ROW + tx * TILE_WIDTH_4BPP,
                        TILE_WIDTH_4BPP);
                    out += TILE_WIDTH_4BPP;
                }
            }
        }
    }
}

void pc_sprite_mirror_refresh(struct PokemonSprite *sprite, const u8 *raw)
{
    static u8 tmp[FRAME_BYTES];
    struct mirror *m = find(sprite);
    int i;

    if (m == NULL || m->tiles == NULL || raw == NULL) {
        return;
    }
    tile_frame0(raw, tmp);
    if (memcmp(tmp, m->tiles, FRAME_BYTES) == 0) {
        return;
    }
    memcpy(m->tiles, tmp, FRAME_BYTES);
    for (i = 0; i < m->attached; i++) {
        VramTransfer_Request(NNS_GFD_DST_2D_OBJ_CHAR_MAIN, m->addr[i], m->tiles, FRAME_BYTES);
    }
    if (trace()) {
        fprintf(stderr, "pc-mirror: sprite %p changed, %d copies refreshed\n", (void *)sprite, m->attached);
    }
}

void pc_sprite_mirror_attach(struct PokemonSprite *sprite, u32 objCharAddr)
{
    struct mirror *m = find(sprite);

    if (m == NULL || m->attached >= ATTACH_MAX) {
        if (trace()) {
            fprintf(stderr, "pc-mirror: sprite %p has no mirror, copy at %08x not attached\n", (void *)sprite, (unsigned)objCharAddr);
        }
        return;
    }
    m->addr[m->attached++] = objCharAddr;
    if (trace()) {
        fprintf(stderr, "pc-mirror: sprite %p copy at %08x attached (%d)\n", (void *)sprite, (unsigned)objCharAddr, m->attached);
    }
}

void pc_sprite_mirror_detach(struct PokemonSprite *sprite, u32 objCharAddr)
{
    struct mirror *m = find(sprite);
    int i;

    if (m == NULL) {
        return;
    }
    for (i = 0; i < m->attached; i++) {
        if (m->addr[i] == objCharAddr) {
            m->addr[i] = m->addr[--m->attached];
            return;
        }
    }
}

void pc_sprite_mirror_forget(struct PokemonSprite *sprite)
{
    struct mirror *m = sprite != NULL ? find(sprite) : NULL;

    if (m != NULL) {
        memset(m, 0, sizeof *m);
    }
}
