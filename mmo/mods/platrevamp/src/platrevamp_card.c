/*
 * platrevamp_card.c -- whose trainer card, whose badges, and whose face on it.
 *
 * This engine's card is one region's: eight badges in a case, and the
 * player's own picture on the front unless the case was opened with one of
 * the sixteen appearances the union room lends (TRAINER_APPEARANCE_*). A
 * visitor here holds badges from three regions and walks as a body they
 * picked, so three things are asked of the card and answered from here:
 *
 *   - WHICH REGION. The window's Trainer button and the C key open a menu
 *     (view_ui_game.c, VIEW_UI_MENU_CARD) whose rows send the TRAINER screen
 *     with a region in the slot byte (hud_channel.h, PLATREVAMP_HUD_CARD_*).
 *     The start menu's direct entry keeps it here.
 *
 *   - WHOSE BADGES, AND HOW THEY ARE SHOWN. A ported region's card shows
 *     HeartGold's own LEAGUE BADGES page in place of this game's case: the
 *     sixteen gym leaders' faces on the bottom screen, and on each face
 *     whose badge is held, that badge as a sprite. The page and the badges
 *     are HeartGold's members, appended to this game's trainer-case archive
 *     by the porter and named in card_badges.txt (tools/portmap.py,
 *     card_page); the case's own loader takes them in place of its art
 *     (patches/src/applications/trainer_case/main.c and sprites.c). Where a
 *     badge stands is HeartGold's table, below. A package without the page
 *     leaves the ported card as this game's case, empty.
 *
 *   - WHOSE FACE. The picked body is the catalog's (mmo/src/appearance.c),
 *     and the card draws that body rather than the player it drew before.
 *     The card's own archive has sixteen faces and the catalog offers a
 *     hundred and seventeen bodies, so a face is looked for in two places.
 *     Where the body is one of the sixteen, the card's own picture of it is
 *     the one the game drew for this screen and it is used unchanged. The
 *     other ninety-nine have a picture in `trfgra`, because a trainer class's
 *     battle front IS the card's picture: rebuilt from the front art of the
 *     sixteen that have both, the pose, the size and the ink are the same
 *     drawing, and the walk that rebuilds it lands on the front's own source
 *     art exactly (6400 of 6400 pixels on lass, measured 2026-09-07). So the
 *     portrait below fills in for the rest, and the card's own drawing of the
 *     player stands for the two player bodies, which is what retail puts on a
 *     player's card.
 *
 * The badges themselves are the server's, on the world state in the wire's
 * numbering (Sinnoh 0..7, Johto 8..15, Kanto 16..23); the first eight are
 * seated into TrainerInfo at the join (platrevamp_boot.c), the rest are read
 * from here.
 */

#include <nitro.h>
#include <nnsys.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/graphics.h"
#include "constants/heap.h"
#include "heap.h"
#include "narc.h"
#include "pokemon.h"

#include "../../../include/appearance.h"
#include "../../../include/client.h"
#include "../../../include/endpoint.h"
#include "../../../include/hud_channel.h"

/* The engine's TRAINER_APPEARANCE_* order (include/appearance.h), by the
 * catalog name of the body each one draws. */
static const char *const s_appearances[16] = {
    "school_kid_m", "bug_catcher", "ace_trainer_m", "roughneck",
    "ruin_maniac", "black_belt", "rich_boy", "psychic",
    "lass", "battle_girl", "beauty", "ace_trainer_f",
    "idol", "socialite", "cowgirl", "lady",
};
#define TRAINER_APPEARANCE_DEFAULT_ID (-1)
#define BADGES_PER_REGION 8
#define PAGE_BADGES 16          /* Johto's eight, then Kanto's */
#define CARD_REGIONS 3

/* Where HeartGold stands badge i on its page, as sprite centres: its
 * overlay 51's table at 0x021E801C, read by TrainerCardMain_CreateBadgeSprites (pokeheartgold
 * src/application/trainer_card/overlay_trainer_card_main.c). Four across a band, two bands a region,
 * the Johto band above the Kanto one. */
