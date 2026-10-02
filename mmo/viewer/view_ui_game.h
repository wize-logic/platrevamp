/*
 * view_ui_game.h — the retail client's in-game UI, laid out.
 *
 * origin: retail | view_ui_game — the HUD bar (f/x71: bottom right, 630x42,
 * ten buttons of textWidth+35 floored at 66 by 32, gap 5, border 7), its ten
 * labels and their order, the four popup menus and their entries, the frame
 * chrome (init.xml `resizableframe`: 30px title bar, title inset 11, close
 * button 24 from the right at y 6), the four window sizes (f/NA0: friends
 * 470x320, team 485x300, instance 550x370 from f/Gx0), the social window's
 * tabs, columns and action rows (f/OA0; strings 1650-1665, 1682), the player
 * menu on a row (ON0.YC1, strings 2250-2261, in the guest action layer's
 * order) and its removal confirm (1654), the party strip on the right edge
 * (f/NA0 places f/Qc at width-w, height/2-h/2), the HP bar's four fills (the
 * mi-hpbar progressImage texels), the strings behind every label (31914
 * strings_en.xml 1, 1100-1102, 1111-1128, 1159-1161, 1471, 1649, 2353, 2807,
 * 3017, 5500, 5670, 7900, 8034, 9150, 101802) and the default hotkeys
 * (config/main.properties client.controls.gdx.*, libGDX key codes). The art
 * is retail's too but never ships: view_ui_theme.c reads it at runtime from
 * an extracted client, and primitives stand in without one.
 *
 * WHY THIS FILE IS SDL-FREE. Every rectangle here decides what a click means,
 * and the window is the one part of this client the -m32 suite cannot run. So
 * placement, hit-testing and the tables live here where tests/view_ui_test.c
 * holds them, and view_ui_bar.c / view_ui_wins.c / view_ui_party.c put pixels
 * behind them. mmo/docs/UI.md is the guide.
 *
 * WHY RETAIL'S PIXELS SCALE. Retail's UI is fixed-pixel: 630x42 is 630x42 on
 * a 4K monitor. This layer scales type from the canvas (view_ui_text_px), so
 * every retail number is written at its own 12px font size and carried across
 * with view_ui_scale(). The proportions are retail's at every window size.
 */

#ifndef PLATREVAMP_VIEW_UI_GAME_H
#define PLATREVAMP_VIEW_UI_GAME_H

/* DEV_FEATURES, out of the build (mmo/Makefile): a release is a Sinnoh
 * client and the bar has no Pokegear button and no card menu in it. */
#include "endpoint_pin.h"

#include <stddef.h>
#include <stdint.h>

#include "hud_channel.h"
#include "view_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Retail's own font size. Every constant below is in its pixels. */
#define VIEW_UI_RETAIL_PX 12

/* A retail pixel measurement at this canvas's type size. */
int view_ui_scale(int v, int text_px);

/* Clamp a row scroll to a list of `total` rows showing `rows` at a time. */
int view_ui_scroll_clamp(int scroll, int total, int rows);

/* ------------------------------------------------------------------ */
/* What a button or a menu row does                                    */
/* ------------------------------------------------------------------ */

enum view_ui_act {
    VIEW_UI_ACT_NONE = 0,
    VIEW_UI_ACT_MENU,   /* arg: a view_ui_menu_id — open that popup */
    VIEW_UI_ACT_SCREEN, /* arg: PLATREVAMP_HUD_SCREEN_* — ask the guest for it */
    VIEW_UI_ACT_WINDOW, /* arg: a view_ui_win_id — raise that frame */
    VIEW_UI_ACT_NOTICE, /* say why not, the way retail does */
    VIEW_UI_ACT_LOGOUT, /* back to character select, after retail's confirm */
    VIEW_UI_ACT_EXPORT, /* leave the server and carry on offline, after one */
    VIEW_UI_ACT_QUIT,   /* end the session */
    VIEW_UI_ACT_POKETCH /* show or hide the game's own second screen */
};

/* One button or row: what it says, what it does, the key that does it
 * without the pointer, and — for a surface this client has no server for —
 * what retail says instead. A NULL notice is retail's own sentence with the
 * label as its subject. */
struct view_ui_item {
    const char *label;
    /* What the bar prints when ten full labels will not fit the strip it is
     * allowed. Retail drops the label entirely at that point and keeps its
     * icon reel; the reel is retail art and is not shipped, so these are
     * ours. NULL where there is no shorter form (a popup row never needs
     * one: a popup is as wide as its longest entry). */
    const char *shortl;
    char        key;   /* lowercase ASCII, 0 for none */
    int         act;
    int         arg;
    const char *notice;
};

