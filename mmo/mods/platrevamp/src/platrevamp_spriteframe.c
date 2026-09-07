/*
 * platrevamp_spriteframe.c -- the page a battle draws its mon sprites through, and
 * the frame each of them gets.
 *
 * THE PAGE. The sprite manager owns one 256x256 4bpp texture (pokemon_sprite.c,
 * MON_SPRITE_CHAR_BUF_TILES 32x32, 32 KB, also a heap buffer) and draws every
 * mon as a textured quad out of one rectangle of it. The cartridge lays eight
 * 80x80 frames into it -- two a slot, four slots for a double battle -- at
 * byte offsets baked into its copy loops (MAN_CHAR_OFFSET, the two odd offsets
 * of the fourth slot, the shadow block at 0x5050) and a static table of
 * texture coordinates that has to agree with them. A frame larger than 80 does
 * not fit eight times over: the page is a grid, floor(256/w) by floor(256/h),
 * and 80 is the largest tile-aligned size that fits eight (3 x 3 = 9). So the
 * frame cannot simply grow, and the texture cannot grow without a second
 * texture VRAM bank the sub-menu takes away mid-battle.
 *
 * WHAT CAN GROW IS A SINGLE BATTLE'S TWO SLOTS. Every battler's sprite is
 * created at index = battler (battle_display.c, CreateSpriteAtIndex), and the
 * one first-free creation in a battle -- the caught-it nickname screen --
 * deletes every sprite first. So slots 2 and 3 are never touched in singles.
 * Two slots of two 128x88 frames are 256 x 176, the 80x80 shadow block sits
 * under them at row 176, and the page is the same 32 KB in the same texture
 * VRAM and the same heap it always was. Doubles keep the cartridge's layout,
 * and the cartridge's copy code, untouched.
 *
 * WHY 128x88. Measured over the 1272 faces Black draws (the fill composes them
 * at 1:1), 97.8% of whole loops crop nothing in 128x88 and 99.4% of resting
 * poses fit unscaled, against 83.6% and 93.9% in 80x80. The shadow block sets
 * the height: two rows of 96 plus 80 would be 272.
 *
 * WHAT THE FRAME IS TO EVERYONE ELSE. Every translation unit that reads
 * MON_SPRITE_FRAME_WIDTH / HEIGHT -- the sprite manager, the display, the move
 * animations, fifty-odd places that reason about partial-draw windows, pivots,
 * boxes and slide distances -- redefines the two macros after its includes to
 * read the frame of the layout in force (platrevamp_mon_frame_w / h). In the .c
 * and not in constants/graphics.h, because a patched header is only seen by
 * the units that open the staged copy first: an engine header that includes
 * its neighbour by a quoted relative path wins the include guard, and the
 * unit silently keeps the cartridge's 80. Measured, not supposed -- the faint
 * drew an 80-wide window in a 128 frame until the definition moved. Outside a
 * battle, and in doubles, they all read 80 and 80 and nothing is
 * different: the cartridge's own copy code runs for its own layout, textually
 * as it was, and the coordinates this file computes for that layout are held
 * to the cartridge's own numbers on first use (check_k80).
 *
 * SEATING. The engine draws a frame centred on yCenter and seats a mon by its
 * height byte -- the blank rows under the picture in its frame -- so the feet
 * land at yCenter + 40 - lift. A taller frame centred on the same yCenter
 * would drop the feet by (H - 80) / 2, so pokemon_sprite.c lifts the frame's
 * centre by that much and the bottom edge stays where the cartridge's was. A
 * sheet smaller than the frame -- the cartridge's own 80x80 in the wide layout
 * -- is laid at the BOTTOM of its cell, horizontally centred, so the blank rows
 * under the picture are still the sheet's own byte, and every vanilla sprite
 * seats and draws pixel for pixel as before. The compositor's picture
 * (platrevamp_blackanim.c) is placed by the same byte in whatever frame it
 * composes into.
 *
 * WHAT IS NOT PIXEL-IDENTICAL, measured over a 4,408-frame vanilla fight
 * against the pre-change build (29 frames differ, in two places): while a
 * sprite scales -- the send-out grow -- the 88-row quad and the 80-row quad
 * round the art's top edge to different pixels at some scales, 9-16 px on six
 * frames; and the faint's sink counts the frame's rows down by eights, so the
 * eight blank rows above a vanilla sheet cost one more step, invisible in
 * itself, which starts the health box's slide-out one frame later. Both are
 * the price of one frame size for every sheet; making them exact would mean a
 * frame per sprite in the fifty animation sites, which is the change this
 * file exists to avoid.
 *
 * THE OBJ COPIES. The battle also keeps a 10x10-tile OBJ image of every
 * battler (character_sprite.c, PokemonSpriteData's tiles) and the move
 * animations build copies from it -- the cover while particles load, the
 * stat-change flash, silhouettes. The port's pc_sprite_mirror re-tiles frame 0
 * of the raw pair into it whenever a sheet is buffered, so that pair always
 * holds an 80x80 picture: for a wider frame the compositor lays the
 * bottom-centre 80x80 of its picture there. The pixels a copy shares with the
 * sprite are then the same pixels, and only what lies outside 80x80 -- a
 * wingtip -- is absent from a copy.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pokemon_sprite.h"

#include "platrevamp_spriteframe.h"

#define PAGE_PITCH   128 /* bytes a page row is: 256 px at 4bpp */
#define SHEET_FRAME  80  /* a cartridge sheet is two 80x80 frames side by side */
#define SHEET_PITCH  80  /* bytes a raw pair row is */
#define SHADOW_BLOCK 80  /* the shadow sheet copied into the page is 80x80 */
#define COMP_MAX_W   128
#define COMP_MAX_H   88