static const struct { u8 x, y; } s_badge_at[PAGE_BADGES] = {
    { 0x60, 0x30 }, { 0x90, 0x30 }, { 0xC0, 0x30 }, { 0xF0, 0x30 },
    { 0x60, 0x58 }, { 0x90, 0x58 }, { 0xC0, 0x58 }, { 0xF0, 0x58 },
    { 0x60, 0x88 }, { 0x90, 0x88 }, { 0xC0, 0x88 }, { 0xF0, 0x88 },
    { 0x60, 0xB0 }, { 0x90, 0xB0 }, { 0xC0, 0xB0 }, { 0xF0, 0xB0 },
};

/* The members the porter appended, by the keys card_badges.txt names them
 * with (portmap.HG_CARD_PAGE). -1 until read, and -1 where a package has
 * no such row. */
static const char *const s_art_keys[] = {
    "page_tiles", "page_screen", "page_palette",
    "badge_char", "badge_pal", "badge_cell", "badge_anim",
};
#define ART_COUNT ((int)(sizeof s_art_keys / sizeof s_art_keys[0]))

static platrevamp_client *s_client;
static int s_region = PLATREVAMP_HUD_CARD_SINNOH;
static int s_art_loaded;
static int s_art[ART_COUNT];
static int s_page_said;     /* the missing-member line, once a card */

static void load_art(void)
{
    const char *dir = getenv("PC_MODS_DIR");
    const char *mods = getenv("PC_MODS");
    char list[256];
    char *name, *save = NULL;
    int i;

    s_art_loaded = 1;
    for (i = 0; i < ART_COUNT; i++)
        s_art[i] = -1;
    if (dir == NULL || mods == NULL)
        return;
    snprintf(list, sizeof list, "%s", mods);
    for (name = strtok_r(list, ",", &save); name != NULL;
         name = strtok_r(NULL, ",", &save)) {
        char path[512];
        FILE *f;
        char key[24];
        int member;

        snprintf(path, sizeof path, "%s/%s/.cooked/generated/card_badges.txt",
                 dir, name);
        f = fopen(path, "r");
        if (f == NULL)
            continue;
        while (fscanf(f, "%23s %d", key, &member) == 2) {
            for (i = 0; i < ART_COUNT; i++)
                if (strcmp(key, s_art_keys[i]) == 0)
                    s_art[i] = member;
        }
        fclose(f);
    }
}

/* The archive member behind one of the page's keys, or -1. */
int platrevamp_card_member(const char *key)
{
    int i;

    if (!s_art_loaded)
        load_art();
    for (i = 0; i < ART_COUNT; i++)
        if (strcmp(key, s_art_keys[i]) == 0)
            return s_art[i];
    return -1;
}

/* Whether the card being shown is a ported region's AND the package holds
 * the whole page: the case's loaders draw HeartGold's page on a yes. */
int platrevamp_card_page_ready(void)
{
    int i;

    if (s_region == PLATREVAMP_HUD_CARD_SINNOH)
        return 0;
    if (!s_art_loaded)
        load_art();
    for (i = 0; i < ART_COUNT; i++)
        if (s_art[i] < 0) {
            if (!s_page_said)
                printf("platrevamp: the card: this package has no %s; the case stands empty\n",
                       s_art_keys[i]);
            s_page_said = 1;
            return 0;
        }
    return 1;
}

/* Where the page stands badge `index`, 0..15. */
void platrevamp_card_badge_at(int index, int *x, int *y)
{
    if (index < 0 || index >= PAGE_BADGES)
        index = 0;
    *x = s_badge_at[index].x;
    *y = s_badge_at[index].y;
}

void platrevamp_card_attach(platrevamp_client *c)
{
    s_client = c;
    s_region = PLATREVAMP_HUD_CARD_SINNOH;
}

/* The start menu's direct entry, with the screen command's slot byte. */
void platrevamp_card_set_region(int region)
{
    /* A release is a Sinnoh client (endpoint.h): its card is this game's
     * case and nothing else, whatever the command's slot byte says. */
    if (region == PLATREVAMP_HUD_CARD_JOHTO_KANTO && !platrevamp_dev_features()) {
        printf("platrevamp: the Johto and Kanto card is not in this build\n");
        region = PLATREVAMP_HUD_CARD_SINNOH;
    }
    s_region = region == PLATREVAMP_HUD_CARD_JOHTO_KANTO ? PLATREVAMP_HUD_CARD_JOHTO_KANTO
                                                     : PLATREVAMP_HUD_CARD_SINNOH;
    s_page_said = 0;
    printf("platrevamp: the %s card\n",
           s_region == PLATREVAMP_HUD_CARD_SINNOH ? "Sinnoh" : "Johto and Kanto");
}