/* The sentence a NOTICE row prints. */
void view_ui_notice_text(const struct view_ui_item *it, char *dst, size_t cap);

/* ------------------------------------------------------------------ */
/* The bar                                                             */
/* ------------------------------------------------------------------ */

enum view_ui_bar_id {
    VIEW_UI_BAR_BAG = 0,
    VIEW_UI_BAR_TRAINER,
    VIEW_UI_BAR_COMMUNITY,
    VIEW_UI_BAR_PVP,
    VIEW_UI_BAR_DEX,
    VIEW_UI_BAR_INCUBATOR,
    VIEW_UI_BAR_TRADE,
    VIEW_UI_BAR_MAIL,
    VIEW_UI_BAR_SHOP,
    VIEW_UI_BAR_POKETCH,    /* ours: the game's own second screen, on or off */
#if PLATREVAMP_PIN_DEV_FEATURES
    VIEW_UI_BAR_POKEGEAR,   /* a working build's; a release has no Pokegear */
#endif
    VIEW_UI_BAR_MENU,
    VIEW_UI_BAR_N
};

const struct view_ui_item *view_ui_bar_item(int i);

/*
 * Playing with no server. Set once from the command line before the window
 * opens: the bar drops every button that would have to ask a server
 * (Community, PvP, Trade, Mail), the remaining entries that open one of the
 * window's own server panels answer with the sentence instead, and the chat
 * box is not built at all. Everything left -- Bag, Trainer, Pokedex, the
 * Poketch and the Menu -- is the game's own and is drawn from the save file.
 */
void view_ui_offline_set(int on);
int  view_ui_offline(void);

/* Whether button `i` is on the bar at all. False only offline, and only for
 * the four above; the ids never move, so a hidden one is still itself. */
int view_ui_bar_shown(int i);

/* Whether the bar is up at all, from the page the game publishes. Both arms
 * of it are here rather than in view_ui_bar.c so the suite can hold them. */
int view_ui_bar_live(const struct platrevamp_hud_snap *s);

/* The label to print for button `i`: its short form when the layout says the
 * bar had to shorten, its own otherwise. */
const char *view_ui_bar_label(int i, int shortened);

struct view_ui_bar_layout {
    struct platrevamp_rect bar;
    struct platrevamp_rect btn[VIEW_UI_BAR_N];
    int text_px;
    int pad;    /* the panel's own border */
    int gap;    /* between buttons */
    int btn_h;
    int shortened; /* the labels had to give way; view_ui_bar_label */
};

/* Lay the bar out against the bottom-right of `canvas`. `measure` is the
 * caller's font (view_ui_measure, as view_ui_wrap takes); passing NULL sizes
 * every button from its label length instead, which is what the suite does. */
void view_ui_bar_place(const struct platrevamp_rect *canvas,
                       view_ui_measure measure, void *ctx,
                       struct view_ui_bar_layout *out);

/* Which button (view_ui_bar_id), or -1. */
int view_ui_bar_hit(const struct view_ui_bar_layout *L, int x, int y);

/* ------------------------------------------------------------------ */
/* The popup menus                                                     */
/* ------------------------------------------------------------------ */

enum view_ui_menu_id {
    VIEW_UI_MENU_NONE = 0,
    VIEW_UI_MENU_COMMUNITY,
    VIEW_UI_MENU_PVP,
    VIEW_UI_MENU_GAME,
    /* Ours, not retail's: the trainer card is one region's at a time here,
     * and a visitor who holds Johto's badges has two cards to look at. */
    VIEW_UI_MENU_CARD,
    VIEW_UI_MENU_N
};

#define VIEW_UI_MENU_ROWS 9

struct view_ui_menu_def {
    const char *title;
    int n;
    struct view_ui_item item[VIEW_UI_MENU_ROWS];
};

/* NULL for VIEW_UI_MENU_NONE or an id past the table. */
const struct view_ui_menu_def *view_ui_menu_def(int id);

/* Rows only: retail's menupopup is its entries on the popup ground, with no
 * title band (init.xml `menupopup`; the def's title names the menu for the
 * tests and the log, not for a caption row). */
struct view_ui_menu_layout {
    struct platrevamp_rect box;
    struct platrevamp_rect row[VIEW_UI_MENU_ROWS];
    int text_px;
    int pad;
    int row_h;
    int n;
};

/* Hang the popup off `anchor` (the button that opened it), opening upward
 * because the bar is on the floor of the window, and clamped into `canvas`. */