static const struct platrevamp_spriteframe_layout k80 = {
    "80x80",
    80,
    80,
    4,
    { { { 0, 0 }, { 80, 0 } }, { { 0, 80 }, { 80, 80 } }, { { 0, 160 }, { 80, 160 } }, { { 160, 0 }, { 160, 80 } } },
    160,
    160,
};

static const struct platrevamp_spriteframe_layout k128 = {
    "128x88",
    128,
    88,
    2,
    { { { 0, 0 }, { 128, 0 } }, { { 0, 88 }, { 128, 88 } }, { { -1, -1 }, { -1, -1 } }, { { -1, -1 }, { -1, -1 } } },
    0,
    176,
};

static const struct platrevamp_spriteframe_layout *s_active = &k80;
static const void *s_owner;
/* Which layout each live manager draws through. A field on the manager would be
 * the natural home, but a header patch reaches only the translation units that
 * happen to open the patched copy first (an engine header including its
 * neighbour by a quoted relative path wins the include guard), so the struct
 * stays the cartridge's and the binding lives here. */
#define MAX_MANAGERS 8
static const void *s_man[MAX_MANAGERS];
static const struct platrevamp_spriteframe_layout *s_lay[MAX_MANAGERS];
static int s_checked;
static int s_unplaced_said;

static u8 s_comp[MAX_MON_SPRITES][COMP_MAX_W * COMP_MAX_H];
static int s_comp_w[MAX_MON_SPRITES], s_comp_h[MAX_MON_SPRITES];

static unsigned page_offset(int x, int y)
{
    return (unsigned)y * PAGE_PITCH + (unsigned)x / 2;
}

static unsigned get4(const u8 *base, int pitch, int x, int y)
{
    u8 b = base[y * pitch + (x >> 1)];

    return (x & 1) ? (b >> 4) : (b & 15);
}

static void put4(u8 *base, int pitch, int x, int y, unsigned v)
{
    u8 *p = &base[y * pitch + (x >> 1)];

    if (x & 1) {
        *p = (u8)((*p & 0x0F) | (v << 4));
    } else {
        *p = (u8)((*p & 0xF0) | (v & 0x0F));
    }
}

/* The cartridge's own numbers, out of pokemon_sprite.c before this file: its
 * texture-coordinate table, the byte offset each slot's frame is copied to,
 * the shadow block's offset and the shadow table. The 80x80 layout must
 * reproduce every one or a vanilla picture moves, so a disagreement refuses to
 * run rather than draw. */
static void check_k80(void)
{
    static const int retail_uv[4][2][4] = {
        { { 0, 0, 80, 80 }, { 80, 0, 160, 80 } },
        { { 0, 80, 80, 160 }, { 80, 80, 160, 160 } },
        { { 0, 160, 80, 240 }, { 80, 160, 160, 240 } },
        { { 160, 0, 240, 80 }, { 160, 80, 240, 160 } },
    };
    static const unsigned retail_copy[4][2] = {
        { 0x0000, 0x0028 }, { 0x2800, 0x2828 }, { 0x5000, 0x5028 }, { 0x0050, 0x2850 }
    };
    static const int retail_shadow[4][4] = {
        { 160, 160, 224, 176 }, { 160, 160, 224, 176 }, { 160, 176, 224, 192 }, { 160, 192, 224, 208 }
    };
    int s = 0, f = 0, k;
    int uv[4];

    if (s_checked) {
        return;
    }
    s_checked = 1;
    for (s = 0; s < 4; s++) {
        for (f = 0; f < 2; f++) {
            platrevamp_spriteframe_uv(NULL, s, f, uv);
            for (k = 0; k < 4; k++) {
                if (uv[k] != retail_uv[s][f][k]) {
                    goto bad;
                }
            }
            if (page_offset(k80.pos[s][f][0], k80.pos[s][f][1]) != retail_copy[s][f]) {
                goto bad;
            }
        }
    }
    for (s = 0; s < 4; s++) {
        platrevamp_spriteframe_shadow_uv(NULL, s, uv);
        for (k = 0; k < 4; k++) {
            if (uv[k] != retail_shadow[s][k]) {
                f = -1;
                goto bad;
            }
        }
    }
    if (page_offset(k80.shadowX, k80.shadowY) != 0x5050) {
        s = f = -2;
        goto bad;
    }
    return;
bad:
    fprintf(stderr, "platrevamp: the 80x80 sprite layout disagrees with the cartridge's page (slot %d frame %d)\n", s, f);
    fflush(stderr);
    abort();
}