int platrevamp_card_region(void)
{
    return s_region;
}

/* Whether badge `index` of the card being shown is held, off the world
 * state: the case's slot for Sinnoh (never asked; those are TrainerInfo's
 * bits), the page's sixteen for the ported regions. */
int platrevamp_card_badge_held(int index)
{
    const platrevamp_world_state *ws;
    int i, want;

    if (s_client == NULL || index < 0)
        return 0;
    if (s_region == PLATREVAMP_HUD_CARD_SINNOH) {
        if (index >= BADGES_PER_REGION)
            return 0;
        want = index;
    } else {
        if (index >= PAGE_BADGES)
            return 0;
        want = BADGES_PER_REGION + index;
    }
    ws = platrevamp_client_world_state(s_client);
    if (ws == NULL || !ws->valid)
        return 0;
    for (i = 0; i < ws->badge_count && i < MMO_WS_BADGE_MAX; i++)
        if (ws->badges[i] == want)
            return 1;
    return 0;
}

/* A ported script's CheckBadge, answered from the world state: badge
 * `badge` is one of the source region's sixteen (Johto's eight, then
 * Kanto's), which sit after Sinnoh's eight in the wire's numbering. Answers
 * 0 (and decides nothing) off a ported map, where the engine's own
 * TrainerInfo bits are the right reader (patches/src/scrcmd_system_flags.c). */
int platrevamp_ported_badge(int badge, int *held)
{
    extern int platrevamp_on_ported_map(void);
    const platrevamp_world_state *ws;
    int i, want;

    if (!platrevamp_on_ported_map() || badge < 0 || badge >= PAGE_BADGES)
        return 0;
    *held = 0;
    if (s_client == NULL)
        return 1;
    ws = platrevamp_client_world_state(s_client);
    if (ws == NULL || !ws->valid)
        return 1;
    want = BADGES_PER_REGION + badge;
    for (i = 0; i < ws->badge_count && i < MMO_WS_BADGE_MAX; i++)
        if (ws->badges[i] == want) {
            *held = 1;
            break;
        }
    return 1;
}

/* How many of the region's badges are held: the card's own count, for the
 * ported regions the sixteen together. */
int platrevamp_card_badge_count(void)
{
    const platrevamp_world_state *ws;
    int i, n = 0;

    if (s_client == NULL)
        return 0;
    ws = platrevamp_client_world_state(s_client);
    if (ws == NULL || !ws->valid)
        return 0;
    for (i = 0; i < ws->badge_count && i < MMO_WS_BADGE_MAX; i++) {
        int b = ws->badges[i];

        if (s_region == PLATREVAMP_HUD_CARD_SINNOH ? b < BADGES_PER_REGION
                                                : b >= BADGES_PER_REGION
                                                      && b < BADGES_PER_REGION * CARD_REGIONS)
            n++;
    }
    return n;
}

/* The engine's appearance for the body the player picked, or the default,
 * which is the card's own drawing of the player -- and the case's cue to ask
 * platrevamp_card_portrait for a picture of whatever else was picked. */
int platrevamp_card_appearance(void)
{
    const mmo_appearance *body;
    int gfx, i;

    if (s_client == NULL)
        return TRAINER_APPEARANCE_DEFAULT_ID;
    gfx = platrevamp_client_body_gfx(s_client);
    body = mmo_appearance_by_gfx(gfx);
    if (body == NULL || body->name == NULL)
        return TRAINER_APPEARANCE_DEFAULT_ID;
    for (i = 0; i < 16; i++)
        if (strcmp(body->name, s_appearances[i]) == 0)
            return i;
    return TRAINER_APPEARANCE_DEFAULT_ID;
}