void view_ui_menu_place(const struct platrevamp_rect *canvas,
                        const struct platrevamp_rect *anchor, int id,
                        view_ui_measure measure, void *ctx,
                        struct view_ui_menu_layout *out);

/* Which row, or -1. */
int view_ui_menu_hit(const struct view_ui_menu_layout *L, int x, int y);

/* Whether a row of a popup is on the screen at all, the way view_ui_bar_shown
 * answers for a button. Offline most of the game menu is about a service that
 * is not there, and one row of it exists only offline. A hidden row keeps its
 * index -- the layout gives it an empty rectangle nothing can hit -- so a row
 * id still names the same item on both sides. */
int view_ui_menu_row_shown(int id, int row);

/* ------------------------------------------------------------------ */
/* The frames                                                          */
/* ------------------------------------------------------------------ */

enum view_ui_win_id {
    VIEW_UI_WIN_FRIENDS = 0,
    VIEW_UI_WIN_TEAM,
    VIEW_UI_WIN_NEARBY,
    VIEW_UI_WIN_INSTANCE,
    VIEW_UI_WIN_GTL,
    VIEW_UI_WIN_MAIL,
    VIEW_UI_WIN_N
};

struct view_ui_win_def {
    const char *title;
    int w, h;   /* retail's own size, in its 12px pixels */
};

const struct view_ui_win_def *view_ui_win_def(int id);

struct view_ui_frame_layout {
    struct platrevamp_rect box;
    struct platrevamp_rect title;  /* where the caption is printed */
    struct platrevamp_rect close;  /* the close button, as it is drawn */
    /* WHAT A TAP ANSWERS AGAINST, which is bigger than what is drawn.
     * Retail's cross is 14 of its 12px pixels, sized for a mouse on a
     * monitor; on the handheld the canvas is 960x540 logical over a
     * 1920x1080 panel, so that cross lands as a 28x28 square of device
     * pixels -- about 1.8mm, against a fingertip contact patch of eight to
     * ten. Missing it is the common case, and a miss lands on the title bar
     * and DRAGS the frame, which is why it reads as "it takes a ton of
     * tries" rather than as a button that does nothing.
     *
     * So the hit rect is the title bar's full height out to the frame's
     * right edge: 88x60 device pixels on that panel, seven times the area,
     * and a near miss now closes rather than drags. The drawn cross does not
     * move -- the art is retail's and blowing it up would only make it soft
     * -- so a mouse aims at exactly what it always did. The cost is that the
     * top right corner of the title bar no longer drags, and a frame is 470
     * wide with the rest of its bar still there to grab. */
    struct platrevamp_rect close_hit;
    struct platrevamp_rect body;   /* whole rows only */
    int text_px;
    int title_h;
    int row_h;
    int rows;                   /* body rows that fit */
    int pad;
};

/* Centre the frame on `canvas`, offset by the drag the player has applied,
 * and clamp it so the title bar can always be grabbed again. */
void view_ui_frame_place(const struct platrevamp_rect *canvas, int id,
                         int drag_x, int drag_y,
                         struct view_ui_frame_layout *out);

enum {
    VIEW_UI_FRAME_HIT_NONE = 0,
    VIEW_UI_FRAME_HIT_TITLE,
    VIEW_UI_FRAME_HIT_CLOSE,
    VIEW_UI_FRAME_HIT_BODY
};

int view_ui_frame_hit(const struct view_ui_frame_layout *L, int x, int y);

/* Which body row the pointer is on, or -1. */
int view_ui_frame_row(const struct view_ui_frame_layout *L, int x, int y);

/* ------------------------------------------------------------------ */
/* Inside the frames: tabs, columns, rows that act, an action row      */
/* ------------------------------------------------------------------ */

/* Retail's own furniture heights, in its 12px pixels: the tab strip is
 * ui-tab.active (26), a column header is ui-misc-btn (20), and the action
 * row is an editfield (16) inside its border. */
#define VIEW_UI_TAB_H    26
#define VIEW_UI_HEADER_H 20
#define VIEW_UI_ACTION_H 26

/* The widest tab strip any frame grows (the GTL's three); the social
 * window's two still lay out from its own label count. */
#define VIEW_UI_WIN_TABS 3

/* What a frame's body is furnished with. Zero-size rects for the parts a
 * window does not have (the instance list has no tabs and no action row). */
struct view_ui_win_body {
    struct platrevamp_rect tab[VIEW_UI_WIN_TABS];
    int tab_n;
    struct platrevamp_rect header;       /* the column-header band */
    struct platrevamp_rect list;         /* whole rows only */
    struct platrevamp_rect action;       /* the bottom row */
    struct platrevamp_rect action_label; /* its caption */
    struct platrevamp_rect action_field; /* its editfield */
    int rows, row_h, text_px, pad;
};

