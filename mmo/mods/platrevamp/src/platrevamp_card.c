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
 *   - WHOSE FACE. The picked body is the catalog's (mmo/src/appearance.c);
 *     where that body is one of the sixteen the card can draw, the card
 *     draws it, and the player's own picture stands for the rest.
 *
 * The badges themselves are the server's, on the world state in the wire's
 * numbering (Sinnoh 0..7, Johto 8..15, Kanto 16..23); the first eight are
 * seated into TrainerInfo at the join (platrevamp_boot.c), the rest are read
 * from here.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
 * overlay 51's table at 0x021E801C, read by ov51_021E7AF4 (pokeheartgold
 * asm/overlay_trainer_card_main.s). Four across a band, two bands a region,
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

/* The engine's appearance for the body the player picked, or the default
 * (the player's own picture) where the card has no picture of that body. */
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