/* --- the portrait --------------------------------------------------------
 *
 * The card gives a face ten tiles across and eleven down at tile (20, 6) --
 * trainer_appearance.NSCR's own map, which the case still loads, so only the
 * character data below is ours -- and draws it on an 8bpp layer whose face
 * palette is the block at PLTT_OFFSET(4). A trainer class's front is 4bpp,
 * eighty by eighty, and its hundred tiles are laid out one OAM at a time
 * rather than in rows, so the cell is what says where each tile goes: an OAM
 * carries its top-left as a signed offset from the picture's centre, and its
 * first tile as a char name the bank's mapping scales (1D_64 here, so twice).
 * That walk rebuilds the front's own source art exactly: 64 of the 64 classes
 * whose front is a single frame come back pixel for pixel against the art the
 * engine builds them from, measured 2026-09-07.
 *
 * FOUR OF THEM DRAW OUTSIDE THEIR OWN EIGHTY SQUARE -- Aaron by eight rows
 * above it, Wake by one, Volkner and Argenta by a column or two beside it --
 * so the picture is nudged the least it takes to bring the whole of it into
 * the face, which the eleventh tile row gives it the room for. Every other
 * class is placed where its cell puts it and moves not at all.
 *
 * A CLASS WITH AN ANIMATED FRONT (the leaders, the Elite Four, the champion,
 * the brains) has several cells; cell 0 is the pose a battle opens on and it
 * is the one drawn here. */

#define PORTRAIT_TILES_W  10
#define PORTRAIT_TILES_H  11
#define PORTRAIT_W        (PORTRAIT_TILES_W * 8)   /* the face box: 80 x 88 */
#define PORTRAIT_H        (PORTRAIT_TILES_H * 8)
#define PORTRAIT_ART      80              /* the front's own square */
#define PORTRAIT_TILE     64              /* the face layer is 8bpp */
#define PORTRAIT_COLOURS  4               /* the palette block a face lands in */
#define FRONT_TILE        32              /* a 4bpp tile */

/* An OAM read out: where it sits relative to the face's top-left corner
 * before any nudge, how many tiles across and down, and its first one. */
typedef struct {
    int x, y, tw, th, first;
} portrait_oam_box;

/* The block handed to the case: it frees this pointer, so the character data
 * the case reads sits at its head and the pixels behind it. */
typedef struct {
    NNSG2dCharacterData head;
    u8 pixels[PORTRAIT_TILES_W * PORTRAIT_TILES_H * PORTRAIT_TILE];
} card_portrait;

static void portrait_pixel(u8 *pixels, int x, int y, u8 colour)
{
    int tile;

    /* Colour 0 is the picture's own transparency and is left alone, which is
     * also what the hardware would do with an OAM lying over another. */
    if (x < 0 || x >= PORTRAIT_W || y < 0 || y >= PORTRAIT_H || colour == 0)
        return;
    tile = (y / 8) * PORTRAIT_TILES_W + (x / 8);
    pixels[tile * PORTRAIT_TILE + (y % 8) * 8 + (x % 8)] =
        (u8)(PLTT_OFFSET(PORTRAIT_COLOURS) / sizeof(u16) + colour);
}

/* One OAM read out of a cell. Answers 0 for a shape the hardware does not
 * have, which is the one attr0 pattern that names no rectangle. */
static int portrait_read_oam(const NNSG2dCellOAMAttrData *oam, int mult,
                             portrait_oam_box *out)
{
    static const u8 sizes[3][4][2] = {
        { { 1, 1 }, { 2, 2 }, { 4, 4 }, { 8, 8 } },
        { { 2, 1 }, { 4, 1 }, { 4, 2 }, { 8, 4 } },
        { { 1, 2 }, { 1, 4 }, { 2, 4 }, { 4, 8 } },
    };
    int shape = (oam->attr0 >> 14) & 3;
    int size = (oam->attr1 >> 14) & 3;
    int y = oam->attr0 & 0xFF;
    int x = oam->attr1 & 0x1FF;

    if (shape == 3)
        return 0;
    if (y >= 128)
        y -= 256;
    if (x >= 256)
        x -= 512;
    /* The OAM's corner is signed from the centre of the front's own square,
     * and the face's pixels start at that square's corner. */
    out->x = x + PORTRAIT_ART / 2;
    out->y = y + PORTRAIT_ART / 2;
    out->tw = sizes[shape][size][0];
    out->th = sizes[shape][size][1];
    out->first = (oam->attr2 & 0x3FF) * mult;
    return 1;
}