/* The names on a window's furniture — 31914's own strings. */
const char *view_ui_win_tab_label(int id, int tab);          /* NULL = none */
const char *view_ui_win_action_label(int id, int tab);       /* NULL = none */
void view_ui_win_columns(int id, int tab, const char **left,
                         const char **right);

/* Furnish frame `id`'s body for the selected tab. */
void view_ui_win_body_place(const struct view_ui_frame_layout *L, int id,
                            int tab, struct view_ui_win_body *out);

/* Which tab, or -1. */
int view_ui_win_tab_hit(const struct view_ui_win_body *B, int x, int y);
/* Which list row, or -1. */
int view_ui_win_row_hit(const struct view_ui_win_body *B, int x, int y);

/* ------------------------------------------------------------------ */
/* The player menu on a row                                            */
/* ------------------------------------------------------------------ */

/* Retail's player menu (strings 2250..2261), the entries this client's
 * guest action layer serves — the same list platrevamp_player.c raises on a
 * tap in the world, in the same order. */
#define VIEW_UI_PLAYER_ROWS 7

struct view_ui_player_item {
    const char *label;      /* ACT_FRIEND's is picked by is_friend */
    int act;                /* PLATREVAMP_HUD_ACT_*, or -1: the window's own */
    int confirm;            /* ask first, with retail's sentence */
};

const struct view_ui_player_item *view_ui_player_item(int i);
/* The row's label; ACT_FRIEND reads "Add Friend" or "Remove Friend". */
const char *view_ui_player_label(int i, int is_friend);
/* Retail's confirm sentence (1654) with the name in it. */
void view_ui_player_confirm_text(const char *name, char *dst, size_t cap);

/* Hang the player menu off the pointer, opening down-right and flipped or
 * clamped where the canvas ends. Reuses the popup row metrics, so the
 * result is a view_ui_menu_layout whose rows are the player items. */
void view_ui_player_place(const struct platrevamp_rect *canvas, int at_x,
                          int at_y, view_ui_measure measure, void *ctx,
                          int is_friend, struct view_ui_menu_layout *out);

/* ------------------------------------------------------------------ */
/* The confirm box                                                     */
/* ------------------------------------------------------------------ */

struct view_ui_confirm_layout {
    struct platrevamp_rect box;
    struct platrevamp_rect text;   /* the sentence, wrapped by the caller */
    struct platrevamp_rect yes;
    struct platrevamp_rect no;
    int text_px;
    int pad;
};

/* Centre the confirm on the canvas: the sentence above two buttons. */
void view_ui_confirm_place(const struct platrevamp_rect *canvas, int text_w,
                           struct view_ui_confirm_layout *out);

/* ------------------------------------------------------------------ */
/* The party strip                                                     */
/* ------------------------------------------------------------------ */

struct view_ui_partybar_layout {
    struct platrevamp_rect box;
    struct platrevamp_rect slot[PLATREVAMP_HUD_PARTY_N];
    struct platrevamp_rect name[PLATREVAMP_HUD_PARTY_N]; /* the name and the level */
    struct platrevamp_rect hp[PLATREVAMP_HUD_PARTY_N];   /* the numbers under them */
    struct platrevamp_rect bar[PLATREVAMP_HUD_PARTY_N];  /* the HP bar under those */
    int text_px;
    int pad;
    int line_h;
    int slot_h;
    int n;
};

void view_ui_partybar_place(const struct platrevamp_rect *canvas, int n,
                            struct view_ui_partybar_layout *out);

/* Which slot, or -1. */
int view_ui_partybar_hit(const struct view_ui_partybar_layout *L, int x, int y);

/* Retail's four HP colours: green above half, orange above a fifth, red
 * below it, and the fainted purple at zero. An unknown maximum draws as a
 * full green bar rather than an empty red one. */
uint32_t view_ui_hp_colour(int hp, int max_hp);

/* How much of `w` the bar fills. */
int view_ui_hp_width(int hp, int max_hp, int w);

/* ------------------------------------------------------------------ */
/* The notice                                                          */
/* ------------------------------------------------------------------ */

struct view_ui_notice_layout {
    struct platrevamp_rect box;
    int text_px;
    int pad;
};

/* A one-line notice, centred over the bottom of the canvas the way retail's
 * own popup message sits over the world. `text_w` is the measured line. */
void view_ui_notice_place(const struct platrevamp_rect *canvas, int text_w,
                          struct view_ui_notice_layout *out);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_UI_GAME_H */