const struct platrevamp_spriteframe_layout *platrevamp_spriteframe_of(const void *man)
{
    int i;

    check_k80();
    if (man != NULL) {
        for (i = 0; i < MAX_MANAGERS; i++) {
            if (s_man[i] == man && s_lay[i] != NULL) {
                return s_lay[i];
            }
        }
    }
    return &k80;
}

int platrevamp_mon_frame_w(void)
{
    return s_active->frameW;
}

int platrevamp_mon_frame_h(void)
{
    return s_active->frameH;
}

void platrevamp_spriteframe_uv(const void *man, int slot, int frame, int uv[4])
{
    const struct platrevamp_spriteframe_layout *L = platrevamp_spriteframe_of(man);
    int x, y;

    if (slot < 0 || slot >= MAX_MON_SPRITES) {
        slot = 0;
    }
    frame = frame ? 1 : 0;
    x = L->pos[slot][frame][0];
    y = L->pos[slot][frame][1];
    if (x < 0) {
        x = y = 0;
    }
    uv[0] = x;
    uv[1] = y;
    uv[2] = x + L->frameW;
    uv[3] = y + L->frameH;
}

/* The shadow sheet is four 64x16 strips: none and small share the first,
 * medium is the second, large the third -- the cartridge's own table. */
void platrevamp_spriteframe_shadow_uv(const void *man, int size, int uv[4])
{
    const struct platrevamp_spriteframe_layout *L = platrevamp_spriteframe_of(man);
    int k = size >= 2 ? size - 1 : 0;

    uv[0] = L->shadowX;
    uv[1] = L->shadowY + 16 * k;
    uv[2] = L->shadowX + 64;
    uv[3] = L->shadowY + 16 * (k + 1);
}

unsigned platrevamp_spriteframe_shadow_offset(const void *man)
{
    const struct platrevamp_spriteframe_layout *L = platrevamp_spriteframe_of(man);

    return page_offset(L->shadowX, L->shadowY);
}

void platrevamp_spriteframe_set(void *man, int wide)
{
    PokemonSpriteManager *m = man;
    const struct platrevamp_spriteframe_layout *from, *to = wide ? &k128 : &k80;

    if (m == NULL) {
        return;
    }
    from = platrevamp_spriteframe_of(m);
    if (from != to && m->charRawData != NULL) {
        /* New() copied the shadow block to the cartridge's place before a layout
         * was chosen; move it to where this one draws it from. */
        static u8 tmp[SHADOW_BLOCK * SHADOW_BLOCK / 2];
        int y;

        for (y = 0; y < SHADOW_BLOCK; y++) {
            memcpy(tmp + y * (SHADOW_BLOCK / 2), m->charRawData + page_offset(from->shadowX, from->shadowY + y), SHADOW_BLOCK / 2);
            memset(m->charRawData + page_offset(from->shadowX, from->shadowY + y), 0, SHADOW_BLOCK / 2);
        }
        for (y = 0; y < SHADOW_BLOCK; y++) {
            memcpy(m->charRawData + page_offset(to->shadowX, to->shadowY + y), tmp + y * (SHADOW_BLOCK / 2), SHADOW_BLOCK / 2);
        }
        m->needLoadChar = TRUE;
    }
    {
        int i, free_i = -1;

        for (i = 0; i < MAX_MANAGERS; i++) {
            if (s_man[i] == man) {
                free_i = i;
                break;
            }
            if (s_man[i] == NULL && free_i < 0) {
                free_i = i;
            }
        }
        if (free_i < 0) {
            printf("platrevamp: more than %d sprite managers alive; the layout is not recorded\n", MAX_MANAGERS);
            return;
        }
        s_man[free_i] = man;
        s_lay[free_i] = to;
    }
    s_active = to;
    s_owner = m;
    printf("platrevamp: battle sprite layout %s\n", to->name);
}