/* One OAM blitted into the face's tiles, `dx`/`dy` past where it sits. */
static void portrait_blit(u8 *pixels, const u8 *front, u32 frontSize,
                          const portrait_oam_box *box, int dx, int dy)
{
    int tx, ty, row, col;

    for (ty = 0; ty < box->th; ty++) {
        for (tx = 0; tx < box->tw; tx++) {
            int index = box->first + ty * box->tw + tx;
            const u8 *tile = front + index * FRONT_TILE;

            if ((u32)((index + 1) * FRONT_TILE) > frontSize)
                continue;
            for (row = 0; row < 8; row++) {
                for (col = 0; col < 8; col += 2) {
                    u8 two = tile[row * 4 + col / 2];
                    int px = box->x + dx + tx * 8 + col;
                    int py = box->y + dy + ty * 8 + row;

                    portrait_pixel(pixels, px, py, (u8)(two & 0xF));
                    portrait_pixel(pixels, px + 1, py, (u8)(two >> 4));
                }
            }
        }
    }
}

/* The trainer class whose front stands for the body the player picked, or -1
 * for the two player bodies -- the card has its own drawing of those, and it
 * is the one retail puts on a player's card. */
static int portrait_class(void)
{
    extern int platrevamp_body_trainer_class(int gfx);
    int gfx;

    if (s_client == NULL)
        return -1;
    gfx = platrevamp_client_body_gfx(s_client);
    if (gfx == MMO_APPEAR_GFX_PLAYER_M || gfx == MMO_APPEAR_GFX_PLAYER_F)
        return -1;
    return platrevamp_body_trainer_class(gfx);
}

/* The card's picture of the body the player picked, on the case's heap, with
 * its sixteen colours loaded where the card wants a face. NULL leaves the
 * case drawing what it drew before. The caller owns the block; the case frees
 * it beside the picture it loads itself. */
void *platrevamp_card_portrait(NNSG2dCharacterData **out)
{
    TrainerClassGraphicIndex art;
    NNSG2dCharacterData *front;
    NNSG2dCellDataBank *bank;
    NNSG2dPaletteData *palette;
    const NNSG2dCellData *cell;
    card_portrait *portrait = NULL;
    void *frontBuf = NULL, *cellBuf = NULL, *paletteBuf = NULL;
    NARC *narc;
    int cls = portrait_class();
    int mult, i;
    int boxes = 0, left = 0, top = 0, right = 0, bottom = 0, dx = 0, dy = 0;

    /* A composed look carries the card face its own game drew -- HeartGold's
     * picture of Ethan or Lyra, Black's front of Hilbert or Hilda -- as
     * sixteen colours and the face box's 110 tiles (platrevamp_look.c), so
     * nothing is rebuilt from a front here. */
    if (out != NULL) {
        extern int platrevamp_look_card_face(int look, unsigned short *colours,
                                          unsigned char *tiles, unsigned tilesLen);
        extern int platrevamp_look_local(void);
        int look = platrevamp_look_local();
        u16 colours[16];

        portrait = look >= 0 ? Heap_Alloc(HEAP_ID_TRAINER_CASE, sizeof(card_portrait)) : NULL;
        if (portrait != NULL) {
            memset(portrait, 0, sizeof *portrait);
            if (platrevamp_look_card_face(look, colours, portrait->pixels,
                                       sizeof portrait->pixels)) {
                u32 k;

                for (k = 0; k < sizeof portrait->pixels; k++) {
                    if (portrait->pixels[k] != 0)
                        portrait->pixels[k] = (u8)(PLTT_OFFSET(PORTRAIT_COLOURS) / sizeof(u16)
                                                   + (portrait->pixels[k] & 0xF));
                }
                portrait->head.H = PORTRAIT_TILES_H;
                portrait->head.W = PORTRAIT_TILES_W;
                portrait->head.pixelFmt = GX_TEXFMT_PLTT256;
                portrait->head.mappingType = GX_OBJVRAMMODE_CHAR_2D;
                portrait->head.characterFmt = NNS_G2D_CHARACTER_FMT_CHAR;
                portrait->head.szByte = sizeof portrait->pixels;
                portrait->head.pRawData = portrait->pixels;
                DC_FlushRange(colours, sizeof colours);
                GXS_LoadBGPltt(colours, PLTT_OFFSET(PORTRAIT_COLOURS), sizeof colours);
                *out = &portrait->head;
                return portrait;
            }
            Heap_Free(portrait);
            portrait = NULL;
        }
    }

    if (cls < 0 || out == NULL)
        return NULL;
    SpriteSystem_SetTrainerClassGraphicsIndex((enum TrainerClass)cls,
                                              FACE_FRONT, &art);
    narc = NARC_ctor(art.narcID, HEAP_ID_TRAINER_CASE);
    if (narc == NULL)
        return NULL;

    frontBuf = NARC_AllocAndReadWholeMember(narc, art.tiles, HEAP_ID_TRAINER_CASE);
    cellBuf = NARC_AllocAndReadWholeMember(narc, art.cells, HEAP_ID_TRAINER_CASE);
    paletteBuf = NARC_AllocAndReadWholeMember(narc, art.palette, HEAP_ID_TRAINER_CASE);
    if (frontBuf == NULL || cellBuf == NULL || paletteBuf == NULL
        || !NNS_G2dGetUnpackedCharacterData(frontBuf, &front)
        || !NNS_G2dGetUnpackedCellBank(cellBuf, &bank)
        || !NNS_G2dGetUnpackedPaletteData(paletteBuf, &palette)
        || bank->numCells < 1) {
        printf("platrevamp: the card: trainer class %d has no front to draw\n", cls);
        goto done;
    }
    /* A 2D bank indexes a VRAM grid rather than a run of tiles, and no
     * trainer class is one; a picture built from one would be scrambled, so
     * it is refused and the card keeps its own. */
    if (bank->mappingMode > NNS_G2D_CHARACTERMAPPING_1D_256) {
        printf("platrevamp: the card: trainer class %d maps its tiles a way this"
               " does not read\n", cls);
        goto done;
    }
    mult = 1 << (int)bank->mappingMode;

    portrait = Heap_Alloc(HEAP_ID_TRAINER_CASE, sizeof(card_portrait));
    if (portrait == NULL)
        goto done;
    memset(portrait, 0, sizeof *portrait);
    portrait->head.H = PORTRAIT_TILES_H;
    portrait->head.W = PORTRAIT_TILES_W;
    portrait->head.pixelFmt = GX_TEXFMT_PLTT256;
    portrait->head.mappingType = GX_OBJVRAMMODE_CHAR_2D;
    portrait->head.characterFmt = NNS_G2D_CHARACTER_FMT_CHAR;
    portrait->head.szByte = sizeof portrait->pixels;
    portrait->head.pRawData = portrait->pixels;

    /* Where the cell's pose sits, and the least nudge that brings the whole of
     * it into the face. */
    cell = NNS_G2dGetCellDataByIdx(bank, 0);
    for (i = 0; cell != NULL && i < cell->numOAMAttrs; i++) {
        portrait_oam_box box;

        if (!portrait_read_oam(&cell->pOamAttrArray[i], mult, &box))
            continue;
        if (boxes == 0) {
            left = box.x;
            top = box.y;
            right = box.x + box.tw * 8;
            bottom = box.y + box.th * 8;
        } else {
            if (box.x < left)
                left = box.x;
            if (box.y < top)
                top = box.y;
            if (box.x + box.tw * 8 > right)
                right = box.x + box.tw * 8;
            if (box.y + box.th * 8 > bottom)
                bottom = box.y + box.th * 8;
        }
        boxes++;
    }
    if (left < 0)
        dx = -left;
    else if (right > PORTRAIT_W)
        dx = PORTRAIT_W - right;
    if (top < 0)
        dy = -top;
    else if (bottom > PORTRAIT_H)
        dy = PORTRAIT_H - bottom;

    for (i = 0; cell != NULL && i < cell->numOAMAttrs; i++) {
        portrait_oam_box box;

        if (portrait_read_oam(&cell->pOamAttrArray[i], mult, &box))
            portrait_blit(portrait->pixels, front->pRawData, front->szByte,
                          &box, dx, dy);
    }

    /* The face's own colours, where the card loads a face's. */
    DC_FlushRange(palette->pRawData, PALETTE_SIZE_BYTES);
    GXS_LoadBGPltt(palette->pRawData, PLTT_OFFSET(PORTRAIT_COLOURS),
                   PALETTE_SIZE_BYTES);
    *out = &portrait->head;

done:
    if (frontBuf != NULL)
        Heap_Free(frontBuf);
    if (cellBuf != NULL)
        Heap_Free(cellBuf);
    if (paletteBuf != NULL)
        Heap_Free(paletteBuf);
    NARC_dtor(narc);
    return portrait;
}