void platrevamp_spriteframe_free(void *man)
{
    int i;

    if (man == NULL) {
        return;
    }
    for (i = 0; i < MAX_MANAGERS; i++) {
        if (s_man[i] == man) {
            s_man[i] = NULL;
            s_lay[i] = NULL;
        }
    }
    if (s_owner == man) {
        s_owner = NULL;
        s_active = &k80;
    }
}

void platrevamp_spriteframe_composed_set(int slot, const unsigned char *pix, int w, int h)
{
    if (slot < 0 || slot >= MAX_MON_SPRITES) {
        return;
    }
    if (pix == NULL || w <= 0 || h <= 0 || w > COMP_MAX_W || h > COMP_MAX_H) {
        s_comp_w[slot] = s_comp_h[slot] = 0;
        return;
    }
    memcpy(s_comp[slot], pix, (size_t)w * (size_t)h);
    s_comp_w[slot] = w;
    s_comp_h[slot] = h;
}

int platrevamp_spriteframe_composed(int slot, const unsigned char **pix, int *w, int *h)
{
    if (slot < 0 || slot >= MAX_MON_SPRITES || s_comp_w[slot] <= 0) {
        return 0;
    }
    *pix = s_comp[slot];
    *w = s_comp_w[slot];
    *h = s_comp_h[slot];
    return 1;
}

/* The cartridge's copy loop, in frame-local pixels rather than pair bytes: a
 * horizontal flip mirrors the frame, a vertical one its rows, and a mosaic of
 * intensity m repeats the top-left pixel of every cell m bytes wide and 2m
 * rows tall (the cartridge writes that pixel into both nybbles of the cell's
 * first byte and copies the byte and the row along). Flips and mosaic never
 * combine there either. */
static void shown_pixels(const PokemonSpriteTransforms *t, const u8 *pic, u8 *out, int w, int h)
{
    int x, y;

    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            int sx = x, sy = y;

            if (t->flipH) {
                sx = w - 1 - x;
            }
            if (t->flipV) {
                sy = h - 1 - y;
            }
            if (!t->flipH && !t->flipV && t->mosaicIntensity) {
                int mb = t->mosaicIntensity;

                sx = ((x / 2) / mb) * mb * 2;
                sy = (y / (2 * mb)) * (2 * mb);
            }
            out[y * w + x] = pic[sy * w + sx];
        }
    }
}

int platrevamp_spriteframe_buffer(void *man, int slot, const unsigned char *rawPair)
{
    PokemonSpriteManager *m = man;
    const struct platrevamp_spriteframe_layout *L = platrevamp_spriteframe_of(m);
    static u8 pic[COMP_MAX_W * COMP_MAX_H], shown[COMP_MAX_W * COMP_MAX_H];
    const u8 *comp;
    int cw, ch, f, x, y;

    if (L == &k80 || m == NULL || rawPair == NULL || slot < 0 || slot >= MAX_MON_SPRITES) {
        return 0;
    }
    for (f = 0; f < 2; f++) {
        int cx = L->pos[slot][f][0], cy = L->pos[slot][f][1];
        int w, h, dx, dy;

        if (cx < 0) {
            if (!s_unplaced_said) {
                s_unplaced_said = 1;
                printf("platrevamp: sprite slot %d is active in the %s layout, which has no place for it\n", slot, L->name);
            }
            return 1;
        }
        if (platrevamp_spriteframe_composed(slot, &comp, &cw, &ch) && cw <= L->frameW && ch <= L->frameH) {
            w = cw;
            h = ch;
            memcpy(pic, comp, (size_t)w * (size_t)h);
        } else {
            w = h = SHEET_FRAME;
            for (y = 0; y < h; y++) {
                for (x = 0; x < w; x++) {
                    pic[y * w + x] = (u8)get4(rawPair, SHEET_PITCH, f * SHEET_FRAME + x, y);
                }
            }
        }
        shown_pixels(&m->sprites[slot].transforms, pic, shown, w, h);
        for (y = 0; y < L->frameH; y++) {
            memset(m->charRawData + page_offset(cx, cy + y), 0, (size_t)L->frameW / 2);
        }
        dx = cx + (L->frameW - w) / 2;
        dy = cy + (L->frameH - h);
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x++) {
                if (shown[y * w + x]) {
                    put4(m->charRawData, PAGE_PITCH, dx + x, dy + y, shown[y * w + x]);
                }
            }
        }
    }
    return 1;
}
